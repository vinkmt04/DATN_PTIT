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
#include <memory>

static_assert(EI_CLASSIFIER_PROJECT_ID == 1142431, "Unexpected wake word project");
static_assert(EI_CLASSIFIER_FREQUENCY == 16000, "Wake word input must be 16 kHz");
static_assert(EI_CLASSIFIER_RAW_SAMPLE_COUNT == 16000, "Wake word window must be 1 second");
static_assert(EI_CLASSIFIER_SLICE_SIZE == EI_WAKEWORD_SLICE_SAMPLES, "Wake word slice size mismatch");
static_assert(EI_CLASSIFIER_SLICE_SIZE == 4 * EI_WAKEWORD_SUBFRAME_SAMPLES, "Subframe geometry mismatch");
static_assert(EI_CLASSIFIER_LABEL_COUNT == 4, "Wake word label count mismatch");
static_assert(EI_CLASSIFIER_NN_INPUT_FRAME_SIZE == EI_WAKEWORD_NN_MFCC_FRAMES * EI_WAKEWORD_NUM_CEPSTRAL, "MFCC frame geometry mismatch");
static_assert(EI_WAKEWORD_VETO_DURATION_MS > 250, "Veto lock must outlive at least one 250ms slice");

static constexpr size_t EXT_MFCC_FEATURE_COUNT = EI_WAKEWORD_EXT_MFCC_FRAMES * EI_WAKEWORD_NUM_CEPSTRAL;

static const char *TAG = "ei_wakeword";

// Hằng số khuếch đại tuyến tính cố định sang miền float32:
// Khối MFCC của Model 1 bật cmvnw (win_size=101, chuẩn hóa cả Mean và Variance trên 16 hệ số cepstral).
// Giữ hệ số tỉ lệ KHÔNG ĐỔI giữa mọi lát cắt 250ms giúp khớp tuyệt đối với dataset_recorder_main.c
// (không tạo bước nhảy giả trên hệ số năng lượng c0 giữa các lát 250ms và không bao giờ cắt ngọn int16).
static constexpr float UNIFORM_FLOAT_SCALE = 4.0f;

typedef struct {
    int16_t rms;
    int16_t med_peak;
    uint16_t ongoing_run;
    uint8_t webrtc;
} ww_subframe_t;

static const int16_t *s_raw_slice_ptr = nullptr;
static float *s_cont_features_buf = nullptr;
static float *s_norm_features_buf = nullptr;
static uint64_t s_cont_features_written = 0;

static ww_subframe_t s_subframes[EI_WAKEWORD_HISTORY_SUBFRAMES];
static uint16_t s_ongoing_speech_frames = 0;
static uint16_t s_ongoing_quiet_frames = 0;

static float s_prev_hey_cherry_score = 0.0f;
static float s_prev_similar_score = 0.0f;
static float s_prev_unknown_score = 1.0f;
static float s_utt_max_similar = 0.0f;
static int64_t s_veto_until_ms = 0;

static int get_wakeword_audio_signal_data(size_t offset, size_t length, float *out_ptr) {
    if (!s_raw_slice_ptr) return -1;
    for (size_t i = 0; i < length; i++) {
        out_ptr[i] = (float)s_raw_slice_ptr[offset + i] * UNIFORM_FLOAT_SCALE;
    }
    return 0;
}

static void reset_utterance_history(bool clear_veto_timer) {
    s_prev_hey_cherry_score = 0.0f;
    s_prev_similar_score = 0.0f;
    s_prev_unknown_score = 1.0f;
    s_utt_max_similar = 0.0f;
    if (clear_veto_timer) {
        s_veto_until_ms = 0;
    }
}

static void clear_wakeword_runtime_state(void) {
    run_classifier_init(&ModelWakeWord::ei_default_impulse);
    s_cont_features_written = 0;
    if (s_cont_features_buf) {
        memset(s_cont_features_buf, 0, EXT_MFCC_FEATURE_COUNT * sizeof(float));
    }
    if (s_norm_features_buf) {
        memset(s_norm_features_buf, 0, EI_CLASSIFIER_NN_INPUT_FRAME_SIZE * sizeof(float));
    }
    memset(s_subframes, 0, sizeof(s_subframes));
    s_ongoing_speech_frames = 0;
    s_ongoing_quiet_frames = 0;
    reset_utterance_history(true);
}

