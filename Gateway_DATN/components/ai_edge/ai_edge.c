#include "ai_edge.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "driver/gpio.h"
#include "audio_hal.h"
#include "ai_cloud.h"
#include "sys_core.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "ei_wrapper.h"
#include "mesh_controller.h"
#include "gateway_state_manager.h"
#include "ui_display.h"
#include "thread_commissioner.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>

static const char *TAG = "ai_edge";

#define BOOT_BUTTON_GPIO         0
#define STREAM_CHUNK_SAMPLES            960    // 60ms @ 16kHz
#define CMD_CAPTURE_CHUNKS (EI_COMMAND_BUFFER_SAMPLES / STREAM_CHUNK_SAMPLES)
#define CMD_LOCAL_SPEECH_SAMPLES 24000 // 1500ms from detected onset, excluding pre-roll
#define VOICE_START_MIN_CHUNKS           3      // 180ms liên tục; pre-roll vẫn giữ đầu câu
#define STREAM_SILENCE_TARGET           20     // 20 * 60ms = 1200ms im lặng sau lời nói cuối

// =============================================================================
// UNIFIED VOICE ENDPOINTER (Single Truth VAD State Machine)
// =============================================================================
typedef struct {
    float noise_floor_ema;   // Khởi tạo từ ambient noise, thích ứng khi không có giọng nói
    float speech_rms_ema;    // Khởi tạo 250.0f, thích ứng theo âm lượng người nói
    int   speech_streak;     // Số chunks liên tiếp có tiếng nói
    int   silence_target;
    int   silence_counter;   // Bộ đếm im lặng (chỉ reset khi speech_streak >= 2)
} voice_endpointer_t;

static inline void voice_endpointer_init(voice_endpointer_t *ep) {
    if (!ep) return;
    float amb = (float)audio_dsp_get_ambient_noise();
    if (amb < 15.0f) amb = 15.0f;
    if (amb > 180.0f) amb = 180.0f;
    ep->noise_floor_ema = amb;
    ep->speech_rms_ema = fmaxf(amb * 3.0f, 120.0f);
    ep->silence_target = STREAM_SILENCE_TARGET;
    ep->speech_streak = 0;
    ep->silence_counter = 0;
}

static inline bool voice_endpointer_feed(voice_endpointer_t *ep, const int16_t *chunk, size_t samples,
                                         bool is_speaking_turn, int *out_rms, float *out_thresh, bool *out_webrtc) {
    int rms = audio_vad_get_rms(chunk, samples);
    if (out_rms) *out_rms = rms;

    bool raw_webrtc = is_speaking_turn ? audio_vad_instant_webrtc_chunk(chunk, samples)
                                        : audio_vad_raw_webrtc_chunk(chunk, samples);
    if (out_webrtc) *out_webrtc = raw_webrtc;

    // Ngưỡng tiếng nói động thống nhất (Unified Dynamic Threshold)
    float noise_gate    = ep->noise_floor_ema * 1.65f + 22.0f;
    float rel_gate      = ep->speech_rms_ema * 0.22f;
    float voice_thresh  = fmaxf(noise_gate, rel_gate);
    if (out_thresh) *out_thresh = voice_thresh;

    bool is_speech = false;
    if (!is_speaking_turn) {
        // Trước [VOICE START]: bắt buộc thỏa WebRTC VAD + ngưỡng năng lượng thích ứng sàn ồn (1.75x + 28, sàn 65)
        float start_thresh = fmaxf(ep->noise_floor_ema * 1.75f + 28.0f, 65.0f);
        if (out_thresh) *out_thresh = start_thresh;
        is_speech = raw_webrtc && ((float)rms >= start_thresh);
    } else {
        // A new burst after a pause needs stronger evidence than sustained speech.
        float resume_gate = fmaxf(voice_thresh, ep->noise_floor_ema * 1.75f + 38.0f);
        is_speech = raw_webrtc && rms >= (ep->silence_counter >= 4 ? resume_gate : voice_thresh);
    }

    if (is_speaking_turn) {
        ep->speech_streak = is_speech ? ep->speech_streak + 1 : 0;
        if (ep->speech_streak >= (ep->silence_counter >= 4 ? 3 : 2)) {
            ep->silence_counter = 0;
            ep->silence_target = 15;
            ep->speech_rms_ema = fmaxf(80.0f, ep->speech_rms_ema * 0.85f + rms * 0.15f);
        } else {
            // Unconfirmed bursts can extend the endpoint once, never restart it.
            ep->silence_counter++;
            if (is_speech || rms >= voice_thresh) ep->silence_target = STREAM_SILENCE_TARGET;
        }
    }
    if (!is_speech) {
        if (!raw_webrtc) {
            if (is_speaking_turn) {
                // Khóa tăng noise_floor_ema trong lúc người dùng đang nói (chỉ cho phép giảm nhẹ)
                if ((float)rms < ep->noise_floor_ema) {
                    ep->noise_floor_ema = ep->noise_floor_ema * 0.85f + (float)rms * 0.15f;
                }
            } else {
                if ((float)rms < ep->noise_floor_ema) {
                    ep->noise_floor_ema = ep->noise_floor_ema * 0.80f + (float)rms * 0.20f;
                } else if ((float)rms <= ep->noise_floor_ema * 1.6f) {
                    ep->noise_floor_ema = ep->noise_floor_ema * 0.95f + (float)rms * 0.05f;
                }
            }
            if (ep->noise_floor_ema < 15.0f) ep->noise_floor_ema = 15.0f;
            if (ep->noise_floor_ema > 500.0f) ep->noise_floor_ema = 500.0f;
        }
    }
    return is_speech;
}

static voice_endpointer_t s_endpointer;

#define CMD_INFER_EVT_START      (1 << 0)
static TaskHandle_t audio_task_handle = NULL;
static TaskHandle_t button_task_handle = NULL;
static TaskHandle_t s_cmd_infer_task_handle = NULL;
static int16_t *s_cmd_infer_snapshot = NULL;
static int16_t *s_cmd_infer_centered_buf = NULL;
static uint8_t s_cmd_infer_webrtc_flags[CMD_CAPTURE_CHUNKS] = {0};
static volatile bool s_cmd_infer_busy = false;
static volatile size_t s_cmd_infer_sample_count = 0;
static volatile uint32_t s_edge_turn_id = 0;
static volatile uint32_t s_cmd_infer_turn_id = 0;
static volatile int s_cmd_infer_noise_floor = 25;
static volatile bool s_turn_cloud_attached = false;
static portMUX_TYPE s_infer_mux = portMUX_INITIALIZER_UNLOCKED;

static volatile ai_edge_state_t s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
static volatile int s_responding_silent_cycles = 0;
static volatile bool s_manual_wake_requested = false;
static volatile bool s_manual_finish_requested = false;
static volatile bool s_wakeword_reset_needed = false;
static bool s_cloud_speaking_notified = false;

void ai_edge_finish_speaking(void) {
    bool cancel_pending_wake = false;
    taskENTER_CRITICAL(&s_infer_mux);
    if (s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING ||
        s_edge_state == AI_EDGE_STATE_STREAMING_SPEECH) {
        s_manual_finish_requested = true;
    } else if (s_edge_state == AI_EDGE_STATE_IDLE_WAKEWORD && s_manual_wake_requested) {
        cancel_pending_wake = true;
    }
    taskEXIT_CRITICAL(&s_infer_mux);
    if (cancel_pending_wake) {
        ai_edge_abort();
    }
}

static inline bool is_voice_suppressed(void) {
    return thread_commissioner_is_scanning() || thread_commissioner_is_pairing_active() || sys_core_is_provisioning();
}

void ai_edge_trigger_wake(void) {
    if (is_voice_suppressed()) {
        return;
    }
    bool accepted = false;
    taskENTER_CRITICAL(&s_infer_mux);
    if (s_edge_state == AI_EDGE_STATE_IDLE_WAKEWORD && !s_cmd_infer_busy && !s_manual_wake_requested) {
        s_manual_wake_requested = true;
        accepted = true;
    }
    taskEXIT_CRITICAL(&s_infer_mux);
    if (accepted) {
        ui_display_show_voice_overlay();
    }
}

static bool is_command_device_enabled(const char *cmd_label) {
    if (!cmd_label) return false;
    gateway_device_state_t st;
    gateway_state_get(&st);
    if (strcmp(cmd_label, "bat_den") == 0 || strcmp(cmd_label, "tat_den") == 0) {
        return st.dimmer_registered;
    }
    if (strcmp(cmd_label, "bat_cong_tac") == 0 || strcmp(cmd_label, "tat_cong_tac") == 0) {
        return st.relay_registered;
    }
    return false;
}

static bool is_command_device_online(const char *cmd_label) {
    if (!cmd_label) return false;
    gateway_device_state_t st;
    gateway_state_get(&st);
    if (strcmp(cmd_label, "bat_den") == 0 || strcmp(cmd_label, "tat_den") == 0) {
        return st.dimmer_node_online;
    }
    if (strcmp(cmd_label, "bat_cong_tac") == 0 || strcmp(cmd_label, "tat_cong_tac") == 0) {
        return st.relay_node_online;
    }
    return false;
}

static void dispatch_local_mesh_command(const char *cmd_label) {
    if (!cmd_label) return;
    gateway_device_state_t st;
    gateway_state_get(&st);

    if (strcmp(cmd_label, "bat_den") == 0) {
        if (!st.dimmer_registered) {
            ESP_LOGW(TAG, "Local Edge AI: Đèn chưa được đăng ký vào mạng Thread");
            return;
        }
        if (!st.dimmer_node_online) {
            ESP_LOGW(TAG, "Local Edge AI: Đèn hiện đang Offline, không gửi lệnh");
            return;
        }
        ESP_LOGI(TAG, "Local Edge AI: BẬT ĐÈN (khôi phục mức sáng gần nhất)");
        mesh_controller_set_dimmer(true, 0);
    } else if (strcmp(cmd_label, "tat_den") == 0) {
        if (!st.dimmer_registered) {
            ESP_LOGW(TAG, "Local Edge AI: Đèn chưa được đăng ký vào mạng Thread");
            return;
        }
        if (!st.dimmer_node_online) {
            ESP_LOGW(TAG, "Local Edge AI: Đèn hiện đang Offline, không gửi lệnh");
            return;
        }
        ESP_LOGI(TAG, "Local Edge AI: TẮT ĐÈN");
        mesh_controller_set_dimmer(false, 0);
    } else if (strcmp(cmd_label, "bat_cong_tac") == 0) {
        if (!st.relay_registered) {
            ESP_LOGW(TAG, "Local Edge AI: Relay chưa được đăng ký vào mạng Thread");
            return;
        }
        if (!st.relay_node_online) {
            ESP_LOGW(TAG, "Local Edge AI: Relay hiện đang Offline, không gửi lệnh");
            return;
        }
        ESP_LOGI(TAG, "Local Edge AI: BẬT CÔNG TẮC RELAY");
        mesh_controller_set_relay(true);
    } else if (strcmp(cmd_label, "tat_cong_tac") == 0) {
        if (!st.relay_registered) {
            ESP_LOGW(TAG, "Local Edge AI: Relay chưa được đăng ký vào mạng Thread");
            return;
        }
        if (!st.relay_node_online) {
            ESP_LOGW(TAG, "Local Edge AI: Relay hiện đang Offline, không gửi lệnh");
            return;
        }
        ESP_LOGI(TAG, "Local Edge AI: TẮT CÔNG TẮC RELAY");
        mesh_controller_set_relay(false);
    } else {
        ESP_LOGW(TAG, "Bỏ qua nhãn không thuộc hệ thống (như quạt hoặc unknown): %s", cmd_label);
    }
}

