#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// ==========================================
// 1. WAKE WORD (Hey Cherry - 1.25s Utterance-Centered Continuous MFCC + 20-Subframe Verifier)
// Nhãn: hey_cherry, noise, similar, unknown (4 classes)
// ==========================================
#define EI_WAKEWORD_SLICE_SAMPLES          4000    // 250ms @ 16kHz
#define EI_WAKEWORD_SUBFRAME_SAMPLES       1000    // 62.5ms @ 16kHz (4 khung phụ / lát 250ms)
#define EI_WAKEWORD_WINDOW_SUBFRAMES       16      // 16 * 62.5ms = 1000ms (Cửa sổ chuẩn 1.0s của Model 1)
#define EI_WAKEWORD_HISTORY_SUBFRAMES      20      // 20 * 62.5ms = 1250ms (Bộ đệm lịch sử chống mù pha stride 250ms)
#define EI_WAKEWORD_NUM_CEPSTRAL           16      // 16 hệ số MFCC / khung 15ms
#define EI_WAKEWORD_NN_MFCC_FRAMES         66      // 66 khung MFCC = 1000ms (66 * 16 = 1056 features)
#define EI_WAKEWORD_EXT_MFCC_FRAMES        83      // 83 khung MFCC = 1250ms (83 * 16 = 1328 features)
#define EI_WAKEWORD_MAX_MFCC_OFFSET        (EI_WAKEWORD_EXT_MFCC_FRAMES - EI_WAKEWORD_NN_MFCC_FRAMES) // 17 khung (~255ms)
#define EI_WAKEWORD_MIN_RAW_PEAK           160     // Ngưỡng đỉnh biên độ thô tối thiểu của giọng nói (>= 160)

bool ei_wakeword_init(void);
void ei_wakeword_reset(void);
// Call once per 1000-sample subframe, in capture order, before process_slice.
int ei_wakeword_vad_gain(int rms);
size_t ei_wakeword_get_slice_size(void);
bool ei_wakeword_process_slice(const int16_t *audio_chunk, size_t chunk_samples,
                               int ambient_rms, uint8_t sub_webrtc_mask,
                               float *out_confidence, const char **out_label);

// ==========================================
// 2. COMMAND CONTROL (4 lệnh, 2 nhãn nền, 2 cửa sổ 1,2 giây)
// Nhãn: bat_cong_tac, bat_den, noise, tat_cong_tac, tat_den, unknown
// ==========================================
#define EI_COMMAND_WINDOW_SAMPLES          19200   // 1.2 giây @ 16kHz (Window size của Model 2)
#define EI_COMMAND_BUFFER_SAMPLES          24000   // 1.5 giây @ 16kHz (25 chunks * 60ms, chốt nhanh không treo theo phòng ồn)
#define EI_COMMAND_CHUNK_SAMPLES           960     // 60 ms @ 16 kHz
#define EI_COMMAND_THRESHOLD               0.55f
#define EI_COMMAND_MARGIN_UNKNOWN          0.18f   // Cách biệt cơ sở so với unknown/noise

bool ei_command_init(void);
typedef struct {
    const char *label;
    float confidence;
    // Strongest device command, even when unknown/noise wins.
    const char *command;
    float command_score;
    float runner_up_cmd_score;
    float unknown_score;
    float noise_score;
    bool matched;
} ei_command_result_t;

// Returns false only for invalid input or inference failure.
bool ei_command_classify(const int16_t *audio_buffer, size_t num_samples, ei_command_result_t *out);

// Prepare two overlapping views in a private EI_COMMAND_BUFFER_SAMPLES snapshot.
// The pointers are valid until the worker releases this snapshot.
typedef struct {
    const int16_t *audio[2];
    int offsets[2];
    int first, last, threshold;
    bool partial;  // Only the union of both windows is guaranteed to cover the command.
    float gain;
} ei_command_pair_t;
bool ei_command_prepare(int16_t *snapshot, int chunks, const int *rms, const uint8_t *vad,
                        int ambient, ei_command_pair_t *out);
bool ei_command_classify_view(const ei_command_pair_t *views, int index, ei_command_result_t *out);
// Both results must be valid. On rejection, *reason names the cause.
const char *ei_command_confirm(const ei_command_result_t pair[2], bool partial, const char **reason);

#ifdef __cplusplus
}
#endif
