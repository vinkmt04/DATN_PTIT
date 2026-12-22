#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AUDIO_HAL_DEFAULT_VOLUME_PCT 80

// Khởi tạo I2S cho cả Microphone và Speaker
void audio_hal_init(void);

// Đặt / lấy mức âm lượng loa phần mềm (0..100%, trong đó 100% tương ứng khuếch đại số x2.5)
void audio_hal_set_volume(uint8_t volume_pct);
uint8_t audio_hal_get_volume(void);

// Đọc dữ liệu từ Microphone (blocking)
// Trả về số byte thực tế đã đọc
size_t audio_hal_record_chunk(int16_t *buffer, size_t buffer_size_bytes);

// Phát dữ liệu ra Speaker (blocking)
// Trả về số byte thực tế đã phát
size_t audio_hal_play_chunk(const uint8_t *buffer, size_t buffer_size_bytes);

// Kích hoạt chế độ Jitter Buffering khi bắt đầu một câu trả lời mới
void audio_hal_start_buffering(void);

// Báo trạng thái lượt nói của Cloud Model (true: AI đang nói, false: AI đã nói xong)
void audio_hal_set_turn_active(bool active);

// Phát âm thanh báo thức (wake sound) từ flash
void audio_hal_play_wake_sound(void);

// Kiểm tra đã đến thời điểm bắt đầu thu âm hay chưa (100ms trước khi chuông Ding kết thúc)
bool audio_hal_is_wake_recording_ready(void);

// Ép thoát trạng thái buffering nếu có sự cố
void audio_hal_force_start_playing(void);

// Phát tiếng báo lỗi (lỗi mạng, timeout)
void audio_hal_play_error_sound(void);

// Dừng phát âm thanh ngay lập tức và xả sạch bộ đệm (Dùng cho Barge-In ngắt lời)
void audio_hal_stop_playback(void);

// Xả sạch bộ đệm phát TX đồng bộ an toàn
void audio_hal_flush_tx(void);
// Wait only for a pending flush, without discarding any additional PCM.
bool audio_hal_wait_tx_flush(void);

// Xả sạch bộ đệm thu RX DMA để loại bỏ âm thanh cũ/tiếng dội tích tụ
void audio_hal_flush_rx(void);

// Reset trigger VAD chuẩn Espressif về trạng thái Silence
void audio_vad_reset_trigger(void);

// Kiểm tra loa có đang phát âm thanh hay không (Dùng cho Echo Guard chống loa dội vào mic)
bool audio_hal_is_playing(void);

// Áp dụng bộ lọc Biquad High-Pass Filter bậc 2 (~180Hz) để triệt tiêu DC offset & tiếng ù quạt/rung chấn
void audio_hal_apply_dc_filter(int16_t *buffer, size_t num_samples);

// Reset trạng thái bộ lọc DC (Biquad Filter state w1, w2) để tránh sốc biên độ khi ngắt/chuyển trạng thái
void audio_hal_reset_dc_filter(void);

// Kiểm tra raw WebRTC VAD Mode 3 cho một chunk âm thanh 16kHz (chia khung 30ms = 480 mẫu)
bool audio_vad_raw_webrtc_chunk(const int16_t *buffer, size_t num_samples);

// Kiểm tra WebRTC VAD tức thời không giữ trễ trigger (dùng cho từng khung phụ 62.5ms của Wake Word, chống kẹt VAD:1)
bool audio_vad_instant_webrtc_chunk(const int16_t *buffer, size_t num_samples);
bool audio_vad_instant_with_gain(const int16_t *buffer, size_t num_samples, int gain);

// Tính toán cường độ âm thanh (RMS) của một chunk
int audio_vad_get_rms(const int16_t *buffer, size_t num_samples);

// Thuật toán Thích Ứng Bất Đối Xứng (Asymmetric Ambient Noise Tracker) cập nhật mức nhiễu nền môi trường
void audio_dsp_update_ambient_noise(int current_rms);

// Lấy mức nhiễu nền môi trường ước lượng hiện tại (RMS)
int audio_dsp_get_ambient_noise(void);

#ifdef __cplusplus
}
#endif
