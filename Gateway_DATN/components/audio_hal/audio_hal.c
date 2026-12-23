#include "audio_hal.h"
#include "playback_policy.h"
#include "esp_log.h"
#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/ringbuf.h"
#include "esp_heap_caps.h"
#include "wake_sound.h"
#include "esp_vad.h"

static const char *TAG = "audio_hal";

static RingbufHandle_t tx_ringbuf = NULL;
static size_t s_tx_rb_size = 0;
static size_t s_bounce_size;
static i2s_chan_handle_t rx_handle = NULL;
static i2s_chan_handle_t tx_handle = NULL;
static vad_handle_t s_vad_inst = NULL;
static _Atomic bool s_flush_requested = false;
static _Atomic uint8_t s_speaker_volume_pct = AUDIO_HAL_DEFAULT_VOLUME_PCT;
volatile bool is_buffering = false;
volatile uint32_t buffered_bytes = 0;
static volatile unsigned s_underruns;
static volatile TickType_t s_dma_written_at;
static volatile bool s_dma_pending;
static volatile bool is_turn_active = false;

void audio_hal_set_turn_active(bool active) {
    is_turn_active = active && tx_ringbuf;
}

void audio_hal_set_volume(uint8_t volume_pct) {
    if (volume_pct > 100) volume_pct = 100;
    uint8_t prev = atomic_exchange(&s_speaker_volume_pct, volume_pct);
    if (prev != volume_pct) {
        ESP_LOGI(TAG, "Speaker volume updated: %u%% (digital gain x%.2f)",
                 (unsigned)volume_pct, (volume_pct * 2.5f) / 100.0f);
    }
}

uint8_t audio_hal_get_volume(void) {
    return atomic_load(&s_speaker_volume_pct);
}

#include "error_sound.h"

static volatile bool s_speaker_active = false;
static volatile bool s_is_wake_sound_playing = false;
static volatile TickType_t s_wake_sound_start_tick = 0;
static volatile TickType_t s_wake_sound_dma_done_tick = 0;
static volatile size_t s_wake_sound_bytes_pending = 0;
// Retain one RX descriptor (500 samples at 16 kHz) before opening VAD.
enum { WAKE_TX_DRAIN_MS = 200, WAKE_SETTLE_MS = 20, MIC_DMA_FRAMES = 500 };

static uint32_t get_tx_buffered_bytes(void) {
    if (!tx_ringbuf || s_tx_rb_size == 0) return 0;
    size_t cur_free = xRingbufferGetCurFreeSize(tx_ringbuf);
    return (s_tx_rb_size > cur_free) ? (uint32_t)(s_tx_rb_size - cur_free) : 0;
}

