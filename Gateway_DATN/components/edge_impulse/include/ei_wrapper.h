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
#define EI_WAKEWORD_DUAL_SLICE_MIN         0.70f   // Sàn cho cặp 2 lát đồng đều (cả 2 lát >= 70.0%)
#define EI_WAKEWORD_ASYM_PEAK_MIN          0.85f   // Đỉnh tối thiểu cho cặp 2 lát lệch pha (1 lát >= 85.0%, lát kề >= 55.0%)
#define EI_WAKEWORD_ASYM_PARTNER_MIN       0.55f   // Sàn lát liền kề trong cặp 2 lát lệch pha (55.0%)
#define EI_WAKEWORD_AVERAGE_THRESHOLD      0.76f   // Điểm trung bình 2 lát liên tiếp >= 76.0%
#define EI_WAKEWORD_DUAL_MARGIN            0.32f   // Cách biệt tối thiểu với similar ở lát chốt (32.0%)
#define EI_WAKEWORD_AVG_SIMILAR_MAX        0.16f   // Trần trung bình similar qua 2 lát liên tiếp (16.0%)
#define EI_WAKEWORD_CURR_SIMILAR_MAX       0.20f   // Trần similar tối đa ở lát chốt Dual-Window (20.0%)
#define EI_WAKEWORD_PERSIST_SIMILAR_THRESH 0.08f   // Ngưỡng phát hiện similar neo dai dẳng ở cả 2 lát (8.0% như Hey Siri / Hey Kerry)
#define EI_WAKEWORD_PERSIST_OVERRIDE_PEAK  0.93f   // Khi similar neo dai dẳng, đòi đỉnh hey_cherry >= 93.0% mới cho qua
#define EI_WAKEWORD_AVG_UNKNOWN_MAX        0.22f   // Trần trung bình unknown qua 2 lát (tương thích tổng softmax 4 lớp khi lệch pha)
#define EI_WAKEWORD_CENTERED_CLEAN_THRESH  0.82f   // Ngưỡng 1 cửa sổ đã dứt âm & căn tâm khi similar sạch <= 10.5% (82.0%)
#define EI_WAKEWORD_CENTERED_CLEAN_SIM_MAX 0.105f  // Trần similar sạch cho cửa sổ căn tâm nhạy (10.5%, dưới sàn Hey Siri/Kerry >= 12.5%)
#define EI_WAKEWORD_SINGLE_THRESHOLD       0.88f   // Ngưỡng 1 cửa sổ đã dứt âm khi có nhiễu similar nhẹ 10.5..14% (88.0%)
#define EI_WAKEWORD_SINGLE_SIMILAR_MAX     0.14f   // Trần similar tối đa ở đơn cửa sổ (14.0%, kèm cách biệt >= 74%)
#define EI_WAKEWORD_SINGLE_UNKNOWN_MAX     0.15f   // Trần unknown tối đa ở đơn cửa sổ đã căn tâm (15.0%)
#define EI_WAKEWORD_SINGLE_SIMILAR_MARGIN  0.74f   // Cách biệt tối thiểu hey_cherry - similar ở đơn cửa sổ (74.0%)
#define EI_WAKEWORD_UTT_SIMILAR_MAX        0.35f   // Trần similar lịch sử (khi similar > hey_cherry ở nửa cuối câu đã dứt, 35.0%)
#define EI_WAKEWORD_VETO_SIMILAR_THRESH    0.50f   // Ngưỡng kích hoạt Veto Lockout khi similar >= 50%
#define EI_WAKEWORD_VETO_DURATION_MS       350     // Khóa Veto 350ms (> 1 chu kỳ 250ms để phủ hết pha trượt ra mép trái của từ đồng âm)
#define EI_WAKEWORD_MIN_RAW_PEAK           160     // Ngưỡng đỉnh biên độ thô tối thiểu của giọng nói (>= 160)

bool ei_wakeword_init(void);
void ei_wakeword_reset(void);
size_t ei_wakeword_get_slice_size(void);
bool ei_wakeword_process_slice(const int16_t *audio_chunk, size_t chunk_samples,
                               int ambient_rms, uint8_t sub_webrtc_mask,
                               float *out_confidence, const char **out_label);

// ==========================================
// 2. COMMAND CONTROL (6 Lệnh - Buffer RAM 1.5s, Căn Tâm Năng Lượng & Quét 3 Lát Cắt)
// Nhãn: bat_cong_tac, bat_den, noise, tat_cong_tac, tat_den, unknown
// ==========================================
#define EI_COMMAND_WINDOW_SAMPLES          19200   // 1.2 giây @ 16kHz (Window size của Model 2)
#define EI_COMMAND_BUFFER_SAMPLES          24000   // 1.5 giây @ 16kHz (Tổng buffer thu âm trọn gói vào RAM)
#define EI_COMMAND_SLICE2_OFFSET           4800    // Offset Lát cắt 2 (300ms @ 16kHz)
#define EI_COMMAND_THRESHOLD               0.65f   // Ngưỡng tin cậy chấp nhận lệnh cục bộ (65.0%)
#define EI_COMMAND_MARGIN_UNKNOWN          0.20f   // Cách biệt tối thiểu giữa lệnh và unknown (20.0%)

bool ei_command_init(void);
bool ei_command_classify(const int16_t *audio_buffer, size_t num_samples,
                         float *out_confidence, const char **out_label);

#ifdef __cplusplus
}
#endif