// Chốt lượt lên Cloud hoặc dọn dẹp Offline nguyên tử trong cùng 1 critical section với s_cmd_infer_busy = false
static void cmd_infer_finalize_cloud_turn(uint32_t local_turn_id, bool log_hybrid, const char *last_lbl, float last_conf) {
    bool wifi_ok = sys_core_is_wifi_connected();
    bool is_valid_turn = false;
    bool can_commit = false;
    bool need_end_turn = false;
    bool do_offline_cleanup = false;

    taskENTER_CRITICAL(&s_infer_mux);
    is_valid_turn = (local_turn_id == s_edge_turn_id && s_edge_state != AI_EDGE_STATE_IDLE_WAKEWORD);
    can_commit = (wifi_ok && s_turn_cloud_attached);
    if (is_valid_turn) {
        if (can_commit) {
            need_end_turn = (s_edge_state == AI_EDGE_STATE_AI_RESPONDING);
        } else {
            s_edge_turn_id++;
            s_turn_cloud_attached = false;
            s_manual_finish_requested = false;
            s_wakeword_reset_needed = true;
            s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
            do_offline_cleanup = true;
        }
    }
    s_cmd_infer_busy = false;
    taskEXIT_CRITICAL(&s_infer_mux);

    if (!is_valid_turn) {
        return;
    }

    if (log_hybrid) {
        ESP_LOGI(TAG, ">>> [HYBRID ROUTING (ASYNC)] Model 2 không khớp / Offline ('%s': %.1f%%) -> Commit buffer sang Gemini Live! <<<",
                 last_lbl ? last_lbl : "none", last_conf * 100.0f);
    }

    if (can_commit) {
        if (need_end_turn) ai_cloud_end_turn_buffered_auto();
        else ai_cloud_commit_turn();
    } else if (do_offline_cleanup) {
        ESP_LOGE(TAG, ">>> [OFFLINE FALLBACK] Ngoại tuyến hoặc lỗi kết nối Live API! <<<");
        audio_hal_play_error_sound();
        ui_display_hide_voice_overlay();
        s_cloud_speaking_notified = false;
        ai_cloud_stop_session();
    }
}

// Chốt nhanh khi Model 2 đã nhận diện chắc chắn câu lệnh ngắn nhưng thiết bị chưa ghép nối hoặc đang ngoại tuyến:
// - Nếu có Wi-Fi & phiên Cloud: gửi clientContent tiếng Việt trực tiếp (tránh xả audio ngắn để STT nghe nhầm thành từ tiếng Anh).
// - Nếu không có Wi-Fi: phát âm báo lỗi và đóng overlay gọn gàng.
static void cmd_infer_finalize_unmet_command(uint32_t local_turn_id, const char *cmd_label, float conf, bool is_registered) {
    bool wifi_ok = sys_core_is_wifi_connected();
    bool is_valid_turn = false;
    bool report_via_cloud = false;
    bool do_offline_cleanup = false;

    taskENTER_CRITICAL(&s_infer_mux);
    is_valid_turn = (local_turn_id == s_edge_turn_id && s_edge_state != AI_EDGE_STATE_IDLE_WAKEWORD);
    if (is_valid_turn) {
        s_edge_turn_id++;
        s_manual_finish_requested = false;
        if (wifi_ok && s_turn_cloud_attached) {
            s_edge_state = AI_EDGE_STATE_AI_RESPONDING;
            report_via_cloud = true;
        } else {
            s_turn_cloud_attached = false;
            s_wakeword_reset_needed = true;
            s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
            do_offline_cleanup = true;
        }
    }
    s_cmd_infer_busy = false;
    taskEXIT_CRITICAL(&s_infer_mux);

    if (!is_valid_turn) {
        return;
    }

    if (report_via_cloud) {
        ESP_LOGW(TAG, ">>> [UNMET LOCAL CMD (%.1f%%)] '%s' (%s) -> Gửi trực tiếp ngữ cảnh sang Gemini Live! <<<",
                 conf * 100.0f, cmd_label ? cmd_label : "?", is_registered ? "Offline" : "Chưa ghép nối");
        ai_cloud_report_unmet_local_command(cmd_label, is_registered);
    } else if (do_offline_cleanup) {
        ESP_LOGW(TAG, ">>> [UNMET LOCAL CMD OFFLINE] '%s' (%s) khi mất Wi-Fi -> Phát âm báo lỗi! <<<",
                 cmd_label ? cmd_label : "?", is_registered ? "Offline" : "Chưa ghép nối");
        audio_hal_play_error_sound();
        ui_display_hide_voice_overlay();
        s_cloud_speaking_notified = false;
        ai_cloud_stop_session();
    }
}