static void audio_playback_task(void *arg) {
    uint8_t init_vol = atomic_load(&s_speaker_volume_pct);
    ESP_LOGI(TAG, "Audio Playback Task started on Core 1 (Priority 8, vol=%u%%, gain=x%.2f, max=x2.50, stack=PSRAM, DMA buffer=internal).",
             (unsigned)init_vol, (init_vol * 2.5f) / 100.0f);
    size_t item_size;
    unsigned tx_failures = 0;
    TickType_t fill_start = 0;
    bool filling = false;
    uint32_t idle_time_ms = 0;
    bool stream_written = false;
    bool tx_chan_enabled = true;

    uint8_t *const bounce_buf = (uint8_t *)arg;
    const size_t bounce_size = s_bounce_size;

    while (1) {
        // Cập nhật chính xác số byte âm thanh còn trong RingBuffer (Single-Writer tại playback task)
        buffered_bytes = get_tx_buffered_bytes();

        // Nếu có yêu cầu xả đệm (Barge-In hoặc đổi lượt):
        // Chỉ duy nhất task này được đọc và xả ringbuf để đảm bảo an toàn tuyệt đối (Single-Reader Thread Safety)
        if (s_flush_requested) {
            size_t dummy_sz;
            uint8_t *dummy_it;
            while ((dummy_it = (uint8_t *)xRingbufferReceiveUpTo(tx_ringbuf, &dummy_sz, 0, 8192)) != NULL) {
                vRingbufferReturnItem(tx_ringbuf, (void *)dummy_it);
            }
            buffered_bytes = 0;
            filling = false;
            stream_written = false;
            s_flush_requested = false;
        }

        if (is_buffering) {
            if (!buffered_bytes) {
                filling = false;
                if (!is_turn_active) is_buffering = false;
            } else {
                TickType_t now = xTaskGetTickCount();
                if (!filling) {
                    fill_start = now;
                    filling = true;
                }
                uint32_t elapsed = (now - fill_start) * portTICK_PERIOD_MS;
                playback_policy_t policy = playback_policy(s_underruns);
                if (playback_ready(policy, buffered_bytes, elapsed, is_turn_active)) {
                    is_buffering = false;
                    ESP_LOGI(TAG, "[PLAY_READY] bytes=%lu waited=%lu ms refills=%u",
                             (unsigned long)buffered_bytes, (unsigned long)elapsed, s_underruns);
                }
            }
            if (is_buffering) {
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }
        }
        filling = false;

        // Do not sleep inside receive across a change from idle to buffering:
        // otherwise the first packet can reach DMA before the buffer is ready.
        uint8_t *item = buffered_bytes ?
            (uint8_t *)xRingbufferReceiveUpTo(tx_ringbuf, &item_size, 0, bounce_size) : NULL;
        if (item != NULL) {
            idle_time_ms = 0;
            s_speaker_active = true;
            size_t written = 0;
            memcpy(bounce_buf, item, item_size);
            vRingbufferReturnItem(tx_ringbuf, (void *)item);
            int16_t *pcm_samples = (int16_t *)bounce_buf;
            size_t sample_count = item_size / sizeof(int16_t);
            uint8_t vol_pct = atomic_load(&s_speaker_volume_pct);
            if (vol_pct == 0) {
                memset(bounce_buf, 0, item_size);
            } else {
                // Q8 fixed-point: 100% -> 640 / 256 = x2.50 (40% = x1.00, 60% = x1.50, 80% = x2.00)
                int32_t gain_q8 = ((int32_t)vol_pct * 640 + 50) / 100;
                for (size_t i = 0; i < sample_count; i++) {
                    int32_t boosted = ((int32_t)pcm_samples[i] * gain_q8) / 256;
                    if (boosted > 32767) boosted = 32767;
                    else if (boosted < -32768) boosted = -32768;
                    pcm_samples[i] = (int16_t)boosted;
                }
            }
            if (!tx_chan_enabled) {
                // Nạp trước đúng 1 descriptor (480 mẫu = 20 ms @ 24kHz) im lặng khi kênh ở trạng thái READY
                // để MAX98357A hoàn tất thời gian mở tầng công suất t_ON (7-15 ms) không pop và không sứt đầu âm.
                static const uint8_t s_soft_start_zeros[960] = {0};
                size_t preloaded = 0;
                (void)i2s_channel_preload_data(tx_handle, s_soft_start_zeros, sizeof(s_soft_start_zeros), &preloaded);
                esp_err_t en_err = i2s_channel_enable(tx_handle);
                if (en_err == ESP_OK || en_err == ESP_ERR_INVALID_STATE) {
                    tx_chan_enabled = true;
                }
            }
            // DMA descriptors cover 20 ms each. Bound each wait for a free descriptor.
            esp_err_t status = i2s_channel_write(tx_handle, bounce_buf, item_size, &written, 100);
            if (written) {
                stream_written = is_turn_active;
                s_dma_written_at = xTaskGetTickCount();
                s_dma_pending = true;
            }
            if (status != ESP_OK || written != item_size) {
                if (++tx_failures == 1 || tx_failures % 32 == 0) {
                    ESP_LOGE(TAG, "[I2S_TX] %s written=%u/%u consecutive=%u",
                             esp_err_to_name(status), (unsigned)written, (unsigned)item_size, tx_failures);
                }
                vTaskDelay(pdMS_TO_TICKS(10));
            } else {
                tx_failures = 0;
            }
            if (s_wake_sound_bytes_pending > 0) {
                // The whole block was dequeued, including any unsent tail.
                size_t consumed = item_size;
                if (consumed >= s_wake_sound_bytes_pending) {
                    s_wake_sound_bytes_pending = 0;
                    // Khi byte cuối cùng của chuông Ding vừa nạp xong vào I2S TX DMA (10 * 480 = 4800 mẫu = 200ms @ 24kHz),
                    // loa còn phát nốt đúng 200ms phần còn lại trong DMA + 20ms tiêu âm phòng trước khi mở mic.
                    s_wake_sound_dma_done_tick = xTaskGetTickCount() + pdMS_TO_TICKS(WAKE_TX_DRAIN_MS + WAKE_SETTLE_MS);
                } else {
                    s_wake_sound_bytes_pending -= consumed;
                }
            }
        } else {
            s_speaker_active = false;
            vTaskDelay(pdMS_TO_TICKS(20));
            if (s_dma_pending && xTaskGetTickCount() - s_dma_written_at >= pdMS_TO_TICKS(200))
                s_dma_pending = false;
            if (is_buffering || s_flush_requested || get_tx_buffered_bytes()) continue;
            idle_time_ms += 20;
            if (is_turn_active) {
                if (stream_written && xTaskGetTickCount() - s_dma_written_at >= pdMS_TO_TICKS(450)) {
                    ++s_underruns;
                    is_buffering = true;
                    playback_policy_t policy = playback_policy(s_underruns);
                    ESP_LOGW(TAG, "[PLAY_UNDERRUN] count=%u refill_ms=%lu",
                             s_underruns, (unsigned long)(policy.target_bytes / 48));
                    stream_written = false;
                }
            } else {
                stream_written = false;
                // Sau khi phát xong chuông Ding: reset cờ đúng theo mốc xả hết I2S TX DMA thực tế
                if (s_is_wake_sound_playing && s_wake_sound_bytes_pending == 0 && s_wake_sound_dma_done_tick != 0) {
                    if ((int32_t)(xTaskGetTickCount() - s_wake_sound_dma_done_tick) >= 0) {
                        s_is_wake_sound_playing = false;
                    }
                } else if (s_is_wake_sound_playing && idle_time_ms >= 260) {
                    s_is_wake_sound_playing = false;
                }
                // Ngắt BCLK/LRCLK khi loa đã xả sạch DMA để MAX98357A tự vào Shutdown (<0.6mA),
                // cắt nhiễu đóng cắt Class-D ~300kHz trên đường nguồn 5V chung trong lúc thu mic.
                if (tx_chan_enabled && !s_dma_pending && !s_is_wake_sound_playing && idle_time_ms >= 40) {
                    esp_err_t dis_err = i2s_channel_disable(tx_handle);
                    if (dis_err == ESP_OK || dis_err == ESP_ERR_INVALID_STATE) {
                        tx_chan_enabled = false;
                    }
                }
            }
        }
    }
}

