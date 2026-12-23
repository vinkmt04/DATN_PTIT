#include "include/ei_wrapper.h"
#include "model_command/model-parameters/model_metadata.h"
#include "edge-impulse-sdk/classifier/ei_run_dsp.h"
#include "model_command/model-parameters/model_variables.h"

using namespace ModelCommand;

#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static const char *TAG = "ei_command";

static const int16_t *s_raw_audio_ptr = nullptr;
static size_t s_raw_audio_len = 0;
static float s_command_gain = 2.5f;

static int get_command_audio_signal_data(size_t offset, size_t length, float *out_ptr) {
    if (!s_raw_audio_ptr) return -1;
    for (size_t i = 0; i < length; i++) {
        size_t idx = offset + i;
        if (idx < s_raw_audio_len) {
            // Chuẩn hóa khuếch đại tự động (Auto-Gain Normalization) khớp với dữ liệu huấn luyện
            float val = (float)s_raw_audio_ptr[idx] * s_command_gain;
            if (val > 30000.0f) val = 30000.0f;
            else if (val < -30000.0f) val = -30000.0f;
            out_ptr[i] = val;
        } else {
            out_ptr[i] = 0.0f; // Zero-padding ngoài biên
        }
    }
    return 0;
}

bool ei_command_init(void) {
    ESP_LOGI(TAG, "Initializing Model 2: Smart Home Command Engine (1.2s Window)...");
    run_classifier_init(&ModelCommand::ei_default_impulse);

    ESP_LOGI(TAG, "Command Engine Ready -> Project ID: %lu | Window: %lu samples (%lums) | Labels: %lu",
             (unsigned long)ModelCommand::ei_default_impulse.impulse->project_id,
             (unsigned long)ModelCommand::ei_default_impulse.impulse->raw_sample_count,
             (unsigned long)((ModelCommand::ei_default_impulse.impulse->raw_sample_count * 1000.0f) / ModelCommand::ei_default_impulse.impulse->frequency),
             (unsigned long)ModelCommand::ei_default_impulse.impulse->label_count);
    return true;
}

static bool is_valid_local_command(const char *label) {
    if (!label) return false;
    // Hệ thống thực tế chỉ giữ Đèn và Công tắc Relay 1 kênh (bỏ Quạt)
    return (strcmp(label, "bat_cong_tac") == 0 ||
            strcmp(label, "tat_cong_tac") == 0 ||
            strcmp(label, "bat_den") == 0 ||
            strcmp(label, "tat_den") == 0);
}

static constexpr int step = EI_COMMAND_CHUNK_SAMPLES;
static constexpr int win = EI_COMMAND_WINDOW_SAMPLES;
static constexpr int gap = 2 * step / 3;  // 40 ms
static constexpr int capacity = EI_COMMAND_BUFFER_SAMPLES / step;

// Keep the original 120 ms onset margin where possible. Relax only the
// silence margin, never cut into the detected speech to force a second view.
static bool window_offsets(int first, int last, int offsets[2]) {
    if (first < 0 || last < first) return false;
    int lo = (last + 1) * step - win;
    if (lo < -2400) lo = -2400;
    int hi = first * step;
    if (hi > EI_COMMAND_BUFFER_SAMPLES - win) hi = EI_COMMAND_BUFFER_SAMPLES - win;
    if (hi - lo < gap) return false;
    int preferred = first >= 2 ? (first - 2) * step : 0;
    if (preferred < lo + gap) preferred = lo + gap;
    if (hi > preferred) hi = preferred;
    int start = ((first + last + 1) * step - win - gap) / 2;
    if (start < lo) start = lo;
    if (start > hi - gap) start = hi - gap;
    offsets[0] = start;
    offsets[1] = start + gap;
    return true;
}

const char *ei_command_confirm(const ei_command_result_t pair[2], bool partial, const char **reason) {
    const int best = pair[1].command_score > pair[0].command_score ? 1 : 0;
    const auto &hi = pair[best];
    const auto &lo = pair[1 - best];
    *reason = "insufficient_consensus";
    if (!hi.command || !lo.command) return nullptr;

    // Resolve ambiguity before comparing labels so a tie cannot vote by label order.
    const float lead = fminf(hi.command_score - hi.runner_up_cmd_score,
                             lo.command_score - lo.runner_up_cmd_score);
    const float rival = (hi.runner_up_cmd_score + lo.runner_up_cmd_score) * 0.5f;
    if (lead < 0.15f || rival >= 0.20f) {
        *reason = "ambiguous_commands";
        return nullptr;
    }
    if (strcmp(hi.command, lo.command) != 0) {
        *reason = "conflict";
        return nullptr;
    }

    if (!hi.matched) return nullptr;
    // Partial views cannot borrow confidence from each other.
    constexpr float strong = 0.80f;
    if (partial) return lo.matched && lo.command_score >= strong ? hi.command : nullptr;
    const float mean = (hi.command_score + lo.command_score) * 0.5f;
    // Preserve the high-confidence path. Otherwise both views must clearly
    // separate the same command from every competing action.
    if (hi.command_score >= 0.94f && lo.command_score >= 0.35f) return hi.command;
    if (lead < 0.25f) return nullptr;
    const float background = fmaxf(lo.unknown_score, lo.noise_score);
    const bool supported = hi.command_score >= strong && mean - rival >= EI_COMMAND_THRESHOLD &&
                           background - lo.command_score <= EI_COMMAND_MARGIN_UNKNOWN;
    const bool balanced = lo.matched && lo.command_score >= 0.65f && mean >= fminf(0.78f, 0.75f + rival);
    return (supported || balanced) ? hi.command : nullptr;
}