bool ei_wakeword_init(void) {
    ESP_LOGI(TAG, "Initializing Model 1: 'Hey Cherry' Wake Word Engine (Uniform Continuous MFCC + 16-Subframe Verifier)...");

    if (!s_cont_features_buf) {
        s_cont_features_buf = (float *)heap_caps_malloc(
            EXT_MFCC_FEATURE_COUNT * sizeof(float), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_cont_features_buf) {
            s_cont_features_buf = (float *)malloc(EXT_MFCC_FEATURE_COUNT * sizeof(float));
        }
    }
    if (!s_norm_features_buf) {
        s_norm_features_buf = (float *)heap_caps_malloc(
            EI_CLASSIFIER_NN_INPUT_FRAME_SIZE * sizeof(float), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_norm_features_buf) {
            s_norm_features_buf = (float *)malloc(EI_CLASSIFIER_NN_INPUT_FRAME_SIZE * sizeof(float));
        }
    }
    if (!s_cont_features_buf || !s_norm_features_buf) {
        ESP_LOGE(TAG, "Failed to allocate Wake Word feature buffers in PSRAM!");
        return false;
    }

    clear_wakeword_runtime_state();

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
    clear_wakeword_runtime_state();
    ESP_LOGD(TAG, "Wake Word rolling buffer & acoustic verifier reset.");
}

// Bước 1 DSP: Cập nhật lát MFCC 250ms mới vào bộ đệm lịch sử 1.25s s_cont_features_buf (83 khung MFCC, 0ms tốn thêm DSP)
static EI_IMPULSE_ERROR update_continuous_mfcc_slice(signal_t *signal, uint32_t *out_dsp_ms) {
    const ei_impulse_t *impulse = ModelWakeWord::ei_default_impulse.impulse;
    uint64_t dsp_start_us = ei_read_timer_us();

    if (impulse->dsp_blocks_size != 1) {
        return EI_IMPULSE_DSP_ERROR;
    }
    ei_model_dsp_t block = impulse->dsp_blocks[0];
    ei::matrix_t fm(1, EXT_MFCC_FEATURE_COUNT, s_cont_features_buf);
    matrix_size_t features_written = {0, 0};

#if EIDSP_SIGNAL_C_FN_POINTER
    if (block.axes_size != impulse->raw_samples_per_frame) {
        return EI_IMPULSE_DSP_ERROR;
    }
    int ret = extract_mfcc_per_slice_features(signal, &fm, block.config, impulse->frequency, &features_written);
#else
    SignalWithAxes swa(signal, block.axes, block.axes_size, impulse);
    int ret = extract_mfcc_per_slice_features(swa.get_signal(), &fm, block.config, impulse->frequency, &features_written);
#endif
    if (ret != EIDSP_OK) {
        return EI_IMPULSE_DSP_ERROR;
    }

    s_cont_features_written += (uint64_t)(features_written.rows * features_written.cols);

    uint64_t dsp_us = ei_read_timer_us() - dsp_start_us;
    if (out_dsp_ms) {
        *out_dsp_ms = (uint32_t)((dsp_us + 500) / 1000);
    }
    return EI_IMPULSE_OK;
}

// Bước 2 NN (Chỉ chạy khi có tiếng nói ứng viên; trích xuất cửa sổ 66 khung MFCC = 1.0s tại mfcc_frame_offset 0..17):
static EI_IMPULSE_ERROR run_gated_cmvn_and_nn(ei_impulse_result_t *result, uint32_t base_dsp_ms, int mfcc_frame_offset) {
    ei_impulse_handle_t *handle = &ModelWakeWord::ei_default_impulse;
    const ei_impulse_t *impulse = handle->impulse;

    memset(result, 0, sizeof(ei_impulse_result_t));

#if EI_CLASSIFIER_RESULT_CLASSIFICATION_IS_STATICALLY_ALLOCATED == 0
    static std::vector<ei_impulse_result_classification_t> classification_results;
    classification_results.clear();
    for (size_t ix = 0; ix < impulse->label_count; ix++) {
        ei_impulse_result_classification_t c = {
            .label = impulse->categories[ix],
            .value = 0.0f
        };
        classification_results.push_back(c);
    }
    result->classification = classification_results.data();
#else
    for (size_t i = 0; i < impulse->label_count; i++) {
        result->classification[i].label = impulse->categories[i];
    }
#endif

    std::unique_ptr<ei_feature_t[]> raw_results_ptr(new ei_feature_t[impulse->learning_blocks_size]);
    result->_raw_outputs = raw_results_ptr.get();
    memset(result->_raw_outputs, 0, sizeof(ei_feature_t) * impulse->learning_blocks_size);

    if (mfcc_frame_offset < 0) mfcc_frame_offset = 0;
    if (mfcc_frame_offset > EI_WAKEWORD_MAX_MFCC_OFFSET) mfcc_frame_offset = EI_WAKEWORD_MAX_MFCC_OFFSET;

    uint64_t cmvn_start_us = ei_read_timer_us();
    memcpy(s_norm_features_buf,
           s_cont_features_buf + (size_t)mfcc_frame_offset * EI_WAKEWORD_NUM_CEPSTRAL,
           impulse->nn_input_frame_size * sizeof(float));

    ei_model_dsp_t dsp_block = impulse->dsp_blocks[0];
    ei::matrix_t norm_matrix(1, dsp_block.n_output_features, s_norm_features_buf);
    calc_cepstral_mean_and_var_normalization_mfcc(&norm_matrix, dsp_block.config);

    ei_feature_t features[1];
    features[0].matrix = &norm_matrix;
    features[0].blockId = dsp_block.blockId;

    uint64_t cmvn_us = ei_read_timer_us() - cmvn_start_us;

    EI_IMPULSE_ERROR err = run_inference(handle, features, result, false);
    if (err != EI_IMPULSE_OK) {
        return err;
    }
    err = run_postprocessing(handle, result);
    if (err != EI_IMPULSE_OK) {
        return err;
    }

    result->timing.dsp_us = (uint64_t)base_dsp_ms * 1000ULL + cmvn_us;
    ei_result_struct_timing_us_to_ms(result);
    return EI_IMPULSE_OK;
}