// Luồng suy luận Model 2 bất đồng bộ (Core 1, Priority 4, Stack 24KB trong PSRAM)
// Giúp audio_recording_task (Priority 6) không bao giờ bị nghẽn DMA I2S mic trong 200-400ms!
static void cmd_infer_task(void *arg) {
    ESP_LOGI(TAG, "Decoupled Command Inference Task Started on Core %d (Priority 4, 24KB PSRAM Stack).", xPortGetCoreID());

    while (1) {
        uint32_t notify_bits = 0;
        if (xTaskNotifyWait(0, 0xFFFFFFFF, &notify_bits, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        if (!(notify_bits & CMD_INFER_EVT_START) || !s_cmd_infer_snapshot || s_cmd_infer_sample_count == 0) {
            taskENTER_CRITICAL(&s_infer_mux);
            s_cmd_infer_busy = false;
            taskEXIT_CRITICAL(&s_infer_mux);
            continue;
        }

        taskENTER_CRITICAL(&s_infer_mux);
        s_cmd_infer_busy = true;
        uint32_t local_turn_id = s_cmd_infer_turn_id;
        size_t raw_samples = s_cmd_infer_sample_count;
        int ambient_noise = s_cmd_infer_noise_floor;
        uint8_t local_webrtc_flags[CMD_CAPTURE_CHUNKS];
        memcpy(local_webrtc_flags, s_cmd_infer_webrtc_flags, sizeof(local_webrtc_flags));
        taskEXIT_CRITICAL(&s_infer_mux);

        int num_chunks = raw_samples / STREAM_CHUNK_SAMPLES;
        if (num_chunks > CMD_CAPTURE_CHUNKS) num_chunks = CMD_CAPTURE_CHUNKS;

        // Bước 1: Tính mảng chunk_rms & đếm số chunk có cờ WebRTC trong snapshot thực tế
        int chunk_rms[CMD_CAPTURE_CHUNKS] = {0};
        int max_speech_rms = 0;
        for (int k = 0; k < num_chunks; k++) {
            chunk_rms[k] = audio_vad_get_rms(&s_cmd_infer_snapshot[k * STREAM_CHUNK_SAMPLES], STREAM_CHUNK_SAMPLES);
            if (chunk_rms[k] > max_speech_rms) {
                max_speech_rms = chunk_rms[k];
            }
        }

        int min_ambient_gate = ambient_noise * 2 + 20;
        int rel_peak_gate = (int)(max_speech_rms * 0.32f);
        int user_voice_thresh = (min_ambient_gate > rel_peak_gate) ? min_ambient_gate : rel_peak_gate;

        int b_ambient_gate = (int)(ambient_noise * 1.6f + 15.0f);
        int b_rel_gate = (int)(max_speech_rms * 0.18f);
        int boundary_thresh = (b_ambient_gate > b_rel_gate) ? b_ambient_gate : b_rel_gate;

        // Bước 3: Đếm tổng chunk giọng nói (user_voice_thresh) & xác định biên âm tiết mềm (boundary_thresh)
        int first_speech_chunk = -1;
        int last_speech_chunk = -1;
        int b_first_chunk = -1;
        int b_last_chunk = -1;
        int total_user_chunks = 0;
        int tail_active_chunks = 0;
        int silence_gap = 0;
        int b_silence_gap = 0;
        bool main_utterance_closed = false;
        bool b_utterance_closed = false;

        for (int k = 0; k < num_chunks; k++) {
            if (chunk_rms[k] >= boundary_thresh) {
                if (b_first_chunk == -1) b_first_chunk = k;
                if (!b_utterance_closed) {
                    b_last_chunk = k;
                }
                b_silence_gap = 0;
            } else if (b_first_chunk != -1) {
                b_silence_gap++;
                if (b_silence_gap >= 3) {
                    b_utterance_closed = true;
                }
            }

            if (chunk_rms[k] >= user_voice_thresh) {
                if (first_speech_chunk == -1) first_speech_chunk = k;
                if (!main_utterance_closed) {
                    last_speech_chunk = k;
                }
                silence_gap = 0;
                total_user_chunks++;
                if (k >= 20) {
                    tail_active_chunks++;
                }
            } else {
                if (first_speech_chunk != -1) {
                    silence_gap++;
                    if (silence_gap >= 3) {
                        main_utterance_closed = true;
                    }
                }
            }
        }

        int speech_span_chunks = (first_speech_chunk != -1 && last_speech_chunk >= first_speech_chunk) ?
                                 (last_speech_chunk - first_speech_chunk + 1) : 0;

        // Speech duration is checked before scheduling this worker.
        int quiet_chunks[CMD_CAPTURE_CHUNKS];
        int quiet_count = 0;
        int quiet_limit = ambient_noise * 2 + 25;
        if (quiet_limit < 70) quiet_limit = 70;
        for (int k = 0; k < num_chunks && quiet_count < CMD_CAPTURE_CHUNKS; k++) {
            if (chunk_rms[k] <= quiet_limit) {
                quiet_chunks[quiet_count++] = k;
            }
        }

        // Pad only after measuring the actual captured frames.
        if (raw_samples < EI_COMMAND_BUFFER_SAMPLES) {
            size_t pad_pos = raw_samples;
            int q_step = 0;
            if (quiet_count > 0) {
                while (pad_pos < EI_COMMAND_BUFFER_SAMPLES) {
                    int qk = quiet_chunks[q_step % quiet_count];
                    const int16_t *bg_chunk = &s_cmd_infer_snapshot[qk * STREAM_CHUNK_SAMPLES];
                    size_t to_copy = EI_COMMAND_BUFFER_SAMPLES - pad_pos;
                    if (to_copy > STREAM_CHUNK_SAMPLES) to_copy = STREAM_CHUNK_SAMPLES;
                    bool reverse = ((q_step & 1) == 1);
                    for (size_t idx = 0; idx < to_copy; idx++) {
                        size_t src_idx = reverse ? (STREAM_CHUNK_SAMPLES - 1 - idx) : idx;
                        s_cmd_infer_snapshot[pad_pos + idx] = bg_chunk[src_idx];
                    }
                    pad_pos += to_copy;
                    q_step++;
                }
            } else if (num_chunks > 0) {
                const int16_t *bg_chunk = &s_cmd_infer_snapshot[(num_chunks - 1) * STREAM_CHUNK_SAMPLES];
                while (pad_pos < EI_COMMAND_BUFFER_SAMPLES) {
                    size_t to_copy = EI_COMMAND_BUFFER_SAMPLES - pad_pos;
                    if (to_copy > STREAM_CHUNK_SAMPLES) to_copy = STREAM_CHUNK_SAMPLES;
                    bool reverse = ((q_step & 1) == 1);
                    for (size_t idx = 0; idx < to_copy; idx++) {
                        size_t src_idx = reverse ? (STREAM_CHUNK_SAMPLES - 1 - idx) : idx;
                        s_cmd_infer_snapshot[pad_pos + idx] = bg_chunk[src_idx];
                    }
                    pad_pos += to_copy;
                    q_step++;
                }
            }
        }
        size_t samples_available = EI_COMMAND_BUFFER_SAMPLES;

        // Căn tâm câu nói bằng Trọng tâm năng lượng (Energy-Weighted Centroid) trên biên âm tiết mềm
        int c_first = (b_first_chunk != -1 && b_last_chunk >= b_first_chunk) ? b_first_chunk : first_speech_chunk;
        int c_last = (b_first_chunk != -1 && b_last_chunk >= b_first_chunk) ? b_last_chunk : last_speech_chunk;
        int speech_center_sample = 4800 + (EI_COMMAND_WINDOW_SAMPLES / 2);
        if (c_first != -1 && c_last >= c_first) {
            int64_t weighted_sum = 0;
            int64_t total_weight = 0;
            for (int k = c_first; k <= c_last; k++) {
                if (chunk_rms[k] >= boundary_thresh) {
                    int w = chunk_rms[k] - boundary_thresh;
                    if (w > 0) {
                        int chunk_center = k * STREAM_CHUNK_SAMPLES + (STREAM_CHUNK_SAMPLES / 2);
                        weighted_sum += (int64_t)w * (int64_t)chunk_center;
                        total_weight += (int64_t)w;
                    }
                }
            }
            if (total_weight > 0) {
                speech_center_sample = (int)(weighted_sum / total_weight);
            } else {
                int speech_start_sample = c_first * STREAM_CHUNK_SAMPLES;
                int speech_end_sample = (c_last + 1) * STREAM_CHUNK_SAMPLES;
                speech_center_sample = (speech_start_sample + speech_end_sample) / 2;
            }
        }

        const int MAX_OFFSET = (samples_available >= EI_COMMAND_WINDOW_SAMPLES) ? (samples_available - EI_COMMAND_WINDOW_SAMPLES) : 0;
        int desired_offset = speech_center_sample - (EI_COMMAND_WINDOW_SAMPLES / 2);

        bool use_left_pad = (desired_offset < 0) && (s_cmd_infer_centered_buf != NULL);
        const int16_t *slice_ptrs[3] = { NULL, NULL, NULL };
        int slice_offsets[3] = { 0, 0, 0 };
        const char *slice_names[3] = { "", "", "" };

        if (use_left_pad) {
            int left_pad = -desired_offset;
            if (left_pad > 3200) left_pad = 3200; // Giới hạn tối đa 200ms (3200 mẫu)
            size_t copy_samples = EI_COMMAND_WINDOW_SAMPLES - (size_t)left_pad;
            if (copy_samples > samples_available) copy_samples = samples_available;
            if (quiet_count > 0) {
                int filled = 0;
                int q_step = 0;
                while (filled < left_pad) {
                    int qk = quiet_chunks[q_step % quiet_count];
                    const int16_t *bg_chunk = &s_cmd_infer_snapshot[qk * STREAM_CHUNK_SAMPLES];
                    int to_copy = left_pad - filled;
                    if (to_copy > STREAM_CHUNK_SAMPLES) to_copy = STREAM_CHUNK_SAMPLES;
                    bool reverse = ((q_step & 1) == 1);
                    for (int idx = 0; idx < to_copy; idx++) {
                        int src_idx = reverse ? (STREAM_CHUNK_SAMPLES - 1 - idx) : idx;
                        s_cmd_infer_centered_buf[filled + idx] = bg_chunk[src_idx];
                    }
                    filled += to_copy;
                    q_step++;
                }
            } else {
                memset(s_cmd_infer_centered_buf, 0, (size_t)left_pad * sizeof(int16_t));
            }
            memcpy(&s_cmd_infer_centered_buf[left_pad], s_cmd_infer_snapshot, copy_samples * sizeof(int16_t));

            slice_ptrs[0] = s_cmd_infer_centered_buf;
            slice_offsets[0] = -left_pad;
            slice_names[0] = "1/3 - Centered (Left-Pad)";

            slice_ptrs[1] = &s_cmd_infer_snapshot[0];
            slice_offsets[1] = 0;
            slice_names[1] = "2/3 - Natural Start";

            int s3_off = (MAX_OFFSET >= 2000) ? 2000 : MAX_OFFSET;
            slice_ptrs[2] = (s3_off > 0 && (size_t)(s3_off + EI_COMMAND_WINDOW_SAMPLES) <= samples_available)
                            ? &s_cmd_infer_snapshot[s3_off] : NULL;
            slice_offsets[2] = s3_off;
            slice_names[2] = "3/3 - Late Shift";
        } else {
            int slice1_offset = (desired_offset < 0) ? 0 : desired_offset;
            if (slice1_offset > MAX_OFFSET) slice1_offset = MAX_OFFSET;

            int slice2_offset = (slice1_offset <= (MAX_OFFSET / 2)) ? (slice1_offset + 2400) : (slice1_offset - 2400);
            if (slice2_offset < 0) slice2_offset = 0;
            if (slice2_offset > MAX_OFFSET) slice2_offset = MAX_OFFSET;

            int slice3_offset = (slice1_offset >= 1600) ? (slice1_offset - 1800) : (slice1_offset + EI_COMMAND_SLICE2_OFFSET);
            if (slice3_offset < 0) slice3_offset = 0;
            if (slice3_offset > MAX_OFFSET) slice3_offset = MAX_OFFSET;

            slice_ptrs[0] = &s_cmd_infer_snapshot[slice1_offset];
            slice_offsets[0] = slice1_offset;
            slice_names[0] = "1/3 - Centroid";

            slice_ptrs[1] = (slice2_offset != slice1_offset && (size_t)(slice2_offset + EI_COMMAND_WINDOW_SAMPLES) <= samples_available)
                            ? &s_cmd_infer_snapshot[slice2_offset] : NULL;
            slice_offsets[1] = slice2_offset;
            slice_names[1] = "2/3 - Adaptive Shift";

            slice_ptrs[2] = (slice3_offset != slice1_offset && slice3_offset != slice2_offset &&
                             (size_t)(slice3_offset + EI_COMMAND_WINDOW_SAMPLES) <= samples_available)
                            ? &s_cmd_infer_snapshot[slice3_offset] : NULL;
            slice_offsets[2] = slice3_offset;
            slice_names[2] = "3/3 - Balanced Shift";
        }

        const char *best_valid_lbl = NULL;
        float best_valid_conf = 0.0f;
        const char *best_valid_slice_name = NULL;
        int best_valid_slice_offset = 0;
        int valid_match_count = 0;
        bool has_cross_slice_conflict = false;
        const char *conflict_lbl_a = NULL;
        const char *conflict_lbl_b = NULL;

        const char *best_unavail_lbl = NULL;
        float best_unavail_conf = 0.0f;
        int unavail_match_count = 0;

        float natural_unknown_conf = 0.0f;
        float last_conf = 0.0f;
        const char *last_lbl = "unknown";
        int64_t infer_start_us = esp_timer_get_time();

        for (int s = 0; s < 3; s++) {
            taskENTER_CRITICAL(&s_infer_mux);
            bool aborted_mid_loop = (local_turn_id != s_edge_turn_id || s_edge_state == AI_EDGE_STATE_IDLE_WAKEWORD);
            taskEXIT_CRITICAL(&s_infer_mux);
            if (aborted_mid_loop) {
                ESP_LOGW(TAG, ">>> [MODEL 2 ABORTED] Turn ID changed (%lu != %lu) or IDLE -> Bỏ qua kết quả! <<<",
                         (unsigned long)local_turn_id, (unsigned long)s_edge_turn_id);
                best_valid_lbl = NULL;
                best_unavail_lbl = NULL;
                has_cross_slice_conflict = false;
                break;
            }
            if (!slice_ptrs[s]) {
                continue;
            }
            if (s > 0) {
                // Nhường CPU 10ms giữa các lát cắt để nuôi Watchdog IDLE1
                vTaskDelay(pdMS_TO_TICKS(10));
            }
            float conf = 0.0f;
            const char *lbl = NULL;

            ESP_LOGI(TAG, ">>> [MODEL 2 ASYNC - SLICE %s] Offset: %d samples <<<",
                     slice_names[s], slice_offsets[s]);

            bool match = ei_command_classify(slice_ptrs[s], EI_COMMAND_WINDOW_SAMPLES, &conf, &lbl);
            last_conf = conf;
            if (lbl) last_lbl = lbl;

            if (!match && slice_offsets[s] >= 0 && lbl != NULL) {
                if (strcmp(lbl, "unknown") == 0 && conf > natural_unknown_conf) {
                    natural_unknown_conf = conf;
                }
            }

            if (match && lbl != NULL) {
                bool is_two_syllable_cmd = (strcmp(lbl, "bat_den") == 0 || strcmp(lbl, "tat_den") == 0);
                if (is_two_syllable_cmd && speech_span_chunks >= 18 && total_user_chunks >= 15 && conf < 0.76f) {
                    ESP_LOGW(TAG, ">>> [SPAN MISMATCH] Câu nói rất dài (Span=%d, Active=%d) với điểm '%s' (%.1f%% < 76%%) -> Bỏ qua! <<<",
                             speech_span_chunks, total_user_chunks, lbl, conf * 100.0f);
                    continue;
                }

                // Kiểm tra đồng thuận nhãn giữa các lát cắt: nếu 2 lát cắt của cùng 1 câu nói
                // ra 2 lệnh khác nhau (vd: Slice 1 'tat_cong_tac' nhưng Slice 2 'tat_den'),
                // đánh dấu mâu thuẫn để chuyển mượt sang Gemini Live (đã buffer sẵn PCM), tuyệt đối không bật/tắt nhầm thiết bị!
                const char *prior_cmd_lbl = best_valid_lbl ? best_valid_lbl : best_unavail_lbl;
                if (prior_cmd_lbl != NULL && strcmp(prior_cmd_lbl, lbl) != 0) {
                    has_cross_slice_conflict = true;
                    conflict_lbl_a = prior_cmd_lbl;
                    conflict_lbl_b = lbl;
                    ESP_LOGW(TAG, ">>> [SLICE CONFLICT] Mâu thuẫn nhãn giữa các lát cắt ('%s' vs '%s') -> Chuyển Gemini Live xử lý chính xác! <<<",
                             conflict_lbl_a, conflict_lbl_b);
                    break;
                }

                if (is_command_device_enabled(lbl)) {
                    valid_match_count++;
                    if (conf > best_valid_conf) {
                        best_valid_lbl = lbl;
                        best_valid_conf = conf;
                        best_valid_slice_name = slice_names[s];
                        best_valid_slice_offset = slice_offsets[s];
                    }
                    // Evaluate every distinct crop to detect competing commands.
                } else {
                    unavail_match_count++;
                    ESP_LOGI(TAG, ">>> [LOCAL IGNORE]: Khớp nhãn '%s' (%.1f%%) nhưng thiết bị chưa ghép nối! <<<",
                             lbl, conf * 100.0f);
                    if (conf > best_unavail_conf) {
                        best_unavail_lbl = lbl;
                        best_unavail_conf = conf;
                    }
                }
            }
        }

        // Chốt kiểm tra Đồng thuận (Cross-Slice Consensus):
        // 1. Nếu 2 lát cắt mâu thuẫn nhãn lệnh -> Không thực thi cục bộ, giao toàn bộ buffer cho Gemini Live.
        // 2. Nếu chỉ duy nhất lát bù biên âm nhân tạo (Left-Pad, Offset < 0) khớp yếu (< 80%),
        //    trong khi các lát tự nhiên (Offset >= 0) không xác nhận và báo unknown cao (>= 60%) -> Giao cho Gemini Live.
        if (has_cross_slice_conflict) {
            best_valid_lbl = NULL;
            best_unavail_lbl = NULL;
        } else if (best_valid_lbl != NULL &&
                   valid_match_count == 1 &&
                   best_valid_slice_offset < 0 &&
                   best_valid_conf < 0.80f &&
                   natural_unknown_conf >= 0.60f) {
            ESP_LOGW(TAG, ">>> [CONSENSUS GUARD] Chỉ lát đệm nhân tạo (Offset=%d) khớp yếu '%s' (%.1f%% < 80%%) nhưng lát tự nhiên báo unknown %.1f%% -> Chuyển Gemini Live! <<<",
                     best_valid_slice_offset, best_valid_lbl, best_valid_conf * 100.0f, natural_unknown_conf * 100.0f);
            best_valid_lbl = NULL;
        } else if (best_unavail_lbl != NULL &&
                   unavail_match_count == 1 &&
                   best_unavail_conf < 0.80f &&
                   natural_unknown_conf >= 0.60f) {
            best_unavail_lbl = NULL;
        }

        // Distinct windows must agree. A single confident crop must not
        // choose the actuator, nor stop evaluation before a conflicting crop.
        if (valid_match_count < 2) best_valid_lbl = NULL;
        if (unavail_match_count < 2) best_unavail_lbl = NULL;

        if (best_valid_lbl && is_command_device_online(best_valid_lbl)) {
            taskENTER_CRITICAL(&s_infer_mux);
            bool is_valid_match = (local_turn_id == s_edge_turn_id && s_edge_state != AI_EDGE_STATE_IDLE_WAKEWORD);
            if (is_valid_match) {
                s_edge_turn_id++;
                s_turn_cloud_attached = false;
                s_manual_finish_requested = false;
                s_wakeword_reset_needed = true;
                s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
            }
            s_cmd_infer_busy = false;
            taskEXIT_CRITICAL(&s_infer_mux);

            if (is_valid_match) {
                uint32_t infer_ms = (uint32_t)((esp_timer_get_time() - infer_start_us) / 1000);
                ESP_LOGW(TAG, "==================================================");
                ESP_LOGW(TAG, ">>> [LOCAL COMMAND SUCCESS - SLICE %s (ASYNC)]: '%s' (Confidence: %.1f%%, %lums) <<<",
                         best_valid_slice_name, best_valid_lbl, best_valid_conf * 100.0f, (unsigned long)infer_ms);
                ESP_LOGW(TAG, "==================================================");
                dispatch_local_mesh_command(best_valid_lbl);
                ui_display_notify_command_executed(best_valid_lbl, (int)infer_ms);
                s_cloud_speaking_notified = false;
                ai_cloud_cancel_turn();
            } else {
                ESP_LOGW(TAG, ">>> [MODEL 2 STALE RESULT] Turn đã bị hủy trước khi khớp lệnh '%s' -> Bỏ qua! <<<", best_valid_lbl);
            }
            continue;
        }

        // Nếu Model 2 khớp lệnh đơn gọn gàng (>= 65%) nhưng thiết bị chưa ghép nối hoặc đang Offline:
        // Không gửi raw audio lên Cloud (tránh STT nghe nhầm "bật đèn" thành "But then"), báo trực tiếp ngữ cảnh rõ ràng.
        const char *unmet_lbl = best_valid_lbl ? best_valid_lbl : best_unavail_lbl;
        float unmet_conf = best_valid_lbl ? best_valid_conf : best_unavail_conf;
        if (unmet_lbl != NULL && tail_active_chunks == 0 && speech_span_chunks <= 16) {
            bool unmet_reg = is_command_device_enabled(unmet_lbl);
            cmd_infer_finalize_unmet_command(local_turn_id, unmet_lbl, unmet_conf, unmet_reg);
            continue;
        }

        // Các trường hợp câu hỏi mở / câu ghép nhiều lệnh -> Commit buffer audio sang Google Live API
        cmd_infer_finalize_cloud_turn(local_turn_id, true, last_lbl, last_conf);
    }
}

static void audio_recording_task(void *arg) {
    (void)arg;
    ESP_LOGI(TAG, "Audio Processing Task Started (Dual-Model Edge Impulse Engine).");

    // Khởi tạo Model 1 (Hey Cherry) và Model 2 (Smart Home Control)
    const bool wake_ready = ei_wakeword_init();
    const bool command_ready = ei_command_init();
    if (!wake_ready) ESP_LOGE(TAG, "Wake model unavailable, manual trigger only");
    if (!command_ready) ESP_LOGE(TAG, "Command model unavailable, using cloud fallback");

    // 1. Buffer lát cắt Wake Word (4000 mẫu = 250ms @ 16kHz = 8000 bytes trong PSRAM)
    size_t wake_slice_size = ei_wakeword_get_slice_size();
    if (wake_slice_size == 0) wake_slice_size = EI_WAKEWORD_SLICE_SAMPLES;
    int16_t *wake_slice_buffer = (int16_t *)heap_caps_malloc(wake_slice_size * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!wake_slice_buffer) wake_slice_buffer = (int16_t *)heap_caps_malloc(wake_slice_size * sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!wake_slice_buffer) wake_slice_buffer = (int16_t *)malloc(wake_slice_size * sizeof(int16_t));

    // 2. Buffer streaming 60ms cho mic (960 mẫu @ 16kHz = 1920 bytes)
    int16_t *stream_chunk_buffer = (int16_t *)heap_caps_malloc(STREAM_CHUNK_SAMPLES * sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!stream_chunk_buffer) stream_chunk_buffer = (int16_t *)malloc(STREAM_CHUNK_SAMPLES * sizeof(int16_t));

    if (!wake_slice_buffer || !stream_chunk_buffer) {
        ESP_LOGE(TAG, "Failed to allocate critical audio buffers (wake=%p, stream=%p) -> Aborting audio_task!",
                 wake_slice_buffer, stream_chunk_buffer);
        if (wake_slice_buffer) free(wake_slice_buffer);
        if (stream_chunk_buffer) free(stream_chunk_buffer);
        vTaskDeleteWithCaps(NULL);
        return;
    }

    // Capture includes the 1500ms command budget plus pre-roll and one boundary chunk.
    int16_t *cmd_audio_buffer = NULL;
    if (command_ready && s_cmd_infer_snapshot && s_cmd_infer_task_handle) {
        cmd_audio_buffer = (int16_t *)heap_caps_malloc(EI_COMMAND_BUFFER_SAMPLES * sizeof(int16_t), MALLOC_CAP_SPIRAM);
        if (!cmd_audio_buffer) ESP_LOGE(TAG, "No command buffer, using cloud fallback");
    }

    // 6. Buffer Pre-roll 480ms (8 chunks * 60ms = 3 chunks trigger + 300ms đệm trước âm tiết đầu)
    #define PREROLL_CHUNKS 8
    #define PREROLL_BUFFER_SIZE (PREROLL_CHUNKS * STREAM_CHUNK_SAMPLES * sizeof(int16_t))
    int16_t (*s_preroll_buffer)[STREAM_CHUNK_SAMPLES] = (int16_t (*)[STREAM_CHUNK_SAMPLES])heap_caps_malloc(PREROLL_BUFFER_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_preroll_buffer) {
        s_preroll_buffer = (int16_t (*)[STREAM_CHUNK_SAMPLES])malloc(PREROLL_BUFFER_SIZE);
    }
    if (s_preroll_buffer) {
        memset(s_preroll_buffer, 0, PREROLL_BUFFER_SIZE);
    } else {
        ESP_LOGE(TAG, "Failed to allocate s_preroll_buffer in PSRAM!");
    }
    uint8_t s_preroll_webrtc[PREROLL_CHUNKS] = {0};
    uint8_t cmd_webrtc_flags[CMD_CAPTURE_CHUNKS] = {0};
    size_t cmd_elapsed_from_onset = 0;
    int preroll_count = 0;
    int preroll_idx = 0;

    size_t local_samples = 0;
    bool command_speech_started = false;
    bool wake_dma_flushed = false;
    int command_total_chunks = 0;
    int cmd_start_voice_streak = 0;
    bool cmd_inference_dispatched = false;

    int streaming_counter = 0;
    int64_t voice_start_us = 0;
    int responding_log_counter = 0;
    int prev_wake_rms = 0;
    bool was_waiting_infer = false;
    bool was_voice_suppressed = false;

    ESP_LOGI(TAG, "==================================================");
    ESP_LOGI(TAG, " HỆ THỐNG LẮNG NGHE ĐÃ SẴN SÀNG (HYBRID DUAL-MODEL)!");
    ESP_LOGI(TAG, " - Wake Word: 'Hey Cherry' (Uniform Continuous MFCC + 16-Subframe Verifier)");
    ESP_LOGI(TAG, " - Command Control: 6 Smart Home Labels (1.5s Buffer, Decoupled Core 1 Task)");
    ESP_LOGI(TAG, " - Cloud AI: Google Gemini Live API Streaming");
    ESP_LOGI(TAG, "==================================================");

    // Xả sạch xung DC khởi động tích tụ trong I2S RX DMA suốt quá trình boot Wi-Fi/MQTT trước khi lắng nghe
    audio_hal_flush_rx();
    audio_hal_reset_dc_filter();
    audio_vad_reset_trigger();
    ei_wakeword_reset();

    while (1) {
        switch (s_edge_state) {
            case AI_EDGE_STATE_IDLE_WAKEWORD: {
                if (is_voice_suppressed()) {
                    bool cleared_wake = false;
                    taskENTER_CRITICAL(&s_infer_mux);
                    if (s_manual_wake_requested) {
                        s_manual_wake_requested = false;
                        cleared_wake = true;
                    }
                    taskEXIT_CRITICAL(&s_infer_mux);
                    if (cleared_wake) {
                        ui_display_hide_voice_overlay();
                    }
                    was_voice_suppressed = true;
                    prev_wake_rms = 0;
                    vTaskDelay(pdMS_TO_TICKS(50));
                    break;
                }
                if (was_voice_suppressed) {
                    was_voice_suppressed = false;
                    audio_hal_flush_rx();
                    ei_wakeword_reset();
                }

                // Mutually Exclusive Guard: Không chạy Wake Word khi Model 2 đang suy luận
                taskENTER_CRITICAL(&s_infer_mux);
                bool infer_busy_idle = s_cmd_infer_busy;
                taskEXIT_CRITICAL(&s_infer_mux);
                if (infer_busy_idle) {
                    was_waiting_infer = true;
                    vTaskDelay(pdMS_TO_TICKS(10));
                    break;
                }
                if (was_waiting_infer) {
                    was_waiting_infer = false;
                    audio_hal_flush_rx();
                    ei_wakeword_reset();
                }

                // Single-Owner Wakeword Reset (chỉ thực thi trên audio_recording_task)
                bool do_ww_reset = false;
                taskENTER_CRITICAL(&s_infer_mux);
                if (s_wakeword_reset_needed) {
                    s_wakeword_reset_needed = false;
                    do_ww_reset = true;
                }
                taskEXIT_CRITICAL(&s_infer_mux);
                if (do_ww_reset) {
                    ei_wakeword_reset();
                }

                // Kiểm tra yêu cầu kích hoạt thủ công từ nút nhấn BOOT / màn hình cảm ứng
                bool manual_wake = false;
                uint32_t wake_turn_id = 0;
                taskENTER_CRITICAL(&s_infer_mux);
                if (s_manual_wake_requested) {
                    s_manual_wake_requested = false;
                    s_manual_finish_requested = false;
                    s_cloud_speaking_notified = false;
                    s_turn_cloud_attached = false;
                    s_edge_turn_id++;
                    wake_turn_id = s_edge_turn_id;
                    s_edge_state = AI_EDGE_STATE_COMMAND_LISTENING;
                    manual_wake = true;
                }
                taskEXIT_CRITICAL(&s_infer_mux);

                if (manual_wake) {
                    prev_wake_rms = 0;
                    ESP_LOGI(TAG, "**************************************************");
                    ESP_LOGI(TAG, ">>> KÍCH HOẠT THỦ CÔNG (NÚT BOOT / MÀN HÌNH CẢM ỨNG)! <<<");
                    ESP_LOGI(TAG, "**************************************************");

                    local_samples = 0;
                    command_speech_started = false;
                    wake_dma_flushed = false;
                    command_total_chunks = 0;
                    cmd_start_voice_streak = 0;
                    cmd_inference_dispatched = false;
                    voice_endpointer_init(&s_endpointer);
                    preroll_count = 0;
                    preroll_idx = 0;
                    if (s_preroll_buffer) memset(s_preroll_buffer, 0, PREROLL_BUFFER_SIZE);
                    memset(s_preroll_webrtc, 0, sizeof(s_preroll_webrtc));
                    memset(cmd_webrtc_flags, 0, sizeof(cmd_webrtc_flags));
                    if (cmd_audio_buffer) memset(cmd_audio_buffer, 0, EI_COMMAND_BUFFER_SAMPLES * sizeof(int16_t));

                    taskENTER_CRITICAL(&s_infer_mux);
                    bool still_valid = (s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING && s_edge_turn_id == wake_turn_id);
                    taskEXIT_CRITICAL(&s_infer_mux);
                    if (!still_valid) {
                        break;
                    }

                    if (sys_core_is_wifi_connected()) {
                        ai_cloud_prewarm_session();
                    }

                    taskENTER_CRITICAL(&s_infer_mux);
                    still_valid = (s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING && s_edge_turn_id == wake_turn_id);
                    taskEXIT_CRITICAL(&s_infer_mux);
                    if (!still_valid) {
                        break;
                    }
                    audio_hal_play_wake_sound();
                    break;
                }

                // Đọc lát cắt 250ms (4000 mẫu) từ mic DMA
                size_t bytes_to_read = wake_slice_size * sizeof(int16_t);
                size_t bytes_read = audio_hal_record_chunk(wake_slice_buffer, bytes_to_read);
                if (s_manual_wake_requested) break;
                if (!wake_ready) {
                    vTaskDelay(pdMS_TO_TICKS(20));
                    break;
                }
                if (bytes_read == bytes_to_read) {
                    float confidence = 0.0f;
                    const char *label = NULL;

                    // Lọc DC offset và rung chấn cơ học
                    audio_hal_apply_dc_filter(wake_slice_buffer, wake_slice_size);

                    int rms = audio_vad_get_rms(wake_slice_buffer, wake_slice_size);
                    int ambient = audio_dsp_get_ambient_noise();
                    int max_rms_2slices = (rms > prev_wake_rms) ? rms : prev_wake_rms;

                    uint8_t sub_webrtc_mask = 0;
                    for (int sub = 0; sub < 4; sub++) {
                        if (audio_vad_instant_webrtc_chunk(&wake_slice_buffer[sub * EI_WAKEWORD_SUBFRAME_SAMPLES],
                                                           EI_WAKEWORD_SUBFRAME_SAMPLES)) {
                            sub_webrtc_mask |= (uint8_t)(1U << sub);
                        }
                    }

                    bool detected = ei_wakeword_process_slice(wake_slice_buffer, wake_slice_size,
                                                              ambient, sub_webrtc_mask,
                                                              &confidence, &label);
                    if (!detected && confidence < 0.25f) {
                        // Bộ theo dõi sàn ồn trong audio_hal đã tự kháng giọng nói ngắn (< 3.1s),
                        // gọi đều đặn mỗi khung phụ 62.5ms để không bị kẹt sàn ồn thấp khi môi trường có quạt/điều hòa.
                        for (int sub = 0; sub < 4; sub++) {
                            if (sub_webrtc_mask & (1U << sub)) continue;
                            int sub_rms = audio_vad_get_rms(&wake_slice_buffer[sub * EI_WAKEWORD_SUBFRAME_SAMPLES],
                                                            EI_WAKEWORD_SUBFRAME_SAMPLES);
                            audio_dsp_update_ambient_noise(sub_rms);
                        }
                    }

                    if (detected) {
                        ei_wakeword_reset();
                        prev_wake_rms = 0;
                        ESP_LOGI(TAG, "**************************************************");
                        ESP_LOGI(TAG, ">>> PHÁT HIỆN TỪ KHÓA 'HEY CHERRY'! (Score: %.1f%%, RMS: %d, Max2Slices: %d) <<<", confidence * 100.0f, rms, max_rms_2slices);
                        ESP_LOGI(TAG, "**************************************************");

                        uint32_t wake_turn_id = 0;
                        taskENTER_CRITICAL(&s_infer_mux);
                        s_manual_wake_requested = false;
                        s_manual_finish_requested = false;
                        s_cloud_speaking_notified = false;
                        s_turn_cloud_attached = false;
                        s_edge_turn_id++;
                        wake_turn_id = s_edge_turn_id;
                        s_edge_state = AI_EDGE_STATE_COMMAND_LISTENING;
                        taskEXIT_CRITICAL(&s_infer_mux);

                        local_samples = 0;
                        command_speech_started = false;
                        wake_dma_flushed = false;
                        command_total_chunks = 0;
                        cmd_start_voice_streak = 0;
                        cmd_inference_dispatched = false;
                        voice_endpointer_init(&s_endpointer);
                        preroll_count = 0;
                        preroll_idx = 0;
                        if (s_preroll_buffer) {
                            memset(s_preroll_buffer, 0, PREROLL_BUFFER_SIZE);
                        }
                        memset(s_preroll_webrtc, 0, sizeof(s_preroll_webrtc));
                        memset(cmd_webrtc_flags, 0, sizeof(cmd_webrtc_flags));
                        if (cmd_audio_buffer) {
                            memset(cmd_audio_buffer, 0, EI_COMMAND_BUFFER_SAMPLES * sizeof(int16_t));
                        }

                        if (sys_core_is_wifi_connected()) {
                            ai_cloud_prewarm_session();
                        }
                        taskENTER_CRITICAL(&s_infer_mux);
                        bool still_valid = (s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING && s_edge_turn_id == wake_turn_id);
                        taskEXIT_CRITICAL(&s_infer_mux);
                        if (still_valid) {
                            audio_hal_play_wake_sound();
                            ui_display_show_voice_overlay();
                        }
                    } else {
                        prev_wake_rms = rms;
                    }
                } else {
                    prev_wake_rms = 0;
                    ei_wakeword_reset();
                    ESP_LOGW(TAG, "Mic read mismatch: %u != %u", (unsigned int)bytes_read, (unsigned int)bytes_to_read);
                    vTaskDelay(pdMS_TO_TICKS(10));
                }
                vTaskDelay(pdMS_TO_TICKS(2));
                break;
            }

            case AI_EDGE_STATE_COMMAND_LISTENING: {
                if (s_manual_finish_requested) {
                    s_manual_finish_requested = false;
                    if (!command_speech_started) {
                        ESP_LOGI(TAG, ">>> MANUAL FINISH REQUESTED (Touch Button) khi chưa nói -> Hủy lượt gọn gàng! <<<");
                        taskENTER_CRITICAL(&s_infer_mux);
                        s_edge_turn_id++;
                        s_turn_cloud_attached = false;
                        s_manual_finish_requested = false;
                        s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
                        taskEXIT_CRITICAL(&s_infer_mux);
                        ui_display_hide_voice_overlay();
                        s_cloud_speaking_notified = false;
                        ai_cloud_stop_session();
                        ei_wakeword_reset();
                    } else {
                        if (sys_core_is_wifi_connected() && s_turn_cloud_attached) {
                            ESP_LOGI(TAG, ">>> MANUAL FINISH REQUESTED (Touch Button): CHỐT CÂU LỆNH NGAY LẬP TỨC <<<");
                            taskENTER_CRITICAL(&s_infer_mux);
                            s_edge_turn_id++;
                            s_edge_state = AI_EDGE_STATE_AI_RESPONDING;
                            taskEXIT_CRITICAL(&s_infer_mux);
                            ei_wakeword_reset();
                            ai_cloud_end_turn_manual();
                            s_responding_silent_cycles = 0;
                            responding_log_counter = 0;
                        } else {
                            ESP_LOGW(TAG, ">>> MANUAL FINISH REQUESTED nhưng đang mất Wi-Fi -> Phát âm lỗi & về IDLE! <<<");
                            taskENTER_CRITICAL(&s_infer_mux);
                            s_edge_turn_id++;
                            s_turn_cloud_attached = false;
                            s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
                            taskEXIT_CRITICAL(&s_infer_mux);
                            audio_hal_play_error_sound();
                            ui_display_hide_voice_overlay();
                            s_cloud_speaking_notified = false;
                            ai_cloud_stop_session();
                            ei_wakeword_reset();
                        }
                    }
                    break;
                }
                prev_wake_rms = 0;

                // 1. Trong lúc chờ chuông Ding dứt: kiểm tra theo bước 10ms và mở cổng thu NGAY LẬP TỨC (0ms trễ),
                // tuyệt đối không block đọc chunk 60ms rồi vứt bỏ làm mất âm tiết đầu ngay sau tiếng Ding.
                if (!wake_dma_flushed) {
                    if (!audio_hal_is_wake_recording_ready()) {
                        audio_hal_flush_rx();
                        vTaskDelay(pdMS_TO_TICKS(10));
                        break;
                    }
                    wake_dma_flushed = true;
                    audio_hal_flush_rx();
                    audio_hal_reset_dc_filter();
                    audio_vad_reset_trigger();
                    voice_endpointer_init(&s_endpointer);
                    preroll_count = 0;
                    preroll_idx = 0;
                    if (s_preroll_buffer) {
                        memset(s_preroll_buffer, 0, PREROLL_BUFFER_SIZE);
                    }
                    memset(s_preroll_webrtc, 0, sizeof(s_preroll_webrtc));
                    memset(cmd_webrtc_flags, 0, sizeof(cmd_webrtc_flags));
                    ESP_LOGI(TAG, ">>> [RECORDING OPEN] Chuông Ding đã dứt -> Bắt đầu thu âm câu lệnh! <<<");
                }

                size_t bytes_to_read = STREAM_CHUNK_SAMPLES * sizeof(int16_t);
                size_t bytes_read = audio_hal_record_chunk(stream_chunk_buffer, bytes_to_read);

                // Race guard: thoát ngay nếu trạng thái không còn ở COMMAND_LISTENING
                taskENTER_CRITICAL(&s_infer_mux);
                const uint32_t listening_turn = s_edge_turn_id;
                bool still_listening = (s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING);
                taskEXIT_CRITICAL(&s_infer_mux);
                if (!still_listening) {
                    break;
                }

                if (bytes_read == bytes_to_read) {
                    audio_hal_apply_dc_filter(stream_chunk_buffer, STREAM_CHUNK_SAMPLES);

                    int rms = 0;
                    float voice_thresh = 0.0f;
                    bool chunk_webrtc = false;
                    bool has_voice = voice_endpointer_feed(&s_endpointer, stream_chunk_buffer, STREAM_CHUNK_SAMPLES,
                                                           command_speech_started, &rms, &voice_thresh, &chunk_webrtc);

                    command_total_chunks++;

                    // 2. Quản lý Pre-roll và Kích hoạt Speech Start:
                    if (!command_speech_started) {
                        // Tuyệt đối không đếm im lặng trước khi người dùng mở miệng nói!
                        s_endpointer.silence_counter = 0;

                        if (s_preroll_buffer) {
                            memcpy(s_preroll_buffer[preroll_idx], stream_chunk_buffer, sizeof(int16_t) * STREAM_CHUNK_SAMPLES);
                            s_preroll_webrtc[preroll_idx] = chunk_webrtc ? 1 : 0;
                            preroll_idx = (preroll_idx + 1) % PREROLL_CHUNKS;
                            if (preroll_count < PREROLL_CHUNKS) preroll_count++;
                        }

                        if (has_voice) {
                            cmd_start_voice_streak++;
                        } else {
                            cmd_start_voice_streak = 0;
                        }

                        // Hết thời gian tính từ lúc mở mic, kể cả khi nhiễu tạo vài chunk có tiếng rời rạc.
                        if (command_total_chunks >= 67 && cmd_start_voice_streak < VOICE_START_MIN_CHUNKS) {
                            ESP_LOGI(TAG, ">>> [NO-SPEECH GUARD] Không xác nhận tiếng nói sau 4.0s -> Hủy lượt & tiếp tục lắng nghe. <<<");
                            taskENTER_CRITICAL(&s_infer_mux);
                            s_edge_turn_id++;
                            s_turn_cloud_attached = false;
                            s_manual_finish_requested = false;
                            s_wakeword_reset_needed = true;
                            s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
                            taskEXIT_CRITICAL(&s_infer_mux);
                            ui_display_hide_voice_overlay();
                            ai_cloud_stop_session();
                            break;
                        }

                        // Confirm three consecutive 60 ms chunks, even for a loud onset.
                        // The 480 ms pre-roll already retains all three chunks.
                        if (cmd_start_voice_streak >= VOICE_START_MIN_CHUNKS) {
                            command_speech_started = true;
                            voice_start_us = esp_timer_get_time() - cmd_start_voice_streak * 60000LL;
                            cmd_elapsed_from_onset = cmd_start_voice_streak * STREAM_CHUNK_SAMPLES;
                            s_endpointer.silence_counter = 0;
                            s_endpointer.speech_streak = cmd_start_voice_streak;
                            s_endpointer.speech_rms_ema = fmaxf((float)rms, 80.0f);
                            ESP_LOGI(TAG, ">>> [VOICE START] Bắt đầu nói (RMS: %d, Thresh: %d, Sàn ồn: %d) -> Lùi %dms giữ trọn phụ âm đầu! <<<",
                                     rms, (int)voice_thresh, (int)s_endpointer.noise_floor_ema, preroll_count * 60);

                            // Kích hoạt Stream song song lên Cloud (Buffered mode)
                            if (sys_core_is_wifi_connected()) {
                                taskENTER_CRITICAL(&s_infer_mux);
                                const uint32_t turn = s_edge_turn_id;
                                bool listening = s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING;
                                taskEXIT_CRITICAL(&s_infer_mux);
                                if (listening && ai_cloud_start_turn()) {
                                    taskENTER_CRITICAL(&s_infer_mux);
                                    listening = turn == s_edge_turn_id &&
                                                s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING;
                                    if (listening) s_turn_cloud_attached = true;
                                    taskEXIT_CRITICAL(&s_infer_mux);
                                    if (!listening) ai_cloud_cancel_turn();
                                }
                            }

                            // Nạp các chunk Pre-roll vào đầu cmd_audio_buffer VÀ stream ngay lên Cloud
                            local_samples = 0;
                            if (s_preroll_buffer) {
                                int start_idx = (preroll_idx - preroll_count + PREROLL_CHUNKS) % PREROLL_CHUNKS;
                                for (int p = 0; p < preroll_count; p++) {
                                    int cur_p = (start_idx + p) % PREROLL_CHUNKS;
                                    if (cmd_audio_buffer && (local_samples + STREAM_CHUNK_SAMPLES <= EI_COMMAND_BUFFER_SAMPLES)) {
                                        size_t chunk_slot = local_samples / STREAM_CHUNK_SAMPLES;
                                        if (chunk_slot < CMD_CAPTURE_CHUNKS) {
                                            cmd_webrtc_flags[chunk_slot] = s_preroll_webrtc[cur_p];
                                        }
                                        memcpy(&cmd_audio_buffer[local_samples], s_preroll_buffer[cur_p], STREAM_CHUNK_SAMPLES * sizeof(int16_t));
                                        local_samples += STREAM_CHUNK_SAMPLES;
                                    }
                                    if (s_turn_cloud_attached) {
                                        ai_cloud_send_audio_chunk((const uint8_t *)s_preroll_buffer[cur_p], STREAM_CHUNK_SAMPLES * sizeof(int16_t));
                                    }
                                }
                            } else if (s_turn_cloud_attached) {
                                // No pre-roll allocation: retain at least the current onset chunk.
                                ai_cloud_send_audio_chunk((const uint8_t *)stream_chunk_buffer, bytes_read);
                            }
                        } else if (!has_voice) {
                            audio_dsp_update_ambient_noise(rms);
                            break;
                        } else {
                            break;
                        }
                    } else {
                        // Đã bắt đầu nói: Stream song song từng chunk 60ms lên Cloud theo thời gian thực (Zero Lag)
                        if (s_turn_cloud_attached) {
                            ai_cloud_send_audio_chunk((const uint8_t *)stream_chunk_buffer, bytes_read);
                        }

                        // Keep the bounded local capture; cloud continues receiving all audio.
                        if (cmd_audio_buffer && (local_samples + STREAM_CHUNK_SAMPLES <= EI_COMMAND_BUFFER_SAMPLES)) {
                            size_t chunk_slot = local_samples / STREAM_CHUNK_SAMPLES;
                            if (chunk_slot < CMD_CAPTURE_CHUNKS) {
                                cmd_webrtc_flags[chunk_slot] = chunk_webrtc ? 1 : 0;
                            }
                            memcpy(&cmd_audio_buffer[local_samples], stream_chunk_buffer, STREAM_CHUNK_SAMPLES * sizeof(int16_t));
                            local_samples += STREAM_CHUNK_SAMPLES;
                        }
                        cmd_elapsed_from_onset += bytes_read / sizeof(int16_t);
                    }

                    // Never make endpoint detection depend on a local PCM allocation.
                    // A missing pre-roll also means the local command would lack its onset.
                    const bool local_ready = cmd_audio_buffer && s_preroll_buffer;
                    const bool too_long = has_voice &&
                        (cmd_elapsed_from_onset > CMD_LOCAL_SPEECH_SAMPLES ||
                         local_samples >= EI_COMMAND_BUFFER_SAMPLES);
                    if (!cmd_inference_dispatched && command_speech_started && (!local_ready || too_long)) {
                        cmd_inference_dispatched = true;
                        taskENTER_CRITICAL(&s_infer_mux);
                        if (s_edge_state != AI_EDGE_STATE_COMMAND_LISTENING || s_edge_turn_id != listening_turn) {
                            taskEXIT_CRITICAL(&s_infer_mux);
                            break;
                        }
                        s_edge_state = AI_EDGE_STATE_STREAMING_SPEECH;
                        uint32_t cloud_turn = s_edge_turn_id;
                        bool worker_busy = s_cmd_infer_busy;
                        streaming_counter = 0;
                        taskEXIT_CRITICAL(&s_infer_mux);
                        ESP_LOGI(TAG, "[LOCAL_BYPASS] %s", local_ready ? "capture limit" : "local capture unavailable");
                        if (!worker_busy) cmd_infer_finalize_cloud_turn(cloud_turn, false, NULL, 0.0f);
                        break;
                    }
                    const bool command_complete =
                        s_endpointer.silence_counter >= s_endpointer.silence_target;
                    if (!cmd_inference_dispatched && command_speech_started &&
                        command_complete) {
                        cmd_inference_dispatched = true;
                        ESP_LOGI(TAG, "[CMD_ENDPOINT] captured_ms=%u onset_ms=%u silence_ms=%d",
                                 (unsigned)(local_samples / 16), (unsigned)(cmd_elapsed_from_onset / 16),
                                 s_endpointer.silence_counter * 60);

                        const bool can_classify = local_ready && local_samples >= STREAM_CHUNK_SAMPLES;
                        bool infer_currently_busy = false;
                        taskENTER_CRITICAL(&s_infer_mux);
                        if (s_edge_state != AI_EDGE_STATE_COMMAND_LISTENING || s_edge_turn_id != listening_turn) {
                            taskEXIT_CRITICAL(&s_infer_mux);
                            break;
                        }
                        infer_currently_busy = s_cmd_infer_busy;
                        if (infer_currently_busy || !can_classify) {
                            s_edge_state = AI_EDGE_STATE_AI_RESPONDING;
                            streaming_counter = 0;
                        }
                        taskEXIT_CRITICAL(&s_infer_mux);

                        if (!infer_currently_busy && can_classify) {
                            memset(s_cmd_infer_snapshot, 0, EI_COMMAND_BUFFER_SAMPLES * sizeof(int16_t));
                            memcpy(s_cmd_infer_snapshot, cmd_audio_buffer, local_samples * sizeof(int16_t));
                            taskENTER_CRITICAL(&s_infer_mux);
                            if (s_edge_state != AI_EDGE_STATE_COMMAND_LISTENING || s_edge_turn_id != listening_turn) {
                                taskEXIT_CRITICAL(&s_infer_mux);
                                break;
                            }
                            memcpy(s_cmd_infer_webrtc_flags, cmd_webrtc_flags, sizeof(s_cmd_infer_webrtc_flags));
                            s_cmd_infer_sample_count = local_samples;
                            s_cmd_infer_turn_id = s_edge_turn_id;
                            s_cmd_infer_noise_floor = (int)s_endpointer.noise_floor_ema;
                            s_cmd_infer_busy = true;
                            s_edge_state = AI_EDGE_STATE_AI_RESPONDING;
                            streaming_counter = 0;
                            taskEXIT_CRITICAL(&s_infer_mux);
                            xTaskNotify(s_cmd_infer_task_handle, CMD_INFER_EVT_START, eSetBits);
                        } else if (!infer_currently_busy) {
                            cmd_infer_finalize_cloud_turn(listening_turn, false, NULL, 0.0f);
                        }
                        break;
                    }
                }
                break;
            }

            case AI_EDGE_STATE_STREAMING_SPEECH: {
                if (s_manual_finish_requested) {
                    s_manual_finish_requested = false;
                    if (sys_core_is_wifi_connected() && s_turn_cloud_attached) {
                        ESP_LOGI(TAG, ">>> MANUAL FINISH REQUESTED (Touch Button): CHỐT CÂU LỆNH NGAY LẬP TỨC <<<");
                        taskENTER_CRITICAL(&s_infer_mux);
                        s_edge_turn_id++;
                        s_edge_state = AI_EDGE_STATE_AI_RESPONDING;
                        taskEXIT_CRITICAL(&s_infer_mux);
                        ei_wakeword_reset();
                        ai_cloud_end_turn_manual();
                        s_responding_silent_cycles = 0;
                        responding_log_counter = 0;
                    } else {
                        ESP_LOGW(TAG, ">>> MANUAL FINISH REQUESTED nhưng đang mất Wi-Fi -> Phát âm lỗi & về IDLE! <<<");
                        taskENTER_CRITICAL(&s_infer_mux);
                        s_edge_turn_id++;
                        s_turn_cloud_attached = false;
                        s_manual_finish_requested = false;
                        s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
                        taskEXIT_CRITICAL(&s_infer_mux);
                        audio_hal_play_error_sound();
                        ui_display_hide_voice_overlay();
                        s_cloud_speaking_notified = false;
                        ai_cloud_stop_session();
                        ei_wakeword_reset();
                    }
                    break;
                }
                prev_wake_rms = 0;
                size_t bytes_to_read = STREAM_CHUNK_SAMPLES * sizeof(int16_t);
                size_t bytes_read = audio_hal_record_chunk(stream_chunk_buffer, bytes_to_read);

                // Race guard: nếu cmd_infer_task vừa khớp lệnh cục bộ & chuyển sang IDLE_WAKEWORD trong lúc đọc mic -> thoát ngay
                taskENTER_CRITICAL(&s_infer_mux);
                bool still_streaming = (s_edge_state == AI_EDGE_STATE_STREAMING_SPEECH);
                taskEXIT_CRITICAL(&s_infer_mux);
                if (!still_streaming) {
                    break;
                }

                if (s_turn_cloud_attached && !s_cmd_infer_busy && !ai_cloud_is_accepting_audio()) {
                    ESP_LOGI(TAG, ">>> [CLOUD SYNC] Cloud da ngung nhan mic (Server VAD/Speaking) -> Dung thu am & chuyen sang AI_RESPONDING! <<<");
                    taskENTER_CRITICAL(&s_infer_mux);
                    s_manual_finish_requested = false;
                    s_edge_state = AI_EDGE_STATE_AI_RESPONDING;
                    taskEXIT_CRITICAL(&s_infer_mux);
                    ei_wakeword_reset();
                    s_responding_silent_cycles = 0;
                    responding_log_counter = 0;
                    break;
                }

                if (bytes_read > 0) {
                    audio_hal_apply_dc_filter(stream_chunk_buffer, bytes_read / sizeof(int16_t));

                    int rms = 0;
                    float voice_thresh = 0.0f;
                    bool raw_webrtc = false;
                    bool has_voice = voice_endpointer_feed(&s_endpointer, stream_chunk_buffer, bytes_read / sizeof(int16_t),
                                                           true, &rms, &voice_thresh, &raw_webrtc);

                    ai_cloud_send_audio_chunk((uint8_t *)stream_chunk_buffer, bytes_read);

                    streaming_counter++;
                    if (streaming_counter % 8 == 0) {
                        ESP_LOGI(TAG, "[STREAM VAD] RMS: %4d (Thresh: %3d, Floor: %2d, EMA: %3d, VAD:%d) | %s | Silence: %2d/%d",
                                 rms, (int)voice_thresh, (int)s_endpointer.noise_floor_ema,
                                 (int)s_endpointer.speech_rms_ema, raw_webrtc ? 1 : 0,
                                 has_voice ? "CÓ TIẾNG" : "Im lặng  ",
                                 s_endpointer.silence_counter, s_endpointer.silence_target);
                    }

                    // Một mốc chốt câu tại Gateway; kết quả Model 2 không đóng mic.
                    if (s_endpointer.silence_counter >= s_endpointer.silence_target) {
                        ESP_LOGI(TAG, ">>> [CLIENT VAD] Dứt câu nói (%dms im lặng) -> Chuyển sang chờ Model 2 / Gemini Live <<<", s_endpointer.silence_counter * 60);
                        taskENTER_CRITICAL(&s_infer_mux);
                        bool infer_still_busy = s_cmd_infer_busy;
                        s_manual_finish_requested = false;
                        s_edge_state = AI_EDGE_STATE_AI_RESPONDING;
                        taskEXIT_CRITICAL(&s_infer_mux);
                        ei_wakeword_reset();
                        if (!infer_still_busy) {
                            ai_cloud_end_turn();
                        }
                        s_responding_silent_cycles = 0;
                        responding_log_counter = 0;
                        break;
                    }

                    // Giới hạn an toàn: Nói tối đa 15 giây thì tự ngắt câu
                    if (esp_timer_get_time() - voice_start_us >= 15000000LL) {
                        ESP_LOGW(TAG, "Đã đạt giới hạn tối đa 15 giây -> Tự động kết thúc câu hỏi!");
                        taskENTER_CRITICAL(&s_infer_mux);
                        s_edge_turn_id++;
                        s_manual_finish_requested = false;
                        s_edge_state = AI_EDGE_STATE_AI_RESPONDING;
                        taskEXIT_CRITICAL(&s_infer_mux);
                        ei_wakeword_reset();
                        ai_cloud_end_turn();
                        s_responding_silent_cycles = 0;
                        responding_log_counter = 0;
                        break;
                    }
                }
                break;
            }

            case AI_EDGE_STATE_AI_RESPONDING: {
                prev_wake_rms = 0;
                // Xả sạch DMA mic bằng các chunk nhỏ 60ms để âm thanh dội từ loa không bị tồn đọng
                size_t bytes_to_read = STREAM_CHUNK_SAMPLES * sizeof(int16_t);
                size_t bytes_read = audio_hal_record_chunk(stream_chunk_buffer, bytes_to_read);
                (void)bytes_read;

                taskENTER_CRITICAL(&s_infer_mux);
                bool still_responding = (s_edge_state == AI_EDGE_STATE_AI_RESPONDING);
                taskEXIT_CRITICAL(&s_infer_mux);
                if (!still_responding) {
                    break;
                }

                bool cloud_busy = ai_cloud_is_busy();
                bool speaker_playing = audio_hal_is_playing();

                if (!s_cmd_infer_busy && (cloud_busy || speaker_playing) && !s_cloud_speaking_notified) {
                    s_cloud_speaking_notified = true;
                    ui_display_notify_cloud_speaking();
                }

                responding_log_counter++;
                if (responding_log_counter % 25 == 0) {
                    ESP_LOGD(TAG, "[AI_RESPONDING] Đang chờ phản hồi & phát âm thanh... (Cloud bận: %d, Loa phát: %d, SilentCycles: %d)",
                             cloud_busy, speaker_playing, s_responding_silent_cycles);
                }

                // Cầu chì an toàn lớp cuối: Nếu loa im lặng liên tục > 15.0 giây (250 chu kỳ * 60ms,
                // lớn hơn thời gian xả TX + RESPONSE_TIMEOUT_MS 8s của ai_cloud) mà Cloud vẫn bận -> Giải phóng về IDLE!
                if (speaker_playing) {
                    s_responding_silent_cycles = 0;
                } else if (cloud_busy) {
                    s_responding_silent_cycles++;
                    if (s_responding_silent_cycles >= 250) {
                        ESP_LOGW(TAG, ">>> [AI_RESPONDING WATCHDOG] Loa im lặng liên tục > 15.0s nhưng Cloud vẫn bận -> Cưỡng bức đóng phiên về IDLE! <<<");
                        s_responding_silent_cycles = 0;
                        ui_display_hide_voice_overlay();
                        s_cloud_speaking_notified = false;
                        ai_cloud_stop_session();
                        ei_wakeword_reset();
                        wake_dma_flushed = false;
                        taskENTER_CRITICAL(&s_infer_mux);
                        s_turn_cloud_attached = false;
                        s_manual_finish_requested = false;
                        s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
                        taskEXIT_CRITICAL(&s_infer_mux);
                        break;
                    }
                }

                // Kiểm tra khi Model 2 đã xong, Cloud đã trả lời xong VÀ loa đã xả hết âm thanh
                // Chế độ 1 Hỏi - 1 Đáp (Single-Turn): Đóng phiên sạch sẽ & trở về chờ 'Hey Cherry'
                if (!s_cmd_infer_busy && !cloud_busy && !speaker_playing) {
                    if (ai_cloud_take_interruption()) {
                        ESP_LOGW(TAG, "[TURN INTERRUPTED] Phản hồi bị ngắt, loa đã phát hết phần nhận được");
                        ui_display_notify_cloud_interrupted();
                    } else {
                        ESP_LOGI(TAG, "[TURN COMPLETE] Lượt trả lời kết thúc, loa đã nghỉ");
                        ui_display_hide_voice_overlay();
                    }
                    s_cloud_speaking_notified = false;
                    s_responding_silent_cycles = 0;
                    ai_cloud_stop_session();
                    ei_wakeword_reset();
                    wake_dma_flushed = false;
                    taskENTER_CRITICAL(&s_infer_mux);
                    s_turn_cloud_attached = false;
                    s_manual_finish_requested = false;
                    s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
                    taskEXIT_CRITICAL(&s_infer_mux);
                }
                break;
            }
        }
    }

    if (wake_slice_buffer) free(wake_slice_buffer);
    if (stream_chunk_buffer) free(stream_chunk_buffer);
    if (cmd_audio_buffer) free(cmd_audio_buffer);
    if (s_preroll_buffer) free(s_preroll_buffer);
    vTaskDeleteWithCaps(NULL);
}

static void button_trigger_task(void *arg) {
    ESP_LOGI(TAG, "Button Trigger Ready. (Nhấn nhả để kích hoạt/ngắt lời, giữ 5s để reset Wi-Fi)");

    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << BOOT_BUTTON_GPIO),
        .pull_down_en = 0,
        .pull_up_en = 1,
    };
    gpio_config(&io_conf);

    int press_ticks = 0;
    bool button_was_pressed = false;

    while (1) {
        bool is_pressed = (gpio_get_level(BOOT_BUTTON_GPIO) == 0);

        if (is_pressed) {
            press_ticks++;
            button_was_pressed = true;
            if (press_ticks == 100) { // 100 * 50ms = 5 giây
                ESP_LOGW(TAG, "BOOT button held for 5s. Resetting Wi-Fi credentials...");
                sys_core_reset_wifi();
            }
        } else {
            if (button_was_pressed) {
                // Nhấn nhả (Short press < 1.5s = 30 ticks của 50ms)
                if (press_ticks > 0 && press_ticks < 30) {
                    switch (s_edge_state) {
                        case AI_EDGE_STATE_IDLE_WAKEWORD: {
                            ESP_LOGI(TAG, ">>> BOOT BUTTON CLICK: KÍCH HOẠT THỦ CÔNG <<<");
                            ai_edge_trigger_wake();
                            break;
                        }

                        case AI_EDGE_STATE_COMMAND_LISTENING:
                        case AI_EDGE_STATE_STREAMING_SPEECH: {
                            ESP_LOGI(TAG, ">>> BOOT BUTTON CLICK: CHỐT CÂU LỆNH NGAY LẬP TỨC <<<");
                            ai_edge_finish_speaking();
                            break;
                        }

                        case AI_EDGE_STATE_AI_RESPONDING: {
                            ESP_LOGI(TAG, ">>> BOOT BUTTON CLICK: BARGE-IN NGẮT LỜI AI <<<");
                            ai_edge_abort();
                            s_cloud_speaking_notified = false;
                            s_responding_silent_cycles = 0;
                            ai_edge_trigger_wake();
                            break;
                        }
                    }
                }
                press_ticks = 0;
                button_was_pressed = false;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void ai_edge_init(void) {
    ESP_LOGI(TAG, "Initializing Edge AI (Dual-Model Edge Impulse + Hybrid Cloud Routing)");
    
    // Đăng ký kiểm tra trạng thái bận với sys_core để hoãn quét Wi-Fi khi đang tương tác giọng nói
    sys_core_set_voice_busy_check(ai_edge_is_busy);
    ui_display_set_wake_callback(ai_edge_trigger_wake);

    // Cấp phát snapshot & centered left-pad buffer trong PSRAM cho Model 2 async inference
    s_cmd_infer_snapshot = (int16_t *)heap_caps_malloc(EI_COMMAND_BUFFER_SAMPLES * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    if (!s_cmd_infer_snapshot) {
        ESP_LOGE(TAG, "Failed to allocate s_cmd_infer_snapshot in PSRAM!");
    }
    s_cmd_infer_centered_buf = (int16_t *)heap_caps_malloc(EI_COMMAND_WINDOW_SAMPLES * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    if (!s_cmd_infer_centered_buf) {
        ESP_LOGE(TAG, "Failed to allocate s_cmd_infer_centered_buf in PSRAM!");
    }

    // Khởi tạo luồng suy luận Model 2 bất đồng bộ (Core 1, Priority 3, Stack 24KB PSRAM)
    // Hạ xuống Priority 3 (< ot_br_main 5, cloud_tx 5, button 5, ui_display 4) để hệ thống phản hồi mượt khi Model 2 chạy
    BaseType_t infer_ret = xTaskCreatePinnedToCoreWithCaps(cmd_infer_task, "cmd_infer_task", 24576, NULL, 3, &s_cmd_infer_task_handle, 1, MALLOC_CAP_SPIRAM);
    if (infer_ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create cmd_infer_task in PSRAM (ret=%d), trying DRAM...", (int)infer_ret);
        infer_ret = xTaskCreatePinnedToCore(cmd_infer_task, "cmd_infer_task", 16384, NULL, 3, &s_cmd_infer_task_handle, 1);
    }
    if (infer_ret != pdPASS) {
        ESP_LOGE(TAG, "Command task unavailable, using cloud routing");
        s_cmd_infer_task_handle = NULL;
        heap_caps_free(s_cmd_infer_snapshot);
        heap_caps_free(s_cmd_infer_centered_buf);
        s_cmd_infer_snapshot = s_cmd_infer_centered_buf = NULL;
    }

    // Cấp phát button_task trong PSRAM (sys_core_reset_wifi đã tự kiểm tra esp_ptr_external_ram & đẩy qua xTimerPendFunctionCall)
    xTaskCreatePinnedToCoreWithCaps(button_trigger_task, "button_task", 4096, NULL, 5, &button_task_handle, 1, MALLOC_CAP_SPIRAM);

    // Cấp phát Stack 32KB trong PSRAM (SPIRAM) để giải phóng hoàn toàn DRAM nội cho DMA và đảm bảo đủ bộ nhớ cho TFLite Micro inference
    BaseType_t task_ret = xTaskCreatePinnedToCoreWithCaps(audio_recording_task, "audio_task", 32768, NULL, 6, &audio_task_handle, 1, MALLOC_CAP_SPIRAM);
    if (task_ret != pdPASS) {
        ESP_LOGE(TAG, "FAILED to create audio_task in PSRAM (ret=%d)! Thử fallback về Internal DRAM...", (int)task_ret);
        task_ret = xTaskCreatePinnedToCoreWithCaps(audio_recording_task, "audio_task", 16384, NULL, 6, &audio_task_handle, 1, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (task_ret != pdPASS) {
            ESP_LOGE(TAG, "CRITICAL: audio_task creation failed completely in DRAM as well! (ret=%d)", (int)task_ret);
        }
    } else {
        ESP_LOGI(TAG, ">>> SUCCESS: audio_task created with 32KB stack in Octal PSRAM (SPIRAM)! <<<");
    }
}

void ai_edge_stop_recording(void) {
    taskENTER_CRITICAL(&s_infer_mux);
    // Chỉ hủy khi đang thực sự gắn với Cloud (tránh tín hiệu dọn dẹp trễ từ lượt cũ tắt nhầm lượt Wakeword mới)
    bool was_active = (s_edge_state == AI_EDGE_STATE_STREAMING_SPEECH ||
                       s_edge_state == AI_EDGE_STATE_AI_RESPONDING ||
                       (s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING && s_turn_cloud_attached));
    if (was_active) {
        s_edge_turn_id++;
        s_turn_cloud_attached = false;
        s_manual_finish_requested = false;
        s_wakeword_reset_needed = true;
        s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
    }
    taskEXIT_CRITICAL(&s_infer_mux);

    if (was_active) {
        ESP_LOGI(TAG, "Dừng ghi âm khẩn cấp (Hủy bởi Cloud/Socket Error).");
        s_cloud_speaking_notified = false;
        s_responding_silent_cycles = 0;
        ui_display_hide_voice_overlay();
    }
}

void ai_edge_abort(void) {
    taskENTER_CRITICAL(&s_infer_mux);
    bool was_active = (s_edge_state != AI_EDGE_STATE_IDLE_WAKEWORD) || s_manual_wake_requested;
    if (was_active) {
        s_manual_wake_requested = false;
        s_edge_turn_id++;
        s_turn_cloud_attached = false;
        s_manual_finish_requested = false;
        s_wakeword_reset_needed = true;
        s_edge_state = AI_EDGE_STATE_IDLE_WAKEWORD;
    }
    taskEXIT_CRITICAL(&s_infer_mux);

    if (was_active) {
        ESP_LOGI(TAG, "Huỷ phiên tương tác giọng nói (Abort requested by Touch/Button)");
        s_cloud_speaking_notified = false;
        s_responding_silent_cycles = 0;
        ai_cloud_stop_session();
        audio_hal_stop_playback();
        ui_display_hide_voice_overlay();
    }
}

bool ai_edge_is_recording(void) {
    return (s_edge_state == AI_EDGE_STATE_COMMAND_LISTENING || 
            s_edge_state == AI_EDGE_STATE_STREAMING_SPEECH);
}

bool ai_edge_is_busy(void) {
    return (s_edge_state != AI_EDGE_STATE_IDLE_WAKEWORD ||
            s_manual_wake_requested ||
            s_cmd_infer_busy);
}

ai_edge_state_t ai_edge_get_state(void) {
    return s_edge_state;
}