#define SAMPLE_RATE 16000

void audio_hal_init(void) {
    ESP_LOGI(TAG, "Initializing Audio HAL (I2S)");

    // --- FROM init_microphone() ---
    i2s_chan_config_t rx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    rx_chan_cfg.dma_desc_num = 16;
    rx_chan_cfg.dma_frame_num = MIC_DMA_FRAMES;
    ESP_ERROR_CHECK(i2s_new_channel(&rx_chan_cfg, NULL, &rx_handle));

    i2s_std_config_t rx_std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = 4,
            .ws = 5,
            .dout = I2S_GPIO_UNUSED,
            .din = 6,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    // INMP441 requires 64 BCLK per WS frame. Keep the 16 MSBs of the
    // left-aligned Philips sample in DMA, with 32 clocks per channel.
    rx_std_cfg.slot_cfg.slot_bit_width = I2S_SLOT_BIT_WIDTH_32BIT;
    rx_std_cfg.slot_cfg.ws_width = 32;
    rx_std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle, &rx_std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(rx_handle));
    ESP_LOGI(TAG, "Microphone initialized.");

    // Khởi tạo Espressif WebRTC VAD với Trigger tích hợp (Phương án A)
    // Mode 3 (Very Aggressive), 16000Hz, frame 30ms, min_speech = 60ms, min_noise = 120ms
    s_vad_inst = vad_create_with_param(VAD_MODE_3, 16000, 30, 60, 120);
    if (s_vad_inst) {
        ESP_LOGI(TAG, "Espressif Hardware VAD Engine initialized (Mode 3, x4 Pre-Gain, Trigger: 60ms speech, 120ms noise).");
    } else {
        ESP_LOGE(TAG, "Failed to initialize Espressif VAD Engine!");
    }

    // --- FROM init_speaker() ---
    // Cấu hình chân GAIN của MAX98357A qua GPIO 7:
    // LOW (GND) = 12 dB | HIGH (VIN 3.3V) = 15 dB | Hi-Z = 9 dB
    gpio_config_t amp_gain_cfg = {
        .pin_bit_mask = (1ULL << GPIO_NUM_7),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&amp_gain_cfg);
    gpio_set_level(GPIO_NUM_7, 0); // Tạm giữ mức LOW (12 dB)
    ESP_LOGI(TAG, "MAX98357A GAIN pin (GPIO 7) configured LOW -> 12 dB.");

    i2s_chan_config_t tx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    tx_chan_cfg.dma_desc_num = 10;
    tx_chan_cfg.dma_frame_num = 480; // 10 * 480 = 4800 samples (~200ms hardware DMA cushion, đệm chính nằm ở 1MB PSRAM RingBuffer)
    tx_chan_cfg.auto_clear = true;   // Tự động clear buffer xuất số 0 khi cạn dữ liệu, triệt tiêu 100% tiếng rè cơ học!
    esp_err_t err = i2s_new_channel(&tx_chan_cfg, &tx_handle, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create TX channel: %s", esp_err_to_name(err));
        return;
    }

    i2s_std_config_t tx_std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(24000),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = 16,  // CLK / BCLK -> GPIO 16
            .ws = 17,    // LRC        -> GPIO 17
            .dout = 15,  // DIN        -> GPIO 15
            .din = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    tx_std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;
    
    err = i2s_channel_init_std_mode(tx_handle, &tx_std_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to init TX channel: %s", esp_err_to_name(err));
        return;
    }
    
    err = i2s_channel_enable(tx_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to enable TX channel: %s", esp_err_to_name(err));
        return;
    }
    
    // Tạo RingBuffer 1MB (1024KB) trong PSRAM chứa ~22 giây âm thanh 24kHz 16-bit hấp thụ trọn vẹn câu trả lời
    // Dự phòng tối thiểu >= 320KB (chứa > 6.5 giây) để tuyệt đối không bao giờ block luồng WebSocket TCP/TLS
    size_t rb_size = 1024 * 1024;
    tx_ringbuf = xRingbufferCreateWithCaps(rb_size, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
    if (tx_ringbuf == NULL) {
        rb_size = 512 * 1024;
        ESP_LOGW(TAG, "Failed to create 1MB PSRAM ringbuf. Fallback to 512KB...");
        tx_ringbuf = xRingbufferCreateWithCaps(rb_size, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
    }
    if (tx_ringbuf == NULL) {
        rb_size = 320 * 1024;
        ESP_LOGW(TAG, "Failed to create 512KB PSRAM ringbuf. Fallback to 320KB...");
        tx_ringbuf = xRingbufferCreateWithCaps(rb_size, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
        if (tx_ringbuf == NULL) return;
    }
    s_tx_rb_size = rb_size;
    // Publish a working playback path or leave the speaker disabled.
    // The task owns the buffer for its entire lifetime.
    s_bounce_size = 4096;
    uint8_t *dma = heap_caps_malloc(s_bounce_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if (!dma) {
        s_bounce_size = 2048;
        dma = heap_caps_malloc(s_bounce_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    }
    if (!dma || xTaskCreatePinnedToCoreWithCaps(audio_playback_task, "audio_play_task", 4096,
                                               dma, 8, NULL, 1, MALLOC_CAP_SPIRAM) != pdPASS) {
        ESP_LOGE(TAG, "Cannot allocate DMA buffer or start I2S playback task");
        heap_caps_free(dma);
        vRingbufferDeleteWithCaps(tx_ringbuf);
        tx_ringbuf = NULL;
        s_tx_rb_size = 0;
        return;
    }
    
    ESP_LOGI(TAG, "Speaker initialized with %uKB RingBuffer in PSRAM.", (unsigned int)(rb_size / 1024));
}

size_t audio_hal_record_chunk(int16_t *buffer, size_t buffer_size_bytes) {
    if (!rx_handle || !buffer || buffer_size_bytes == 0) return 0;

    size_t total_bytes_read = 0;
    uint8_t *dest = (uint8_t *)buffer;

    while (total_bytes_read < buffer_size_bytes) {
        size_t bytes_read = 0;
        esp_err_t err = i2s_channel_read(rx_handle, dest + total_bytes_read,
                                         buffer_size_bytes - total_bytes_read,
                                         &bytes_read, pdMS_TO_TICKS(500));
        if (err != ESP_OK || bytes_read == 0) {
            break;
        }
        total_bytes_read += bytes_read;
    }
    return total_bytes_read;
}

size_t audio_hal_play_chunk(const uint8_t *buffer, size_t buffer_size_bytes) {
    if (tx_ringbuf == NULL || s_flush_requested) return 0;
    
    if (xRingbufferSend(tx_ringbuf, (void *)buffer, buffer_size_bytes, pdMS_TO_TICKS(25)) == pdTRUE) {
        return buffer_size_bytes;
    } else {
        ESP_LOGW(TAG, "Audio Ringbuffer saturated, safely dropped %d bytes to protect TLS stack", (int)buffer_size_bytes);
        return 0;
    }
}

// Biến trạng thái bộ lọc Biquad High-Pass bậc 2 (Direct Form II Transposed)
static float s_biquad_w1 = 0.0f;
static float s_biquad_w2 = 0.0f;

void audio_hal_apply_dc_filter(int16_t *buffer, size_t num_samples) {
    if (!buffer || num_samples == 0) return;

    // Biquad High-Pass Filter (Butterworth bậc 2, fc = 120Hz @ fs = 16000Hz, Q = 0.7071)
    // Điểm ngọt chặn nhiễu gợn nguồn Wi-Fi TX burst / tiếng ù quạt (<120Hz) nhưng bảo toàn thanh huyền tiếng Việt
    const float b0 =  0.96722728f;
    const float b1 = -1.93445457f;
    const float b2 =  0.96722728f;
    const float a1 = -1.93338092f;
    const float a2 =  0.93552890f;

    float w1 = s_biquad_w1;
    float w2 = s_biquad_w2;

    for (size_t i = 0; i < num_samples; i++) {
        float x = (float)buffer[i];
        // Cấu trúc Direct Form II Transposed (tối ưu tính ổn định số học và chống tràn)
        float y = b0 * x + w1;
        w1 = b1 * x - a1 * y + w2;
        w2 = b2 * x - a2 * y;

        if (y > 32767.0f) y = 32767.0f;
        else if (y < -32768.0f) y = -32768.0f;
        buffer[i] = (int16_t)y;
    }

    s_biquad_w1 = w1;
    s_biquad_w2 = w2;
}

void audio_hal_reset_dc_filter(void) {
    s_biquad_w1 = 0.0f;
    s_biquad_w2 = 0.0f;
}

int audio_vad_get_rms(const int16_t *buffer, size_t num_samples) {
    if (num_samples == 0) return 0;
    
    int64_t sum_squares = 0;
    for (size_t i = 0; i < num_samples; i++) {
        sum_squares += ((int64_t)buffer[i] * buffer[i]);
    }
    
    return (int)sqrt((double)sum_squares / num_samples);
}

// Thuật toán theo dõi mức nhiễu nền chuẩn (Voice-Immune Noise Floor Tracker):
// Sử dụng biến số thực (float) để triệt tiêu hoàn toàn lỗi làm tròn số nguyên (Integer Truncation Trap).
// Tiếng nói người (RMS lớn < 3s) tuyệt đối không được phép làm tăng sàn ồn.
static volatile float s_ambient_noise_float = 35.0f;
static volatile int s_elevated_noise_counter = 0;

void audio_dsp_update_ambient_noise(int current_rms) {
    if (current_rms <= 0) return;

    float rms_f = (float)current_rms;

    if (rms_f < s_ambient_noise_float) {
        // Môi trường yên tĩnh hơn: Thích ứng giảm nhanh (~8 frames = 2s)
        s_ambient_noise_float = s_ambient_noise_float * 0.85f + rms_f * 0.15f;
        s_elevated_noise_counter = 0;
    } else {
        // Âm thanh lớn hơn sàn ồn hiện tại:
        if (rms_f <= s_ambient_noise_float * 1.8f) {
            // Âm lượng tăng nhẹ (nhiễu nền tĩnh như tiếng quạt gió thoang thoảng):
            // Thích ứng tăng mượt mà với số thực (không bao giờ bị kẹt số nguyên)
            s_ambient_noise_float = s_ambient_noise_float * 0.985f + rms_f * 0.015f;
            s_elevated_noise_counter = 0;
        } else {
            // Âm lượng vọt cao > 1.8x (đặc trưng của tiếng người nói / ho / gõ bàn):
            s_elevated_noise_counter++;
            // Nếu âm thanh duy trì cao liên tục trên 3.0 giây (khoảng 50 chunks):
            // Đây là thiết bị ồn mới bật (như quạt số lớn hoặc điều hòa), cho phép sàn ồn bám theo
            if (s_elevated_noise_counter > 50) {
                s_ambient_noise_float = s_ambient_noise_float * 0.99f + rms_f * 0.01f;
            }
            // Nếu là tiếng nói bình thường (< 3s): BỎ QUA, không cho tiếng nói kéo sàn ồn lên!
        }
    }

    if (s_ambient_noise_float < 15.0f) s_ambient_noise_float = 15.0f;
    if (s_ambient_noise_float > 180.0f) s_ambient_noise_float = 180.0f;
}

int audio_dsp_get_ambient_noise(void) {
    return (int)(s_ambient_noise_float + 0.5f);
}

static bool webrtc_vad_eval_gain_x4(const int16_t *buffer, size_t num_samples) {
    if (!s_vad_inst || !buffer || num_samples == 0) return false;
    bool speech_detected = false;
    const size_t frame_len = 480; // 30ms @ 16kHz
    int16_t vad_frame[480];

    for (size_t offset = 0; offset + frame_len <= num_samples; offset += frame_len) {
        // Tiền khuếch đại cố định x4 vào mảng cục bộ (đủ nhạy [VOICE START], tránh kẹt VAD:1 lúc nền im lặng)
        for (size_t i = 0; i < frame_len; i++) {
            int32_t scaled = (int32_t)buffer[offset + i] * 4;
            if (scaled > 32767) scaled = 32767;
            else if (scaled < -32767) scaled = -32767;
            vad_frame[i] = (int16_t)scaled;
        }
        vad_state_t st = vad_process_with_trigger(s_vad_inst, vad_frame);
        if (st == VAD_SPEECH) {
            speech_detected = true;
        }
    }
    return speech_detected;
}

bool audio_vad_raw_webrtc_chunk(const int16_t *buffer, size_t num_samples) {
    return webrtc_vad_eval_gain_x4(buffer, num_samples);
}

bool audio_vad_instant_webrtc_chunk(const int16_t *buffer, size_t num_samples) {
    return audio_vad_instant_with_gain(buffer, num_samples, 3);
}

bool audio_vad_instant_with_gain(const int16_t *buffer, size_t num_samples, int gain) {
    if (gain < 1 || gain > 12) return false;
    if (!s_vad_inst || !buffer || num_samples == 0) return false;
    const size_t frame_len = 480; // 30ms @ 16kHz
    int16_t vad_frame[480];

    bool speech = false;
    for (size_t offset = 0; offset + frame_len <= num_samples; offset += frame_len) {
        for (size_t i = 0; i < frame_len; i++) {
            int32_t scaled = (int32_t)buffer[offset + i] * gain;
            if (scaled > 32767) scaled = 32767;
            else if (scaled < -32767) scaled = -32767;
            vad_frame[i] = (int16_t)scaled;
        }
        if (vad_process(s_vad_inst, vad_frame, 16000, 30) == VAD_SPEECH) {
            speech = true;
        }
    }
    return speech;
}

void audio_vad_reset_trigger(void) {
    if (s_vad_inst) {
        vad_reset_trigger(s_vad_inst);
    }
}

void audio_hal_play_wake_sound(void) {
    // Clear stale wake-word audio even when the speaker is unavailable.
    audio_hal_flush_rx();
    if (!tx_ringbuf) return;
    uint32_t total_ding_ms = (wake_sound_len * 1000) / (24000 * 2);
    ESP_LOGI(TAG, "Playing wake sound (Full Ding-ding %lu ms)...", (unsigned long)total_ding_ms);
    is_turn_active = false;
    is_buffering = false;
    audio_hal_flush_tx();
    s_wake_sound_dma_done_tick = 0;
    s_wake_sound_bytes_pending = wake_sound_len;
    s_is_wake_sound_playing = true;
    s_wake_sound_start_tick = xTaskGetTickCount();
    
    // Phát trọn vẹn toàn bộ chuông Ding-ding gốc (21.600 bytes ~ 450ms ở 24kHz)
    size_t queued = audio_hal_play_chunk(wake_sound_pcm, wake_sound_len);
    if (queued == 0) {
        s_wake_sound_bytes_pending = 0;
        s_wake_sound_dma_done_tick = xTaskGetTickCount();
        s_is_wake_sound_playing = false;
    }
}

bool audio_hal_poll_wake_recording(void) {
    if (!s_is_wake_sound_playing && (s_wake_sound_start_tick == 0)) return true;

    TickType_t now = xTaskGetTickCount();
    // 1. Mốc chính xác từ phần cứng: audio_playback_task đã nạp hết byte cuối vào I2S TX DMA + 220ms (200ms DMA + 20ms tiêu âm)
    if (s_wake_sound_bytes_pending == 0 && s_wake_sound_dma_done_tick != 0) {
        const int32_t remaining = (int32_t)(s_wake_sound_dma_done_tick - now);
        if (remaining > 0) {
            // Preserve the last RX block as pre-roll without opening VAD early.
            const int keep_ms = (MIC_DMA_FRAMES * 1000 + SAMPLE_RATE - 1) / SAMPLE_RATE;
            if (remaining > (int32_t)pdMS_TO_TICKS(keep_ms)) audio_hal_flush_rx();
            return false;
        }
        s_is_wake_sound_playing = false;
        s_wake_sound_start_tick = 0;
        s_wake_sound_dma_done_tick = 0;
        return true;
    }

    // 2. Fallback an toàn chống kẹt (20ms soft-start + 450ms chuông + 70ms biên độ trễ lập lịch/tiêu âm = 540ms)
    uint32_t elapsed_ms = (uint32_t)((now - s_wake_sound_start_tick) * portTICK_PERIOD_MS);
    if (elapsed_ms < 540) {
        audio_hal_flush_rx();
        return false;
    }
    s_wake_sound_bytes_pending = 0;
    s_is_wake_sound_playing = false;
    s_wake_sound_start_tick = 0;
    s_wake_sound_dma_done_tick = 0;
    return true;
}

void audio_hal_flush_rx(void) {
    if (!rx_handle) return;
    int16_t dummy[256];
    size_t bytes_read = 0;
    // Đọc xả sạch bộ đệm DMA RX cho đến khi rỗng hoàn toàn (timeout 0)
    while (i2s_channel_read(rx_handle, dummy, sizeof(dummy), &bytes_read, 0) == ESP_OK && bytes_read > 0) {
        // Xả sạch dữ liệu cũ
    }
}

void audio_hal_start_buffering(void) {
    if (!tx_ringbuf) return;
    s_underruns = 0;
    is_turn_active = true;
    is_buffering = true;
}

void audio_hal_force_start_playing(void) {
    if (is_buffering) {
        is_buffering = false;
        ESP_LOGI(TAG, "Forced start playing (Jitter buffer skipped/finished).");
    }
}

bool audio_hal_wait_tx_flush(void) {
    // Only the playback task acknowledges a flush. No delay on the normal path.
    TickType_t start = xTaskGetTickCount();
    while (s_flush_requested) {
        if (xTaskGetTickCount() - start >= pdMS_TO_TICKS(200)) {
            ESP_LOGE(TAG, "[PLAY_FLUSH] Playback task did not acknowledge flush");
            return false;
        }
        vTaskDelay(1);
    }
    return true;
}

void audio_hal_flush_tx(void) {
    if (!tx_ringbuf) return;
    s_flush_requested = true;
    audio_hal_wait_tx_flush();
}

void audio_hal_play_error_sound(void) {
    if (!tx_ringbuf) return;
    ESP_LOGI(TAG, "Playing error sound...");
    is_turn_active = false;
    is_buffering = false;
    audio_hal_flush_tx(); // Xả sạch âm thanh cũ đồng bộ trước khi phát tiếng báo lỗi
    
    audio_hal_play_chunk(error_sound_pcm, error_sound_len);
    vTaskDelay(pdMS_TO_TICKS(error_sound_len / 48 + 50));
}

void audio_hal_stop_playback(void) {
    if (!tx_ringbuf) return;
    if (s_is_wake_sound_playing) {
        // Bảo vệ tiếng chuông Ding-ding luôn được phát trọn vẹn, không bị ngắt giữa chừng
        return;
    }
    ESP_LOGI(TAG, "Stopping playback immediately & flushing ringbuffer (Barge-In).");
    is_turn_active = false;
    is_buffering = false;
    s_speaker_active = false;
    s_flush_requested = true; // Yêu cầu luồng playback tự xả sạch an toàn
}

bool audio_hal_is_playing(void) {
    bool has_queued = (tx_ringbuf && s_tx_rb_size > 0 && xRingbufferGetCurFreeSize(tx_ringbuf) < s_tx_rb_size);
    return is_turn_active || s_speaker_active || s_dma_pending || s_is_wake_sound_playing || has_queued;
}


