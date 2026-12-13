#pragma once
#include "esp_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Runs only on the audio task, after a rejected settled window. Never expose mic data over HTTP.
static constexpr int debug_capacity = 6 * EI_WAKEWORD_SLICE_SAMPLES;
static int16_t *debug_pcm;
static int debug_samples;
static unsigned debug_count;
static WakeWindow debug_window;
static int debug_start = -1;

static void debug_discard() {
    debug_samples = 0;
    debug_start = -1;
}

static void debug_append(const int16_t *chunk) {
    if (debug_count >= 3 || debug_start >= 0) return;
    if (!debug_pcm) {
        debug_pcm = (int16_t *)heap_caps_malloc(debug_capacity * sizeof(int16_t), MALLOC_CAP_SPIRAM);
        if (!debug_pcm) {
            ESP_LOGE(TAG, "Wake debug disabled: no PSRAM");
            debug_count = 3;
            return;
        }
        ESP_LOGW(TAG, "[WW_READY] diagnostic capture armed");
    }
    if (debug_samples == debug_capacity) {
        debug_samples -= EI_WAKEWORD_SLICE_SAMPLES;
        memmove(debug_pcm, debug_pcm + EI_WAKEWORD_SLICE_SAMPLES, debug_samples * sizeof(int16_t));
    }
    memcpy(debug_pcm + debug_samples, chunk, EI_WAKEWORD_SLICE_SAMPLES * sizeof(int16_t));
    debug_samples += EI_WAKEWORD_SLICE_SAMPLES;
}

// Freeze the first qualifying window. A later frame can still accept this utterance.
static void debug_stage(int64_t frame, uint64_t seen, const WakeWindow &w) {
    if (debug_start >= 0) return;
    if (debug_samples != debug_capacity || !debug_pcm) return;
    // Frame length 320 samples, hop 240. A 66-frame window uses 15920 samples.
    const int64_t start = frame * 240 - ((int64_t)seen * EI_WAKEWORD_SUBFRAME_SAMPLES - debug_capacity);
    if (start < 0 || start + 15920 > debug_capacity) {
        ESP_LOGE(TAG, "[WW_ALIGNMENT] start=%lld", (long long)start);
        return;
    }
    debug_start = (int)start;
    debug_window = w;
}

// Called only after the acoustic gate closes. SDK replay cannot preempt a later decision.
static bool debug_compare() {
    if (debug_start < 0) return false;
    const int start = debug_start;
    const WakeWindow &w = debug_window;
    // Up to 80 unused trailing samples may fall beyond the microphone history.
    int pad = (int)(start + 16000 - debug_capacity);
    if (pad < 0) pad = 0;
    s_raw_slice_ptr = debug_pcm + start;
    signal_t signal;
    signal.total_length = 16000;
    signal.get_data = [pad](size_t off, size_t n, float *out) {
        size_t valid = off < 16000u-pad ? 16000u-pad-off : 0;
        if (valid > n) valid = n;
        if (valid) get_wakeword_audio_signal_data(off, valid, out);
        for (size_t i = valid; i < n; ++i) out[i] = 0;
        return 0;
    };
    ei_impulse_result_t result = {};
    auto rc = run_classifier(&ModelWakeWord::ei_default_impulse, &signal, &result, false);
    s_raw_slice_ptr = nullptr;
    float sdk_cherry = -1, sdk_similar = -1;
    if (rc == EI_IMPULSE_OK) {
        for (int i = 0; i < EI_CLASSIFIER_LABEL_COUNT; ++i) {
            const auto &c = result.classification[i];
            if (!strcmp(c.label, "hey_cherry")) sdk_cherry = c.value;
            if (!strcmp(c.label, "similar")) sdk_similar = c.value;
        }
    }
    ESP_LOGW(TAG, "[WW_COMPARE] n=%u continuous=%.3f/%.3f sdk=%.3f/%.3f rc=%d",
             ++debug_count, w.cherry, w.similar, sdk_cherry, sdk_similar, (int)rc);
#if WAKE_DEBUG_EXPORT_PCM
    const auto *bytes = (const uint8_t *)debug_pcm;
    const unsigned size = debug_capacity * sizeof(int16_t);
    ESP_LOGW(TAG, "[WW_BEGIN] %u %d %08x continuous=%.4f,%.4f sdk=%.4f,%.4f rc=%d version=%d",
             debug_count, (int)start, (unsigned)esp_crc32_le(0, bytes, size),
             w.cherry, w.similar, sdk_cherry, sdk_similar, (int)rc, EI_CLASSIFIER_PROJECT_DEPLOY_VERSION);
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    constexpr unsigned block = 240;
    static_assert(size % block == 0 && block % 3 == 0);
    for (unsigned pos = 0; pos < size; pos += block) {
        char line[block / 3 * 4 + 1];
        unsigned j = 0;
        for (unsigned i = 0; i < block; i += 3) {
            const uint8_t *v = bytes + pos + i;
            unsigned x = (v[0] << 16) | (v[1] << 8) | v[2];
            for (int shift = 18; shift >= 0; shift -= 6) line[j++] = alphabet[(x >> shift) & 63];
        }
        line[j] = 0;
        ESP_LOGI(TAG, "[WW_DATA] %u %s", pos, line);
        vTaskDelay(1);
    }
    ESP_LOGW(TAG, "[WW_END] %u", debug_count);
#endif
    if (debug_count == 3) {
        free(debug_pcm);
        debug_pcm = nullptr;
    }
    return true;
}
