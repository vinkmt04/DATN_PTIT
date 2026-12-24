#include "include/ei_wrapper.h"
#include "model_wakeword/model-parameters/model_metadata.h"
#include "edge-impulse-sdk/classifier/ei_run_dsp.h"
#include "model_wakeword/model-parameters/model_variables.h"

using namespace ModelWakeWord;

#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "esp_log.h"
#include "wake_evidence.h"
#include "esp_heap_caps.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>


static_assert(EI_CLASSIFIER_PROJECT_ID == 1142431, "Unexpected wake word project");
static_assert(EI_CLASSIFIER_FREQUENCY == 16000, "Wake word input must be 16 kHz");
static_assert(EI_CLASSIFIER_RAW_SAMPLE_COUNT == 16000, "Wake word window must be 1 second");
static_assert(EI_CLASSIFIER_SLICE_SIZE == EI_WAKEWORD_SLICE_SAMPLES, "Wake word slice size mismatch");
static_assert(EI_CLASSIFIER_SLICE_SIZE == 4 * EI_WAKEWORD_SUBFRAME_SAMPLES, "Subframe geometry mismatch");
static_assert(EI_CLASSIFIER_LABEL_COUNT == 4, "Wake word label count mismatch");
static_assert(EI_CLASSIFIER_NN_INPUT_FRAME_SIZE == EI_WAKEWORD_NN_MFCC_FRAMES * EI_WAKEWORD_NUM_CEPSTRAL, "MFCC frame geometry mismatch");
static constexpr size_t EXT_MFCC_FEATURE_COUNT = EI_WAKEWORD_EXT_MFCC_FRAMES * EI_WAKEWORD_NUM_CEPSTRAL;

static const char *TAG = "ei_wakeword";

// Fixed float gain across slices. The recorder also supports auto gain.
static constexpr float UNIFORM_FLOAT_SCALE = 4.0f;

typedef struct {
    int16_t med_peak;
    uint16_t ongoing_run;
    WakeContext context;
} ww_subframe_t;

static const int16_t *s_raw_slice_ptr = nullptr;
static float *s_cont_features_buf = nullptr;
static float *s_norm_features_buf = nullptr;
static uint64_t s_cont_features_written = 0;

static ww_subframe_t s_subframes[EI_WAKEWORD_HISTORY_SUBFRAMES];
static WakeRun s_voice_run;

static WakeEvidence s_evidence;
static uint64_t s_subframes_seen = 0;

static int get_wakeword_audio_signal_data(size_t offset, size_t length, float *out_ptr) {
    if (!s_raw_slice_ptr) return -1;
    for (size_t i = 0; i < length; i++) {
        out_ptr[i] = (float)s_raw_slice_ptr[offset + i] * UNIFORM_FLOAT_SCALE;
    }
    return 0;
}

static void clear_wakeword_runtime_state(void) {
    run_classifier_init(&ModelWakeWord::ei_default_impulse);
    s_cont_features_written = 0;
    s_subframes_seen = 0;
    if (s_cont_features_buf) {
        memset(s_cont_features_buf, 0, EXT_MFCC_FEATURE_COUNT * sizeof(float));
    }
    if (s_norm_features_buf) {
        memset(s_norm_features_buf, 0, EI_CLASSIFIER_NN_INPUT_FRAME_SIZE * sizeof(float));
    }
    memset(s_subframes, 0, sizeof(s_subframes));
    s_voice_run = {};
    s_evidence = {};
}

