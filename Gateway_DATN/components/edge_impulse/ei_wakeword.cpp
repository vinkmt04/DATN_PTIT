#include "include/ei_wrapper.h"
#include "model_wakeword/model-parameters/model_metadata.h"
#include "edge-impulse-sdk/classifier/ei_run_dsp.h"
#include "model_wakeword/model-parameters/model_variables.h"

using namespace ModelWakeWord;

#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>

static_assert(EI_CLASSIFIER_PROJECT_ID == 1142431, "Unexpected wake word project");
static_assert(EI_CLASSIFIER_FREQUENCY == 16000, "Wake word input must be 16 kHz");
static_assert(EI_CLASSIFIER_RAW_SAMPLE_COUNT == 16000, "Wake word window must be 1 second");
static_assert(EI_CLASSIFIER_SLICE_SIZE == EI_WAKEWORD_SLICE_SAMPLES, "Wake word slice size mismatch");
static_assert(EI_CLASSIFIER_LABEL_COUNT == 4, "Wake word label count mismatch");

static const char *TAG = "ei_wakeword";

// Cấp phát trong PSRAM để tiết kiệm ~8KB DRAM
static int16_t *s_boosted_slice_buffer = nullptr;
static float s_prev_hey_cherry_score = 0.0f;
static float s_prev_similar_score = 0.0f;
static int64_t s_veto_until_ms = 0;
static bool s_last_match_was_dual = false;

// Bộ đệm lưu đỉnh âm thanh của 4 lát cắt gần nhất (4 * 250ms = 1000ms) để tính Window-Peak chuẩn hóa
static int16_t s_slice_peaks[4] = {0, 0, 0, 0};
static int s_peak_idx = 0;
static float s_smooth_gain = 4.0f;

// Lịch sử đỉnh âm thanh sau khuếch đại của 4 lát cắt gần nhất (4 * 250ms = 1000ms khớp cửa sổ model)
static int16_t s_recent_boosted_peaks[4] = {0, 0, 0, 0};
static int s_boosted_peak_idx = 0;

static int get_wakeword_audio_signal_data(size_t offset, size_t length, float *out_ptr) {
    if (!s_boosted_slice_buffer) return -1;
    for (size_t i = 0; i < length; i++) {
        out_ptr[i] = (float)s_boosted_slice_buffer[offset + i];
    }
    return 0;
}

bool ei_wakeword_init(void) {
    ESP_LOGI(TAG, "Initializing Model 1: 'Hey Cherry' Wake Word Engine (Continuous 250ms)...");
    run_classifier_init(&ModelWakeWord::ei_default_impulse);
    s_prev_hey_cherry_score = 0.0f;
    s_prev_similar_score = 0.0f;
    s_veto_until_ms = 0;
    s_last_match_was_dual = false;
    memset(s_slice_peaks, 0, sizeof(s_slice_peaks));
    s_peak_idx = 0;
    s_smooth_gain = 4.0f;
    memset(s_recent_boosted_peaks, 0, sizeof(s_recent_boosted_peaks));
    s_boosted_peak_idx = 0;

    if (!s_boosted_slice_buffer) {
        s_boosted_slice_buffer = (int16_t *)heap_caps_malloc(EI_WAKEWORD_SLICE_SAMPLES * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_boosted_slice_buffer) {
            s_boosted_slice_buffer = (int16_t *)malloc(EI_WAKEWORD_SLICE_SAMPLES * sizeof(int16_t));
        }
        if (!s_boosted_slice_buffer) {
            ESP_LOGE(TAG, "Failed to allocate s_boosted_slice_buffer in PSRAM!");
            return false;
        }
    }
    memset(s_boosted_slice_buffer, 0, EI_WAKEWORD_SLICE_SAMPLES * sizeof(int16_t));

    ESP_LOGI(TAG, "Wake Word Engine Ready -> Project ID: %lu | Deploy: %lu | Window: %lu samples (%lums) | Slice: %lu samples (%lums)",
             (unsigned long)ModelWakeWord::ei_default_impulse.impulse->project_id,
             (unsigned long)ModelWakeWord::ei_default_impulse.impulse->deploy_version,
             (unsigned long)ModelWakeWord::ei_default_impulse.impulse->raw_sample_count,
             (unsigned long)((ModelWakeWord::ei_default_impulse.impulse->raw_sample_count * 1000.0f) / ModelWakeWord::ei_default_impulse.impulse->frequency),
             (unsigned long)ModelWakeWord::ei_default_impulse.impulse->slice_size,
             (unsigned long)((ModelWakeWord::ei_default_impulse.impulse->slice_size * 1000.0f) / ModelWakeWord::ei_default_impulse.impulse->frequency));
    return true;
}