static void analyze_subframe_1000(const int16_t *samples, size_t count, int16_t *out_rms, int16_t *out_med_peak) {
    int64_t sum_sq = 0;
    int16_t med_peak = 0;
    for (size_t i = 0; i < count; i++) {
        int32_t v = samples[i];
        sum_sq += (int64_t)v * (int64_t)v;
    }
    if (count >= 3) {
        for (size_t i = 1; i < count - 1; i++) {
            int16_t v0 = (int16_t)abs(samples[i - 1]);
            int16_t v1 = (int16_t)abs(samples[i]);
            int16_t v2 = (int16_t)abs(samples[i + 1]);
            int16_t med = (v0 < v1) ? ((v1 < v2) ? v1 : ((v0 < v2) ? v2 : v0))
                                    : ((v0 < v2) ? v0 : ((v1 < v2) ? v2 : v1));
            if (med > med_peak) med_peak = med;
        }
    }
    int rms = (count > 0) ? (int)sqrt((double)sum_sq / (double)count) : 0;
    if (rms > 32767) rms = 32767;
    *out_rms = (int16_t)rms;
    *out_med_peak = med_peak;
}

bool ei_wakeword_process_slice(const int16_t *audio_chunk, size_t chunk_samples,
                               int ambient_rms, uint8_t sub_webrtc_mask,
                               float *out_confidence, const char **out_label) {
    if (out_confidence) *out_confidence = 0.0f;
    if (out_label) *out_label = "noise";

    if (!audio_chunk || chunk_samples != EI_WAKEWORD_SLICE_SAMPLES ||
        !s_cont_features_buf || !s_norm_features_buf) {
        return false;
    }

    if (ambient_rms < 15) ambient_rms = 15;
    if (ambient_rms > 180) ambient_rms = 180;

    // 1. Trượt mảng 20 khung phụ (20 * 62.5ms = 1250ms) sang trái 4 khung và nạp 4 khung mới vào [16..19]
    memmove(&s_subframes[0], &s_subframes[4], (EI_WAKEWORD_HISTORY_SUBFRAMES - 4) * sizeof(ww_subframe_t));

    int rt_voice_rms_gate = (int)(ambient_rms * 1.65f + 12.0f);
    if (rt_voice_rms_gate < 32) rt_voice_rms_gate = 32;

    int16_t curr_slice_peak = 0;
    for (int sub = 0; sub < 4; sub++) {
        const int16_t *sub_ptr = &audio_chunk[sub * EI_WAKEWORD_SUBFRAME_SAMPLES];
        int16_t sub_rms = 0;
        int16_t sub_peak = 0;
        analyze_subframe_1000(sub_ptr, EI_WAKEWORD_SUBFRAME_SAMPLES, &sub_rms, &sub_peak);
        if (sub_peak > curr_slice_peak) curr_slice_peak = sub_peak;

        bool sub_webrtc = ((sub_webrtc_mask >> sub) & 0x01) != 0;
        // Chỉ tính hội thoại người nói khi có WebRTC VAD xác nhận formant giọng nói,
        // ngăn tiếng quạt / điều hòa (sub_webrtc == 0) cộng dồn run vô hạn gây khóa chết Wake Word.
        bool sub_rt_active = sub_webrtc && (sub_rms >= rt_voice_rms_gate);

        if (sub_rt_active) {
            if (s_ongoing_speech_frames < 1000) {
                s_ongoing_speech_frames++;
            }
            s_ongoing_quiet_frames = 0;
        } else {
            if (s_ongoing_quiet_frames < 1000) {
                s_ongoing_quiet_frames++;
            }
            // Khoảng nghỉ tự nhiên >= 3 khung phụ (187.5ms) tách biệt cụm phát âm mới khỏi câu trước
            if (s_ongoing_quiet_frames >= 3) {
                s_ongoing_speech_frames = 0;
            }
            // Dứt im lặng >= 4 khung phụ (250ms = trọn 1 lát) -> xóa lịch sử đỉnh 'similar' của cụm cũ
            if (s_ongoing_quiet_frames >= 4) {
                s_utt_max_similar = 0.0f;
            }
        }

        int dst_idx = (EI_WAKEWORD_HISTORY_SUBFRAMES - 4) + sub;
        s_subframes[dst_idx].rms = sub_rms;
        s_subframes[dst_idx].med_peak = sub_peak;
        s_subframes[dst_idx].ongoing_run = s_ongoing_speech_frames;
        s_subframes[dst_idx].webrtc = sub_webrtc ? 1 : 0;
    }

    // 2. Luôn cập nhật MFCC của lát 250ms mới vào bộ đệm 1.25s với hệ số tỉ lệ float cố định
    s_raw_slice_ptr = audio_chunk;
    signal_t signal;
    signal.total_length = chunk_samples;
    signal.get_data = &get_wakeword_audio_signal_data;

    uint32_t dsp_ms = 0;
    EI_IMPULSE_ERROR dsp_err = update_continuous_mfcc_slice(&signal, &dsp_ms);
    s_raw_slice_ptr = nullptr;

    if (dsp_err != EI_IMPULSE_OK) {
        ESP_LOGE(TAG, "update_continuous_mfcc_slice error: %d", (int)dsp_err);
        return false;
    }

    if (s_cont_features_written < ModelWakeWord::ei_default_impulse.impulse->nn_input_frame_size) {
        return false;
    }

    int min_valid_mfcc_offset = (s_cont_features_written >= EXT_MFCC_FEATURE_COUNT) ? 0 : EI_WAKEWORD_MAX_MFCC_OFFSET;
    int min_valid_sub_idx = (min_valid_mfcc_offset == 0) ? 0 : 4;

    // 3. Phân tích bao hình âm học trên dải lịch sử 1.25s (f[min_valid_sub_idx..19]) và trích xuất Cụm Giọng Nói Chính
    int16_t win_max_rms = 0;
    int16_t win_max_peak = 0;
    for (int k = min_valid_sub_idx; k < EI_WAKEWORD_HISTORY_SUBFRAMES; k++) {
        if (s_subframes[k].rms > win_max_rms) win_max_rms = s_subframes[k].rms;
        if (s_subframes[k].med_peak > win_max_peak) win_max_peak = s_subframes[k].med_peak;
    }

    int abs_rms_gate = (int)(ambient_rms * 1.55f + 10.0f);
    if (abs_rms_gate < 30) abs_rms_gate = 30;
    int rel_rms_gate = (int)(win_max_rms * 0.16f);
    int sub_rms_gate = (abs_rms_gate > rel_rms_gate) ? abs_rms_gate : rel_rms_gate;
    int strong_rms_rescue = (int)(ambient_rms * 2.25f + 18.0f);

    bool voiced_ext[EI_WAKEWORD_HISTORY_SUBFRAMES] = {false};
    int recent_voiced_cnt = 0;
    for (int k = min_valid_sub_idx; k < EI_WAKEWORD_HISTORY_SUBFRAMES; k++) {
        voiced_ext[k] = (s_subframes[k].rms >= sub_rms_gate) &&
                        (s_subframes[k].webrtc != 0 ||
                         s_subframes[k].med_peak >= 140 ||
                         s_subframes[k].rms >= strong_rms_rescue);
        if (voiced_ext[k] && k >= 10) {
            recent_voiced_cnt++;
        }
    }

    // Gom cụm giọng nói chính đang hoạt động (chấp nhận cả cụm đã kết thúc ở nửa trái >= 8 miễn là vẫn còn nằm trọn trong dải lịch sử 1.25s,
    // để một câu nói hoàn chỉnh luôn có tối thiểu 2 chu kỳ 250ms được CĂN TÂM liên tiếp không bị hụt 1 lát!):
    int ext_first = -1;
    int ext_last = -1;
    int cluster_voiced = 0;
    int best_cluster_energy = 0;

    int k = min_valid_sub_idx;
    while (k < EI_WAKEWORD_HISTORY_SUBFRAMES) {
        if (!voiced_ext[k]) {
            k++;
            continue;
        }
        int c_start = k;
        int c_end = k;
        int c_voiced = 0;
        int c_energy = 0;
        int gap = 0;
        int idx = k;
        while (idx < EI_WAKEWORD_HISTORY_SUBFRAMES) {
            if (voiced_ext[idx]) {
                c_end = idx;
                c_voiced++;
                c_energy += s_subframes[idx].rms;
                gap = 0;
            } else {
                gap++;
                if (gap > 2) {
                    break;
                }
            }
            idx++;
        }
        if (c_end >= 8 && c_energy > best_cluster_energy) {
            best_cluster_energy = c_energy;
            ext_first = c_start;
            ext_last = c_end;
            cluster_voiced = c_voiced;
        }
        k = c_end + 1;
    }

    int cluster_span = (ext_first >= 0 && ext_last >= ext_first) ? (ext_last - ext_first + 1) : 0;

    // Xác định câu nói đã dứt ở mép phải hay vẫn còn đang phát âm dở ở f[19]:
    bool phrase_settled = (ext_last >= 0) &&
                          ((!voiced_ext[19]) || (s_subframes[19].rms <= (int)(win_max_rms * 0.40f)));

    // Chọn vị trí trích xuất cửa sổ 1.00s (66 khung MFCC, độ phân giải 15ms):
    // - Khi câu vẫn đang nói ở f[19] (!phrase_settled): lấy 1.00s mới nhất sát mép phải (mfcc_offset = 17).
    // - Khi câu vừa dứt nhịp (phrase_settled): tự động CĂN TÂM cụm [ext_first..ext_last] vào chính giữa cửa sổ 1.00s,
    //   xóa hoàn toàn điểm mù lệch pha của bước nhảy 250ms (khớp y hệt phân bố Split Sample lúc huấn luyện)!
    int mfcc_offset = EI_WAKEWORD_MAX_MFCC_OFFSET;
    if (phrase_settled && ext_first >= 0) {
        float center_mfcc = (((float)(ext_first + ext_last) + 1.0f) * 0.5f / (float)EI_WAKEWORD_HISTORY_SUBFRAMES) *
                            (float)EI_WAKEWORD_EXT_MFCC_FRAMES;
        mfcc_offset = (int)lroundf(center_mfcc - ((float)EI_WAKEWORD_NN_MFCC_FRAMES * 0.5f));
        if (mfcc_offset < min_valid_mfcc_offset) mfcc_offset = min_valid_mfcc_offset;
        if (mfcc_offset > EI_WAKEWORD_MAX_MFCC_OFFSET) mfcc_offset = EI_WAKEWORD_MAX_MFCC_OFFSET;
    }

    int win_sub_offset = (mfcc_offset * 4 + 8) / EI_WAKEWORD_MAX_MFCC_OFFSET;
    if (win_sub_offset < min_valid_sub_idx) win_sub_offset = min_valid_sub_idx;
    if (win_sub_offset > 4) win_sub_offset = 4;

    int webrtc_cnt = 0;
    for (int w = 0; w < EI_WAKEWORD_WINDOW_SUBFRAMES; w++) {
        if (s_subframes[win_sub_offset + w].webrtc) {
            webrtc_cnt++;
        }
    }

    int cluster_first = (ext_first >= 0) ? (ext_first - win_sub_offset) : -1;
    int cluster_last = (ext_last >= 0) ? (ext_last - win_sub_offset) : -1;
    if (cluster_first < 0 && ext_first >= 0) cluster_first = 0;
    if (cluster_last >= EI_WAKEWORD_WINDOW_SUBFRAMES) cluster_last = EI_WAKEWORD_WINDOW_SUBFRAMES - 1;

    int min_snr_rms = (int)(ambient_rms * 1.65f + 12.0f);
    if (min_snr_rms < 36) min_snr_rms = 36;

    bool has_valid_speech_window = (win_max_peak >= EI_WAKEWORD_MIN_RAW_PEAK) &&
                                   (win_max_rms >= min_snr_rms) &&
                                   (cluster_voiced >= 4) &&
                                   (cluster_span >= 5) &&
                                   (webrtc_cnt >= 2) &&
                                   (ext_first > min_valid_sub_idx || recent_voiced_cnt >= 1) &&
                                   (ext_last >= 8);

    // Cổng tiết kiệm CPU Core 1 & Chặn kích hoạt ảo khi im lặng:
    if (!has_valid_speech_window) {
        reset_utterance_history(false);
        return false;
    }

    // 4. Chạy CMVN + TFLite NN trên cửa sổ 1.0s đã căn tâm tối ưu
    ei_impulse_result_t result = {0};
    EI_IMPULSE_ERROR nn_err = run_gated_cmvn_and_nn(&result, dsp_ms, mfcc_offset);
    if (nn_err != EI_IMPULSE_OK) {
        ESP_LOGE(TAG, "run_gated_cmvn_and_nn error: %d", (int)nn_err);
        reset_utterance_history(false);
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

    uint16_t pre_ongoing = (ext_first >= 0) ? s_subframes[ext_first].ongoing_run : 0;
    uint16_t end_ongoing = (ext_last >= 0) ? s_subframes[ext_last].ongoing_run : 0;
    // Nếu ngay trước cụm phát âm có >= 3 khung phụ yên tĩnh (!voiced_ext[..ext_first-1], >= 187.5ms),
    // đó là bằng chứng âm học trực tiếp rằng người nói đã ngắt nhịp trước khi gọi từ khóa -> đồng bộ lại bộ đếm run.
    if (ext_first >= min_valid_sub_idx + 3) {
        int quiet_prefix = 0;
        for (int q = ext_first - 1; q >= min_valid_sub_idx; q--) {
            if (!voiced_ext[q]) {
                quiet_prefix++;
            } else {
                break;
            }
        }
        if (quiet_prefix >= 3) {
            pre_ongoing = 1;
            end_ongoing = (uint16_t)cluster_span;
            s_ongoing_speech_frames = voiced_ext[19] ? (uint16_t)(19 - ext_first + 1) : 0;
        }
    }
    bool is_mid_conversation = (pre_ongoing >= 8) || (end_ongoing >= 18);

    // 1. Khi câu nói chưa dứt ở sát mép phải (!phrase_settled), HOẶC vừa mới chấm khỏi mép phải (ext_last >= 14):
    //    âm cuối "-rry" còn nhẹ ở đuôi hoặc chưa vào trọn tâm -> chưa ghi s_utt_max_similar quá sớm.
    // 2. Ngược lại, nếu tại cửa sổ ĐÃ DỨT ÂM & CĂN TÂM hiện tại mà hey_cherry thắng áp đảo (>= 85% và gấp >= 6 lần similar),
    //    đỉnh similar thoáng qua lúc câu còn đang vào khung trước đó chỉ là nhiễu quá độ mép phải -> hạ s_utt_max_similar theo thực tế đã căn tâm.
    bool is_right_edge_transient = (!phrase_settled) || (ext_last >= 14);
    if (!is_right_edge_transient && similar_score > hey_cherry_score && similar_score > s_utt_max_similar) {
        s_utt_max_similar = similar_score;
    }
    if (phrase_settled && hey_cherry_score >= 0.85f && similar_score <= 0.12f && (hey_cherry_score >= similar_score * 6.0f)) {
        if (s_utt_max_similar > similar_score) {
            s_utt_max_similar = similar_score;
        }
    }

    if (hey_cherry_score >= 0.45f || similar_score >= 0.50f) {
        ESP_LOGI(TAG, "[EVAL] hey_cherry: %4.1f%% | similar: %4.1f%% (uttMax:%4.1f%%) | unknown: %4.1f%% | noise: %4.1f%% (SlicePk:%d WinPk:%d MaxRMS:%d | Seg:[%d..%d] off=%d settled=%d span=%d v=%d vad=%d run=%u/%u) | DSP:%ums NN:%ums",
                 hey_cherry_score * 100.0f, similar_score * 100.0f, s_utt_max_similar * 100.0f,
                 unknown_score * 100.0f, noise_score * 100.0f,
                 curr_slice_peak, win_max_peak, win_max_rms,
                 cluster_first, cluster_last, mfcc_offset, phrase_settled ? 1 : 0,
                 cluster_span, cluster_voiced, webrtc_cnt,
                 (unsigned int)pre_ongoing, (unsigned int)end_ongoing,
                 (unsigned int)result.timing.dsp, (unsigned int)result.timing.classification);
    }

    int64_t now_ms = esp_timer_get_time() / 1000;

    // 5. KIỂM TRA VETO LOCKOUT (350ms > 1 chu kỳ 250ms, bảo vệ pha trượt ra mép trái của các từ đồng âm ĐÃ ĐỊNH HÌNH):
    // Tuyệt đối chỉ kích hoạt khóa 350ms khi câu nói ĐÃ DỨT ÂM và trôi vào trong cửa sổ (phrase_settled && ext_last <= 13),
    // không bao giờ khóa khi câu còn đang nói hoặc vừa mới chớm rời mép phải (ext_last >= 14), vì lúc đó âm cuối "-rry" chưa vào trọn tâm!
    bool is_settled_interior_similar = phrase_settled && (ext_last >= 0) && (ext_last <= 13);
    bool is_strong_similar = is_settled_interior_similar &&
                             ((similar_score >= EI_WAKEWORD_VETO_SIMILAR_THRESH &&
                               similar_score > hey_cherry_score * 1.5f) ||
                              (similar_score >= 0.65f)) &&
                             (hey_cherry_score < 0.30f);

    if (is_strong_similar) {
        bool is_cherry_tail_slideout = (s_prev_hey_cherry_score >= 0.70f && s_prev_similar_score <= 0.15f);
        s_prev_hey_cherry_score = 0.0f;
        s_prev_similar_score = similar_score;
        s_prev_unknown_score = unknown_score;

        if (is_cherry_tail_slideout || is_right_edge_transient) {
            ESP_LOGD(TAG, "Skip veto lock on %s (similar=%.1f%%, seg=[%d..%d])",
                     is_right_edge_transient ? "right-edge transient" : "cherry tail slide-out",
                     similar_score * 100.0f, cluster_first, cluster_last);
        } else {
            s_veto_until_ms = now_ms + EI_WAKEWORD_VETO_DURATION_MS;
            ESP_LOGW(TAG, ">>> [VETO LOCK] Phát hiện từ đồng âm đã định hình (similar: %.1f%%, cherry: %.1f%%, seg=[%d..%d]) -> Khóa %dms! <<<",
                     similar_score * 100.0f, hey_cherry_score * 100.0f,
                     cluster_first, cluster_last, EI_WAKEWORD_VETO_DURATION_MS);
        }
        return false;
    }

    if (now_ms < s_veto_until_ms) {
        if (hey_cherry_score >= 0.50f) {
            ESP_LOGW(TAG, ">>> [VETO BLOCKED] Bỏ qua hey_cherry %.1f%% do khóa đồng âm trước đó (còn %lld ms) <<<",
                     hey_cherry_score * 100.0f, (long long)(s_veto_until_ms - now_ms));
        }
        s_prev_hey_cherry_score = 0.0f;
        s_prev_similar_score = similar_score;
        s_prev_unknown_score = unknown_score;
        return false;
    }

    // 6. CHỐT CHẶN HỘI THOẠI LIÊN TỤC (Chặn kích hoạt nhầm khi đang nói chuyện dài không ngắt nhịp):
    if (is_mid_conversation) {
        if (hey_cherry_score >= 0.70f) {
            ESP_LOGI(TAG, "[WAKE_REJECT] continuous conversation guard (score=%.1f%%, pre_run=%u, end_run=%u)",
                     hey_cherry_score * 100.0f, (unsigned int)pre_ongoing, (unsigned int)end_ongoing);
        }
        s_prev_hey_cherry_score = 0.0f;
        s_prev_similar_score = 0.0f;
        s_prev_unknown_score = 1.0f;
        return false;
    }

    // 7. HAI BẤT BIẾN QUYẾT ĐỊNH TRÊN CỬA SỔ CĂN TÂM 1.0S (TỪ LỊCH SỬ 1.25S):
    float max_two = (s_prev_hey_cherry_score > hey_cherry_score) ? s_prev_hey_cherry_score : hey_cherry_score;
    float min_two = (s_prev_hey_cherry_score < hey_cherry_score) ? s_prev_hey_cherry_score : hey_cherry_score;
    float avg_score = (s_prev_hey_cherry_score + hey_cherry_score) * 0.5f;
    float avg_similar = (s_prev_similar_score + similar_score) * 0.5f;
    float avg_unknown = (s_prev_unknown_score + unknown_score) * 0.5f;

    // Lọc đồng âm dai dẳng ("Hey Siri" / "Hey Kerry" thường neo similar >= 8-13% ở cả 2 lát và hey_cherry < 90%):
    bool persistent_similar = ((s_prev_similar_score >= EI_WAKEWORD_PERSIST_SIMILAR_THRESH) &&
                               (similar_score >= EI_WAKEWORD_PERSIST_SIMILAR_THRESH)) ||
                              (avg_similar >= 0.09f);
    bool passes_homophone_guard = !persistent_similar ||
                                  ((max_two >= EI_WAKEWORD_PERSIST_OVERRIDE_PEAK) && (hey_cherry_score >= 0.85f));

    // Khi câu vẫn đang nói dở ở mép phải (!phrase_settled), chỉ cho phép chốt sớm nếu tín hiệu rất sạch (hey_cherry >= 90%, similar <= 6%);
    // còn lại đợi lát kế tiếp khi câu đã dứt và được căn tâm 1.0s để phân định chính xác.
    bool settled_or_unambiguous = phrase_settled ||
                                  ((hey_cherry_score >= 0.90f) && (similar_score <= 0.06f) && (avg_similar <= 0.07f));

    bool symmetric_pair = (min_two >= EI_WAKEWORD_DUAL_SLICE_MIN);
    bool asymmetric_peak_pair = (max_two >= EI_WAKEWORD_ASYM_PEAK_MIN) &&
                                (min_two >= EI_WAKEWORD_ASYM_PARTNER_MIN) &&
                                (cluster_span >= 7) &&
                                (cluster_voiced >= 6);
    bool phrase_has_full_body = (cluster_span >= 6) && (cluster_voiced >= 5) && (webrtc_cnt >= 2);

    bool dual_window_accept = phrase_has_full_body &&
                              settled_or_unambiguous &&
                              passes_homophone_guard &&
                              (symmetric_pair || asymmetric_peak_pair) &&
                              (avg_score >= EI_WAKEWORD_AVERAGE_THRESHOLD) &&
                              (avg_similar <= EI_WAKEWORD_AVG_SIMILAR_MAX) &&
                              (similar_score <= EI_WAKEWORD_CURR_SIMILAR_MAX) &&
                              (s_utt_max_similar <= EI_WAKEWORD_UTT_SIMILAR_MAX) &&
                              (avg_unknown <= EI_WAKEWORD_AVG_UNKNOWN_MAX) &&
                              ((hey_cherry_score - similar_score) >= EI_WAKEWORD_DUAL_MARGIN);

    if (dual_window_accept) {
        ESP_LOGI(TAG, "[WAKE_ACCEPT] dual_window curr=%.1f%% prev=%.1f%% avg=%.1f%% avg_sim=%.1f%% avg_unk=%.1f%% utt_sim=%.1f%% off=%d seg=[%d..%d] span=%d v=%d",
                 hey_cherry_score * 100.0f, s_prev_hey_cherry_score * 100.0f, avg_score * 100.0f,
                 avg_similar * 100.0f, avg_unknown * 100.0f, s_utt_max_similar * 100.0f,
                 mfcc_offset, cluster_first, cluster_last, cluster_span, cluster_voiced);
        if (out_confidence) *out_confidence = max_two;
        if (out_label) *out_label = "hey_cherry";
        return true;
    }

    // Bất biến B: Câu nói 3 âm tiết trọn vẹn đã dứt âm (phrase_settled) và được CĂN TÂM trong cửa sổ 1.0s:
    // - Nhánh sạch: hey_cherry >= 82.0%, similar <= 10.5% (vẫn dưới sàn Hey Siri/Kerry >= 12.5%),
    //   và lát trước không phải đồng âm kéo dài (hoặc lát trước chỉ là pha quá độ chưa căn tâm < 50% khi câu mới vào mép phải).
    // - Nhánh đỉnh cao: hey_cherry >= 88.0%, similar <= 14.0%, cách biệt >= 74.0%.
    bool prev_not_persistent_homophone = (s_prev_similar_score < 0.11f) ||
                                         (s_prev_hey_cherry_score < 0.50f && hey_cherry_score >= 0.86f);
    bool clean_centered_score = (hey_cherry_score >= EI_WAKEWORD_CENTERED_CLEAN_THRESH) &&
                                (similar_score <= EI_WAKEWORD_CENTERED_CLEAN_SIM_MAX) &&
                                prev_not_persistent_homophone;
    bool high_centered_score = (hey_cherry_score >= EI_WAKEWORD_SINGLE_THRESHOLD) &&
                               (similar_score <= EI_WAKEWORD_SINGLE_SIMILAR_MAX) &&
                               ((hey_cherry_score - similar_score) >= EI_WAKEWORD_SINGLE_SIMILAR_MARGIN);

    bool centered_settled_accept = phrase_settled &&
                                   (cluster_span >= 7) &&
                                   (cluster_voiced >= 6) &&
                                   (webrtc_cnt >= 2) &&
                                   (s_utt_max_similar <= EI_WAKEWORD_UTT_SIMILAR_MAX) &&
                                   (unknown_score <= EI_WAKEWORD_SINGLE_UNKNOWN_MAX) &&
                                   (clean_centered_score || high_centered_score);

    if (centered_settled_accept) {
        ESP_LOGI(TAG, "[WAKE_ACCEPT] centered_settled score=%.1f%% sim=%.1f%% utt_sim=%.1f%% off=%d seg=[%d..%d] span=%d v=%d",
                 hey_cherry_score * 100.0f, similar_score * 100.0f, s_utt_max_similar * 100.0f,
                 mfcc_offset, cluster_first, cluster_last, cluster_span, cluster_voiced);
        if (out_confidence) *out_confidence = hey_cherry_score;
        if (out_label) *out_label = "hey_cherry";
        return true;
    }

    s_prev_hey_cherry_score = hey_cherry_score;
    s_prev_similar_score = similar_score;
    s_prev_unknown_score = unknown_score;
    return false;
}