// Second largest 60 ms median-filtered peak for loudness, true absolute
// maximum for clipping. Include the final partial frame of the shared view.
static float command_gain(const int16_t *pcm, int samples) {
    int largest = 0, robust = 0, raw = 0;
    for (int start = 0; start < samples; start += step) {
        int peak = 0;
        for (int i = start; i < start + step && i < samples; ++i) {
            const int v = abs((int)pcm[i]);
            if (v > raw) raw = v;
            if (i == 0 || i + 1 == samples) continue;
            const int a = abs((int)pcm[i-1]), b = abs((int)pcm[i+1]);
            const int low = a < b ? a : b, high = a > b ? a : b;
            const int med = v < low ? low : (v > high ? high : v);
            if (med > peak) peak = med;
        }
        if (peak > largest) { robust = largest; largest = peak; }
        else if (peak > robust) robust = peak;
    }
    float gain = robust > 150 ? fminf(16000.0f / robust, robust < 220 ? 5.0f : 10.0f) : 4.0f;
    gain = fmaxf(1.0f, gain);
    if (raw) gain = fminf(gain, 29000.0f / raw);
    ESP_LOGI(TAG, "[COMMAND AUTO-GAIN] robust=%d raw=%d gain=%.2f", robust, raw, gain);
    return gain;
}

bool ei_command_prepare(int16_t *snapshot, int chunks, const int *rms, const uint8_t *vad,
                        int ambient, ei_command_pair_t *out) {
    if (!snapshot || !rms || !vad || !out || chunks < win / step || chunks > capacity) return false;
    *out = {};
    int sorted[capacity];
    for (int k = 0; k < chunks; ++k) {
        int j = k;
        while (j && sorted[j-1] > rms[k]) { sorted[j] = sorted[j-1]; --j; }
        sorted[j] = rms[k];
    }
    const int floor = ambient > sorted[chunks/5] ? ambient : sorted[chunks/5];
    const int peak = sorted[chunks-1];
    const int relative = floor + (int)((peak - floor) * 0.16f);
    int threshold = (int)(floor * 1.55f + 14.0f);
    if (threshold < relative) threshold = relative;
    out->threshold = threshold;
    int first = -1, last = -1;
    for (int k = 0; k < chunks; ++k) {
        if (rms[k] < threshold) continue;
        if (first < 0) first = k;
        last = k;
    }
    // Only retry an impossible fit. Ignore isolated, weak, non-VAD edges
    // separated by >=180 ms of quiet. Never split a word on an internal pause.
    bool fits = window_offsets(first, last, out->offsets);
    if (!fits && first >= 0) {
        const int strong = floor * 2 + 20;
        auto isolated = [&](int k, int dir) {
            return !vad[k] && rms[k] < strong && rms[k+dir] < threshold &&
                   rms[k+2*dir] < threshold && rms[k+3*dir] < threshold;
        };
        if (last - first >= 4 && isolated(first, 1))
            do { ++first; } while (first < last && rms[first] < threshold);
        if (last - first >= 4 && isolated(last, -1))
            do { --last; } while (last > first && rms[last] < threshold);
        fits = window_offsets(first, last, out->offsets);
    }
    out->first = first;
    out->last = last;
    out->partial = !fits;
    if (!fits) {
        // Cover both ends of the detected span. If the noise floor masks
        // all boundaries, use the whole captured interval. Never read past it.
        const int tail = (last < 0 ? chunks : last + 1) * step - win;
        const int head = first < 0 ? 0 : first * step;
        out->offsets[0] = head < tail - gap ? head : tail - gap;
        out->offsets[1] = tail;
    }

    // Both views are slices of one timeline. The unused end of the private
    // snapshot leaves room to prepend up to 150 ms without a second buffer.
    const int pad = out->offsets[0] < 0 ? -out->offsets[0] : 0;
    const int stop = out->offsets[1] + win;
    const int available = chunks * step < stop ? chunks * step : stop;
    if (pad) memmove(snapshot + pad, snapshot, available * sizeof(*snapshot));
    int16_t *origin = snapshot + pad;
    int quiet = -1;
    for (int k = 0; (k+1)*step <= available; ++k) {
        if ((k < first || k > last) && rms[k] < threshold && (quiet < 0 || rms[k] < rms[quiet]))
            quiet = k;
    }
    auto background = [&](int i) -> int16_t {
        if (quiet < 0) return 0;
        int pos = i % (2 * step);
        return origin[quiet * step + (pos < step ? pos : 2 * step - 1 - pos)];
    };
    for (int i = 0; i < pad; ++i) snapshot[i] = background(i);
    for (int i = available; i < stop; ++i) origin[i] = background(i - available);
    out->audio[0] = origin + out->offsets[0];
    out->audio[1] = origin + out->offsets[1];
    out->gain = command_gain(out->audio[0], win + out->offsets[1] - out->offsets[0]);
    return true;
}