size_t ei_wakeword_get_slice_size(void) {
    return EI_WAKEWORD_SLICE_SAMPLES;
}

void ei_wakeword_reset(void) {
    run_classifier_init(&ModelWakeWord::ei_default_impulse);
    s_prev_hey_cherry_score = 0.0f;
    s_prev_similar_score = 0.0f;
    s_veto_until_ms = 0;
    s_last_match_was_dual = false;
    memset(s_slice_peaks, 0, sizeof(s_slice_peaks));
    s_peak_idx = 0;
    s_smooth_gain = 4.0f;
    memset(s_recent_boosted_peaks, 0, sizeof(s_recent_boosted_peaks));
    s_boosted_peak_idx = 0;
    ESP_LOGD(TAG, "Wake Word rolling buffer & state reset.");
}

bool ei_wakeword_last_match_was_dual(void) {
    return s_last_match_was_dual;
}

bool ei_wakeword_process_slice(const int16_t *audio_chunk, size_t chunk_samples, 
                               float *out_confidence, const char **out_label) {
    s_last_match_was_dual = false;
    if (audio_chunk == nullptr || chunk_samples == 0) return false;
    if (!s_boosted_slice_buffer) return false;

    if (chunk_samples != EI_WAKEWORD_SLICE_SAMPLES) {
        ESP_LOGW(TAG, "Chunk size mismatch! Expected %d, got %zu", EI_WAKEWORD_SLICE_SAMPLES, chunk_samples);
        return false;
    }

    // Runtime gain uses a rolling 1 s peak. The dataset recorder normalizes the
    // entire recording, so these two preprocessing paths are not identical.
    // Lọc 3-point median để loại bỏ gai nhiễu điện tử đơn lẻ, đồng thời lấy true_abs_peak chống cắt ngọn
    int16_t raw_peak = 0;
    int16_t true_abs_peak = 0;
    if (chunk_samples >= 3) {
        int16_t first_abs = (int16_t)abs(audio_chunk[0]);
        int16_t last_abs = (int16_t)abs(audio_chunk[chunk_samples - 1]);
        true_abs_peak = (first_abs > last_abs) ? first_abs : last_abs;
        for (size_t i = 1; i < chunk_samples - 1; i++) {
            int16_t v0 = abs(audio_chunk[i - 1]);
            int16_t v1 = abs(audio_chunk[i]);
            int16_t v2 = abs(audio_chunk[i + 1]);
            if (v1 > true_abs_peak) true_abs_peak = v1;
            int16_t med = (v0 < v1) ? ((v1 < v2) ? v1 : ((v0 < v2) ? v2 : v0))
                                    : ((v0 < v2) ? v0 : ((v1 < v2) ? v2 : v1));
            if (med > raw_peak) raw_peak = med;
        }
    } else {
        for (size_t i = 0; i < chunk_samples; i++) {
            int16_t abs_v = abs(audio_chunk[i]);
            if (abs_v > raw_peak) raw_peak = abs_v;
            if (abs_v > true_abs_peak) true_abs_peak = abs_v;
        }
    }

    // Cập nhật đỉnh lát hiện tại vào mảng 4 lát (1000ms)
    s_slice_peaks[s_peak_idx] = raw_peak;
    s_peak_idx = (s_peak_idx + 1) % 4;

    // Tìm đỉnh lớn nhất trên toàn bộ cửa sổ 1000ms để giữ nguyên vẹn bao hình động (dynamic envelope)
    int16_t window_peak = 0;
    for (int p = 0; p < 4; p++) {
        if (s_slice_peaks[p] > window_peak) window_peak = s_slice_peaks[p];
    }

    const int16_t TARGET_PEAK = 24500;
    float target_gain = 4.0f; // Mức khuếch đại cơ sở khi im lặng / sàn ồn
    if (window_peak > 90) {
        target_gain = (float)TARGET_PEAK / (float)window_peak;
        if (target_gain > 14.0f) target_gain = 14.0f; // Giới hạn trần 14.0x (+23 dB) khớp dataset_recorder.c
        if (target_gain < 1.0f) target_gain = 1.0f;
        // Tăng gain từ tốn khi yên tĩnh, nhưng hạ gain nhanh khi giọng nói vọt lên để tránh clipping
        if (target_gain > s_smooth_gain) {
            s_smooth_gain = 0.55f * s_smooth_gain + 0.45f * target_gain;
        } else {
            s_smooth_gain = 0.20f * s_smooth_gain + 0.80f * target_gain;
        }
    } else {
        target_gain = 4.0f;
        s_smooth_gain = 0.75f * s_smooth_gain + 0.25f * target_gain;
    }

    // Chốt chặn chống bão hòa cắt ngọn tức thì (Instant Anti-Clipping Limiter)
    float gain = s_smooth_gain;
    if (raw_peak > 100) {
        float raw_safe_gain = 27500.0f / (float)raw_peak;
        if (raw_safe_gain < 1.0f) raw_safe_gain = 1.0f;
        if (gain > raw_safe_gain) {
            gain = raw_safe_gain;
            s_smooth_gain = gain;
        }
    }
    if (true_abs_peak > 100) {
        float peak_safe_gain = 29500.0f / (float)true_abs_peak;
        if (peak_safe_gain < 1.0f) peak_safe_gain = 1.0f;
        if (gain > peak_safe_gain) {
            gain = peak_safe_gain;
        }
    }

    int16_t boosted_peak = 0;
    for (size_t i = 0; i < chunk_samples; i++) {
        int32_t val = (int32_t)((float)audio_chunk[i] * gain);
        if (val > 30000) val = 30000;
        else if (val < -30000) val = -30000;
        s_boosted_slice_buffer[i] = (int16_t)val;
        int16_t abs_b = abs(s_boosted_slice_buffer[i]);
        if (abs_b > boosted_peak) boosted_peak = abs_b;
    }

    // Cập nhật lịch sử đỉnh âm thanh sau khuếch đại của 4 lát gần nhất (1000ms khớp cửa sổ model)
    s_recent_boosted_peaks[s_boosted_peak_idx] = boosted_peak;
    s_boosted_peak_idx = (s_boosted_peak_idx + 1) % 4;

    int16_t max_recent_boosted_peak = 0;
    for (int p = 0; p < 4; p++) {
        if (s_recent_boosted_peaks[p] > max_recent_boosted_peak) max_recent_boosted_peak = s_recent_boosted_peaks[p];
    }

    signal_t signal;
    signal.total_length = chunk_samples;
    signal.get_data = &get_wakeword_audio_signal_data;

    ei_impulse_result_t result = { 0 };
    // Chạy continuous MFCC trên lát cắt 250ms bằng impulse của ModelWakeWord
    EI_IMPULSE_ERROR r = run_classifier_continuous(&ModelWakeWord::ei_default_impulse, 
                                                   &signal, &result, false, false);
    if (r != EI_IMPULSE_OK) {
        ESP_LOGE(TAG, "run_classifier_continuous error: %d", r);
        return false;
    }

    float hey_cherry_score = 0.0f;
    float noise_score = 0.0f;
    float unknown_score = 0.0f;
    float similar_score = 0.0f;
    float max_score = 0.0f;
    const char *best_label = "unknown";

    for (size_t i = 0; i < ModelWakeWord::ei_default_impulse.impulse->label_count; i++) {
        float val = result.classification[i].value;
        const char *lbl = result.classification[i].label;

        if (strcmp(lbl, "hey_cherry") == 0) {
            hey_cherry_score = val;
        } else if (strcmp(lbl, "noise") == 0) {
            noise_score = val;
        } else if (strcmp(lbl, "unknown") == 0) {
            unknown_score = val;
        } else if (strcmp(lbl, "similar") == 0) {
            similar_score = val;
        }

        if (val > max_score) {
            max_score = val;
            best_label = lbl;
        }
    }

    if (out_confidence) *out_confidence = hey_cherry_score;
    if (out_label) *out_label = best_label;

    if (hey_cherry_score >= 0.50f) {
        ESP_LOGI(TAG, "[EVAL] hey_cherry: %4.1f%% | similar: %4.1f%% | unknown: %4.1f%% | noise: %4.1f%% (RawPk: %d, x%.1f->%d | Top: '%s') | DSP: %ums, NN: %ums",
                 hey_cherry_score * 100.0f, similar_score * 100.0f, unknown_score * 100.0f, noise_score * 100.0f, 
                 raw_peak, gain, boosted_peak, best_label,
                 (unsigned int)result.timing.dsp, (unsigned int)result.timing.classification);
    } else {
        ESP_LOGD(TAG, "[EVAL] hey_cherry: %4.1f%% | similar: %4.1f%% | unknown: %4.1f%% | noise: %4.1f%% (RawPk: %d, x%.1f->%d | Top: '%s') | DSP: %ums, NN: %ums",
                 hey_cherry_score * 100.0f, similar_score * 100.0f, unknown_score * 100.0f, noise_score * 100.0f, 
                 raw_peak, gain, boosted_peak, best_label,
                 (unsigned int)result.timing.dsp, (unsigned int)result.timing.classification);
    }

    int64_t now_ms = esp_timer_get_time() / 1000;

    // 1. KIỂM TRA VETO LOCKOUT (ƯU TIÊN SỐ 1):
    // Khóa 350ms nếu phát hiện từ đồng âm (Hey Siri, Berry, Harry...).
    // LƯU Ý: Nếu ngay trước đó (250ms trước) vừa là "hey_cherry" sạch >= 70%, việc 'similar' vọt lên ở slice sau
    // là do chữ "Hey" đã trượt khỏi mép trái cửa sổ 1s để lại "...rry" — KHÔNG được kích hoạt Veto Lock lên âm đuôi này!
    if ((similar_score >= EI_WAKEWORD_VETO_SIMILAR_THRESH && similar_score > hey_cherry_score * 1.5f) ||
        (similar_score >= 0.70f)) {
        bool is_cherry_tail_slideout = (s_prev_hey_cherry_score >= 0.70f && s_prev_similar_score <= 0.12f);
        s_prev_hey_cherry_score = 0.0f;
        s_prev_similar_score = 0.0f;
        if (is_cherry_tail_slideout) {
            ESP_LOGD(TAG, "Tail slide-out after strong hey_cherry (similar: %.1f%%) -> Skip veto lock", similar_score * 100.0f);
        } else {
            s_veto_until_ms = now_ms + EI_WAKEWORD_VETO_DURATION_MS;
            ESP_LOGW(TAG, ">>> [VETO LOCK] Phát hiện dấu hiệu từ đồng âm (similar: %.1f%%, cherry: %.1f%%) -> Khóa %dms! <<<",
                     similar_score * 100.0f, hey_cherry_score * 100.0f, EI_WAKEWORD_VETO_DURATION_MS);
        }
        return false;
    }

    // 2. NẾU ĐANG TRONG THỜI GIAN KHÓA VETO:
    if (now_ms < s_veto_until_ms) {
        if (hey_cherry_score >= EI_WAKEWORD_CANDIDATE_THRESHOLD) {
            ESP_LOGW(TAG, ">>> [VETO BLOCKED] Bỏ qua hey_cherry %.1f%% do dính đuôi từ similar trước đó (còn %lld ms) <<<",
                     hey_cherry_score * 100.0f, (long long)(s_veto_until_ms - now_ms));
        }
        s_prev_hey_cherry_score = 0.0f;
        s_prev_similar_score = 0.0f;
        return false;
    }

    // 3. KIỂM TRA KÍCH HOẠT HYBRID (Chỉ thực thi khi now_ms >= s_veto_until_ms):

    // CHỐT CHẶN BIÊN ĐỘ GIỌNG NÓI TỐI THIỂU (ACOUSTIC PEAK GATE):
    // Giọng người thật sự (kể cả nói nhỏ) luôn phải đạt: window_peak >= EI_WAKEWORD_MIN_RAW_PEAK VÀ max_recent_boosted_peak >= EI_WAKEWORD_MIN_BOOSTED_PEAK
    bool has_speech_energy = (window_peak >= EI_WAKEWORD_MIN_RAW_PEAK) &&
                             (max_recent_boosted_peak >= EI_WAKEWORD_MIN_BOOSTED_PEAK);

    if (!has_speech_energy) {
        if (s_prev_hey_cherry_score >= EI_WAKEWORD_CANDIDATE_THRESHOLD && hey_cherry_score >= EI_WAKEWORD_CANDIDATE_THRESHOLD) {
            ESP_LOGW(TAG, ">>> [ENERGY GATE BLOCKED] Bỏ qua kích hoạt giả khi im lặng (hey_cherry: %.1f%% | RawPk=%d, min=%d | BoostedPk=%d, min=%d) <<<",
                     hey_cherry_score * 100.0f, window_peak, EI_WAKEWORD_MIN_RAW_PEAK, max_recent_boosted_peak, EI_WAKEWORD_MIN_BOOSTED_PEAK);
        }
        s_prev_hey_cherry_score = 0.0f;
        s_prev_similar_score = 0.0f;
        return false;
    }

    // Two agreeing windows can wake immediately. A clean single-window peak
    // remains a candidate; ai_edge verifies it against the following slice.
    bool has_wake_candidate = false;
    bool is_dual = false;
    float out_score = hey_cherry_score;

    bool sustained_clean_peak = (s_prev_hey_cherry_score >= 0.70f) &&
                                (hey_cherry_score >= 0.70f) &&
                                (similar_score <= 0.12f) &&
                                (s_prev_similar_score <= 0.15f) &&
                                (hey_cherry_score > unknown_score) &&
                                ((hey_cherry_score - unknown_score) >= 0.15f);

    bool is_dual_trigger = false;
    float avg_score = (s_prev_hey_cherry_score + hey_cherry_score) * 0.5f;
    if (s_prev_hey_cherry_score >= 0.45f && hey_cherry_score >= 0.60f) {
        is_dual_trigger = (avg_score >= EI_WAKEWORD_AVERAGE_THRESHOLD) &&
                          ((hey_cherry_score - similar_score) >= EI_WAKEWORD_DUAL_MARGIN) &&
                          (similar_score <= 0.12f) &&
                          (s_prev_similar_score <= 0.20f) &&
                          (hey_cherry_score > unknown_score);
    }

    bool is_clean_centered_peak = ((hey_cherry_score >= 0.88f) &&
                                   (similar_score <= 0.10f) &&
                                   (hey_cherry_score > unknown_score)) ||
                                  ((hey_cherry_score >= 0.75f) &&
                                   (similar_score <= 0.10f) &&
                                   ((hey_cherry_score - similar_score) >= 0.45f) &&
                                   ((hey_cherry_score - unknown_score) >= 0.20f));

    if (sustained_clean_peak) {
        out_score = (s_prev_hey_cherry_score > hey_cherry_score) ? s_prev_hey_cherry_score : hey_cherry_score;
        has_wake_candidate = true;
        is_dual = true;
        ESP_LOGI(TAG, "[WAKE_CANDIDATE] sustained curr=%.1f%% prev=%.1f%% similar=%.1f%% unknown=%.1f%%",
                 hey_cherry_score * 100.0f, s_prev_hey_cherry_score * 100.0f,
                 similar_score * 100.0f, unknown_score * 100.0f);
    } else if (is_dual_trigger) {
        out_score = (hey_cherry_score > avg_score && hey_cherry_score >= 0.80f) ? hey_cherry_score : avg_score;
        has_wake_candidate = true;
        is_dual = true;
        ESP_LOGI(TAG, "[WAKE_CANDIDATE] dual curr=%.1f%% prev=%.1f%% avg=%.1f%% similar=%.1f%%",
                 hey_cherry_score * 100.0f, s_prev_hey_cherry_score * 100.0f,
                 avg_score * 100.0f, similar_score * 100.0f);
    } else if (is_clean_centered_peak) {
        has_wake_candidate = true;
        is_dual = false;
        ESP_LOGI(TAG, "[WAKE_CANDIDATE] peak_1slice curr=%.1f%% prev=%.1f%% similar=%.1f%% unknown=%.1f%%",
                 hey_cherry_score * 100.0f, s_prev_hey_cherry_score * 100.0f,
                 similar_score * 100.0f, unknown_score * 100.0f);
    }

    // 4. CẬP NHẬT CHO CHU KỲ 250MS TIẾP THEO (Luôn giữ lịch sử để ai_edge đánh giá liên tục nếu từ chối):
    s_prev_hey_cherry_score = hey_cherry_score;
    s_prev_similar_score = similar_score;

    if (has_wake_candidate) {
        s_last_match_was_dual = is_dual;
        if (out_confidence) *out_confidence = out_score;
        return true;
    }
    return false;
}