bool ei_wakeword_init(void) {
    ESP_LOGI(TAG, "Initializing Model 1: 'Hey Cherry' Wake Word Engine (Continuous MFCC + contextual wake verification)...");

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

int ei_wakeword_vad_gain(int rms) {
    return s_voice_run.vad_gain(rms);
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
struct WakeInference {
    ei_impulse_result_t result;
    ei_feature_t raw[1];
#if EI_CLASSIFIER_RESULT_CLASSIFICATION_IS_STATICALLY_ALLOCATED == 0
    ei_impulse_result_classification_t labels[EI_CLASSIFIER_LABEL_COUNT];
#endif
};

static EI_IMPULSE_ERROR run_gated_cmvn_and_nn(WakeInference &storage, uint32_t base_dsp_ms, int mfcc_frame_offset) {
    ei_impulse_handle_t *handle = &ModelWakeWord::ei_default_impulse;
    const ei_impulse_t *impulse = handle->impulse;
    if (impulse->learning_blocks_size != 1 || impulse->label_count != EI_CLASSIFIER_LABEL_COUNT)
        return EI_IMPULSE_DSP_ERROR;

    auto *result = &storage.result;
    result->_raw_outputs = storage.raw;
#if EI_CLASSIFIER_RESULT_CLASSIFICATION_IS_STATICALLY_ALLOCATED == 0
    result->classification = storage.labels;
#endif
    for (size_t i = 0; i < impulse->label_count; i++)
        result->classification[i].label = impulse->categories[i];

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
    int med_peak = 0;
    for (size_t i = 0; i < count; i++) {
        int32_t v = samples[i];
        sum_sq += (int64_t)v * (int64_t)v;
    }
    if (count >= 3) {
        for (size_t i = 1; i < count - 1; i++) {
            int v0 = abs(samples[i - 1]);
            int v1 = abs(samples[i]);
            int v2 = abs(samples[i + 1]);
            int med = (v0 < v1) ? ((v1 < v2) ? v1 : ((v0 < v2) ? v2 : v0))
                                    : ((v0 < v2) ? v0 : ((v1 < v2) ? v2 : v1));
            if (med > med_peak) med_peak = med;
        }
    }
    int rms = (count > 0) ? (int)sqrt((double)sum_sq / (double)count) : 0;
    if (rms > 32767) rms = 32767;
    *out_rms = (int16_t)rms;
    *out_med_peak = med_peak > INT16_MAX ? INT16_MAX : (int16_t)med_peak;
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

    s_subframes_seen += 4;
    // A clean first view can locate a fading tail before the onset rolls out.
    const bool verify_tail = s_evidence.view_count == 1 && !s_evidence.negatives &&
                             s_evidence.context == WakeContext::Quiet &&
                             s_evidence.scores.cherry >= WakeEvidence::early_mean &&
                             s_evidence.scores.similar <= WakeEvidence::early_similarity;
    for (int sub = 0; sub < 4; sub++) {
        const int16_t *sub_ptr = &audio_chunk[sub * EI_WAKEWORD_SUBFRAME_SAMPLES];
        int16_t sub_rms = 0;
        int16_t sub_peak = 0;
        analyze_subframe_1000(sub_ptr, EI_WAKEWORD_SUBFRAME_SAMPLES, &sub_rms, &sub_peak);

        const bool vad = (sub_webrtc_mask & (1U << sub)) != 0;
        const bool trim_tail = s_voice_run.count >= WakeEvidence::min_word_span &&
                               (verify_tail || s_evidence.best_pair >= WakeEvidence::pair_mean ||
                                s_evidence.peak >= WakeEvidence::strong) &&
                               !s_evidence.negatives;
        const auto run = s_voice_run.feed(vad, sub_rms, ambient_rms, trim_tail);
        if (verify_tail && s_voice_run.trimmed >= WakeHistory::pause)
            s_evidence.require_pair = true;
        const int dst_idx = EI_WAKEWORD_HISTORY_SUBFRAMES - 4 + sub;
        s_subframes[dst_idx] = {sub_peak, run, s_voice_run.context};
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
        clear_wakeword_runtime_state();
        return false;
    }

    if (s_cont_features_written < ModelWakeWord::ei_default_impulse.impulse->nn_input_frame_size) {
        return false;
    }

    int min_valid_mfcc_offset = (s_cont_features_written >= EXT_MFCC_FEATURE_COUNT) ? 0 : EI_WAKEWORD_MAX_MFCC_OFFSET;
    int min_valid_sub_idx = (min_valid_mfcc_offset == 0) ? 0 : 4;

    // Choose the most recent eligible run. A loud previous phrase must
    // never win over a new wake or lend its scores to the next utterance.
    int ext_first = -1, ext_last = -1, cluster_voiced = 0;
    int first = -1, last = -1, voiced = 0;
    for (int k = min_valid_sub_idx; k < EI_WAKEWORD_HISTORY_SUBFRAMES; ++k) {
        if (!s_subframes[k].ongoing_run) continue;
        if (first < 0 || k - last > WakeEvidence::quiet_frames) {
            first = k;
            voiced = 0;
        }
        last = k;
        ++voiced;
        if (last >= 8 && voiced >= 4 && last - first >= 4) {
            ext_first = first;
            ext_last = last;
            cluster_voiced = voiced;
        }
    }
    if (ext_first < 0) {
        s_evidence = {};
        return false;
    }
    const int cluster_span = ext_last - ext_first + 1;
    const auto position = [](int index) {
        return s_subframes_seen - (EI_WAKEWORD_HISTORY_SUBFRAMES - 1 - index);
    };
    const unsigned pre_ongoing = s_subframes[ext_first].ongoing_run;
    const unsigned end_ongoing = s_subframes[ext_last].ongoing_run;
    const bool rejected = s_evidence.decision == WakeDecision::Rejected;
    if (s_evidence.begin_cluster(position(ext_first), position(ext_last), s_subframes[ext_first].context,
                                 pre_ongoing, end_ongoing) == WakeDecision::Rejected) {
        if (!rejected)
            ESP_LOGI(TAG, "[WAKE_REJECT] duration run=%u/%u pair=%.1f%%", pre_ongoing, end_ongoing,
                     s_evidence.best_pair * 100);
        return false;
    }

    int peak = 0;
    for (int n = ext_first; n <= ext_last; ++n) {
        if (s_subframes[n].ongoing_run && s_subframes[n].med_peak > peak)
            peak = s_subframes[n].med_peak;
    }
    const int local_floor = s_voice_run.floor.level > ambient_rms ? s_voice_run.floor.level : ambient_rms;
    const int run_span = (int)(s_evidence.cluster_end - s_evidence.cluster_start + 1);
    const unsigned tail_age = EI_WAKEWORD_HISTORY_SUBFRAMES - 1 - ext_last;
    const bool settled = WakeEvidence::ended(ext_last);
    const WakeEndpoint endpoint{
        run_span, end_ongoing, settled,
        s_voice_run.history.fading(local_floor, EI_WAKEWORD_HISTORY_SUBFRAMES - ext_first,
                                   settled && s_evidence.context == WakeContext::Quiet),
        (int)s_voice_run.history.energy_span(tail_age, run_span),
        peak < EI_WAKEWORD_MIN_RAW_PEAK
    };
    // A low raw peak is not silence if VAD tracks a sustained quiet-room
    // utterance. Keep the normal rejection for background and conversation.
    if (endpoint.low_peak && (s_evidence.context != WakeContext::Quiet ||
                              cluster_voiced < WakeEvidence::min_eval_span)) return false;
    // Wait for the endpoint before ruling out short speech. Once it has
    // settled, sliding the same word again cannot add another syllable.
    if (endpoint.settled && endpoint.energy_span < WakeEvidence::min_eval_span) {
        s_evidence.decision = WakeDecision::Rejected;
        if (s_evidence.view_count)
            ESP_LOGI(TAG, "[WAKE_REJECT] short span=%d energy_span=%d", run_span, endpoint.energy_span);
        return false;
    }
    const int64_t frame_base = (int64_t)(s_cont_features_written / EI_WAKEWORD_NUM_CEPSTRAL)
                               - EI_WAKEWORD_EXT_MFCC_FRAMES;
    const int64_t origin = ((int64_t)s_subframes_seen - EI_WAKEWORD_HISTORY_SUBFRAMES)
                           * EI_WAKEWORD_SUBFRAME_SAMPLES;
    const int selected = s_evidence.select_offset(frame_base, origin, ext_first, ext_last,
                                                  min_valid_mfcc_offset);
    const int confirm = s_evidence.confirm_offset(frame_base, selected, min_valid_mfcc_offset, endpoint);
    const int mfcc_offset = confirm >= 0 ? confirm : selected;
    const int64_t frame = frame_base + mfcc_offset;
    const int64_t start_sample = frame * WakeEvidence::stride - origin;
    int win_sub_offset = (int)((start_sample + EI_WAKEWORD_SUBFRAME_SAMPLES / 2) /
                               EI_WAKEWORD_SUBFRAME_SAMPLES);
    if (win_sub_offset < min_valid_sub_idx) win_sub_offset = min_valid_sub_idx;
    if (win_sub_offset > 4) win_sub_offset = 4;

    int cluster_first = ext_first - win_sub_offset;
    int cluster_last = ext_last - win_sub_offset;
    if (cluster_first < 0) cluster_first = 0;
    if (cluster_last >= EI_WAKEWORD_WINDOW_SUBFRAMES) cluster_last = EI_WAKEWORD_WINDOW_SUBFRAMES - 1;

    // Allow one subframe of onset uncertainty from VAD and MFCC alignment.
    const bool clipped = confirm < 0 && (pre_ongoing > 1 || win_sub_offset > ext_first + 1);
    const bool full = cluster_span >= WakeEvidence::min_eval_span && cluster_voiced >= 6;
    // A clipped endpoint can still settle evidence from the same run.
    const bool check_suffix = full && clipped && s_evidence.needs_suffix(frame, endpoint);
    const bool evaluate = full && (!clipped || check_suffix);
    if (!evaluate && s_evidence.view_count < 2 && !s_evidence.suffix_score &&
        !s_evidence.complete_score(endpoint)) {
        // Once the onset has rolled out, later slices cannot recover it.
        if (endpoint.settled && pre_ongoing > 1 && s_evidence.view_count == 1) {
            s_evidence.decision = WakeDecision::Rejected;
            ESP_LOGI(TAG, "[WAKE_REJECT] no_confirmation span=%d peak=%.1f%%",
                     run_span, s_evidence.peak * 100);
        }
        return false;
    }
    if (!evaluate && !endpoint.settled && !endpoint.faded) return false;

    // 4. Chạy CMVN + TFLite NN trên cửa sổ 1.0s đã căn tâm tối ưu
    WakeInference storage{};
    auto &result = storage.result;
    auto &scores = s_evidence.scores;
    const int delta = scores.frame < 0 ? -1 : (int)(frame - scores.frame);
    const float prior = scores.cherry;
    const bool reused = evaluate && scores.reusable(frame);
    if (evaluate && !reused) {
        if (run_gated_cmvn_and_nn(storage, dsp_ms, mfcc_offset) != EI_IMPULSE_OK) {
            ESP_LOGE(TAG, "run_gated_cmvn_and_nn failed");
            s_evidence = {};
            return false;
        }
        scores = {};
        float best = 0;
        for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; ++i) {
            const auto &c = result.classification[i];
            if (c.value > best) { best = c.value; scores.label = c.label; }
            if (!strcmp(c.label, "hey_cherry")) scores.cherry = c.value;
            else if (!strcmp(c.label, "similar")) scores.similar = c.value;
            else if (!strcmp(c.label, "unknown")) scores.unknown = c.value;
            else if (!strcmp(c.label, "noise")) scores.noise = c.value;
        }
        scores.frame = frame;
    }
    const WakeScores skipped{};
    const WakeScores &current = evaluate ? scores : skipped;
    const float hey_cherry_score = current.cherry;
    const float similar_score = current.similar;
    const float unknown_score = current.unknown;
    const float noise_score = current.noise;
    if (out_confidence) *out_confidence = hey_cherry_score;
    if (out_label) *out_label = current.label;

    const WakeWindow window{frame, hey_cherry_score, similar_score, unknown_score,
                            full, clipped};
    if (check_suffix) s_evidence.verify_suffix(window);
    const WakeDecision decision = s_evidence.observe(window, endpoint, s_subframes_seen);
    const bool accepted = decision == WakeDecision::Accepted;
    if (decision != WakeDecision::Pending || hey_cherry_score >= 0.45f ||
        similar_score >= WakeEvidence::contrary || prior >= WakeEvidence::support) {
        const char *context = s_evidence.context == WakeContext::Quiet ? "quiet" :
                              s_evidence.context == WakeContext::Noisy ? "noisy" : "conversation";
        ESP_LOGI(TAG, "[%s] cherry=%.1f%% similar=%.1f%% unknown=%.1f%% noise=%.1f%% peak=%.1f%% pair=%.1f%% "
                 "support=%.1f%% prev=%.1f%% delta_frames=%d settled=%d faded=%d full=%d clip=%d views=%d ctx=%s run=%u/%u negatives=%u "
                 "off=%d seg=[%d..%d] source=%s DSP=%ums NN=%ums",
                 accepted ? "WAKE_ACCEPT" : (decision == WakeDecision::Rejected ? "WAKE_REJECT" : "WAKE_EVAL"),
                 hey_cherry_score*100, similar_score*100, unknown_score*100, noise_score*100,
                 s_evidence.peak*100, s_evidence.best_pair*100,
                 s_evidence.close_support*100, prior*100, delta, endpoint.settled, endpoint.faded,
                 window.full, window.clipped, s_evidence.view_count, context, pre_ongoing, end_ongoing,
                 s_evidence.negatives, mfcc_offset, cluster_first, cluster_last, !evaluate ? "history" : (reused ? "cache" : (check_suffix ? "suffix" : "nn")),
                 !evaluate || reused ? (unsigned)dsp_ms : (unsigned)result.timing.dsp, (unsigned)result.timing.classification);
    }
    if (!accepted) return false;
    if (out_confidence) *out_confidence = s_evidence.close_support > s_evidence.best_pair
        ? s_evidence.close_support : s_evidence.best_pair;
    if (out_label) *out_label = "hey_cherry";
    return true;
}