static bool classify(const int16_t *audio_buffer, float gain, ei_command_result_t *out) {
    *out = {};
    s_command_gain = gain;
    const size_t num_samples = win;
    s_raw_audio_ptr = audio_buffer;
    s_raw_audio_len = num_samples;

    signal_t signal;
    signal.total_length = EI_COMMAND_WINDOW_SAMPLES;
    signal.get_data = &get_command_audio_signal_data;

    ei_impulse_result_t result = { 0 };
    EI_IMPULSE_ERROR r = run_classifier(&ModelCommand::ei_default_impulse, 
                                        &signal, &result, false);

    s_raw_audio_ptr = nullptr;
    s_raw_audio_len = 0;

    if (r != EI_IMPULSE_OK) {
        ESP_LOGE(TAG, "run_classifier error: %d", r);
        return false;
    }

    float max_score = 0.0f;
    const char *best_label = "unknown";
    float score_bat_cong_tac = 0.0f;
    float score_bat_den = 0.0f;
    float score_noise = 0.0f;
    float score_tat_cong_tac = 0.0f;
    float score_tat_den = 0.0f;
    float score_unknown = 0.0f;

    for (size_t i = 0; i < ModelCommand::ei_default_impulse.impulse->label_count; i++) {
        float val = result.classification[i].value;
        const char *lbl = result.classification[i].label;

        if (strcmp(lbl, "bat_cong_tac") == 0) score_bat_cong_tac = val;
        else if (strcmp(lbl, "bat_den") == 0) score_bat_den = val;
        else if (strcmp(lbl, "noise") == 0) score_noise = val;
        else if (strcmp(lbl, "tat_cong_tac") == 0) score_tat_cong_tac = val;
        else if (strcmp(lbl, "tat_den") == 0) score_tat_den = val;
        else if (strcmp(lbl, "unknown") == 0) score_unknown = val;

        if (is_valid_local_command(lbl)) {
            if (val > out->command_score) {
                out->runner_up_cmd_score = out->command_score;
                out->command = lbl;
                out->command_score = val;
            } else if (val > out->runner_up_cmd_score) {
                out->runner_up_cmd_score = val;
            }
        }
        if (val > max_score) {
            max_score = val;
            best_label = lbl;
        }
    }

    out->confidence = max_score;
    out->label = best_label;
    out->unknown_score = score_unknown;
    out->noise_score = score_noise;

    ESP_LOGI(TAG, ">>> [CMD_EVAL] bat_den: %.1f%% | tat_den: %.1f%% | bat_cong_tac: %.1f%% | tat_cong_tac: %.1f%% | unknown: %.1f%% | noise: %.1f%% (DSP: %dms, NN: %dms) <<<",
             score_bat_den * 100.0f, score_tat_den * 100.0f,
             score_bat_cong_tac * 100.0f, score_tat_cong_tac * 100.0f,
             score_unknown * 100.0f, score_noise * 100.0f,
             result.timing.dsp, result.timing.classification);

    bool is_command = is_valid_local_command(best_label);
    bool meets_threshold = (max_score >= EI_COMMAND_THRESHOLD);
    bool beats_unknown = ((max_score - score_unknown) >= EI_COMMAND_MARGIN_UNKNOWN);
    bool beats_noise = ((max_score - score_noise) >= EI_COMMAND_MARGIN_UNKNOWN);

    out->matched = is_command && meets_threshold && beats_unknown && beats_noise;
    return true;
}

bool ei_command_classify_view(const ei_command_pair_t *views, int index, ei_command_result_t *out) {
    if (!views || index < 0 || index > 1 || !views->audio[index] || !out) return false;
    return classify(views->audio[index], views->gain, out);
}

bool ei_command_classify(const int16_t *audio, size_t samples, ei_command_result_t *out) {
    if (!audio || !out || samples != win) return false;
    return classify(audio, command_gain(audio, win), out);
}
