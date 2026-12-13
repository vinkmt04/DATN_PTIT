#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Khởi tạo AI Cloud component
void ai_cloud_init(void);

// Đảm bảo kết nối WebSocket đã sẵn sàng ngầm (gọi khi phát hiện Wake Word hoặc khi có Wi-Fi)
void ai_cloud_prewarm_session(void);

// Đóng phiên WebSocket ngầm ngay lập tức (dùng khi nhận diện lệnh nội bộ thành công hoặc kết thúc lượt nói)
void ai_cloud_stop_session(void);

// Bắt đầu một phiên ghi âm người dùng (chuyển sang BUFFERING, gom âm thanh chờ quyết định Model 2)
bool ai_cloud_start_turn(void);

// Chốt chuyển từ BUFFERING sang RECORDING để truyền thực sự lên Google Live API
void ai_cloud_commit_turn(void);

// Gửi một chunk âm thanh PCM vào TX RingBuffer (Hoàn toàn bất đồng bộ, không bao giờ làm đơ luồng mic)
void ai_cloud_send_audio_chunk(const uint8_t *data, size_t size);

// Báo hiệu đã nói xong để Live API chốt câu lệnh và trả lời (fallback tự động)
void ai_cloud_end_turn(void);

// Báo hiệu chốt lượt tự động sau khi xả buffer Model 2 (giữ nguyên kiểm tra Server VAD)
void ai_cloud_end_turn_buffered_auto(void);

// Báo hiệu người dùng bấm nút gửi ngay trên màn hình (luôn chốt phản hồi)
void ai_cloud_end_turn_manual(void);

// Báo kết quả lệnh cục bộ đã khớp Model 2 nhưng thiết bị chưa ghép nối hoặc đang ngoại tuyến
// (Gửi trực tiếp ngữ cảnh tiếng Việt qua clientContent thay vì xả raw audio để tránh STT nghe nhầm)
void ai_cloud_report_unmet_local_command(const char *cmd_label, bool is_registered);

// Hủy phiên khẩn cấp khi có lỗi mạng (phát âm thanh lỗi và ngắt WebSocket)
void ai_cloud_abort(void);

// Hủy lượt khi không có lệnh hoặc đã khớp lệnh cục bộ (đóng WebSocket và trở về IDLE)
void ai_cloud_cancel_turn(void);

// Kiểm tra AI Cloud có đang bận xử lý lượt nói hoặc chờ phản hồi hay không
bool ai_cloud_is_busy(void);

// Read once after the buffered reply has finished playing.
bool ai_cloud_take_interruption(void);

// Kiểm tra AI Cloud có đang tiếp nhận luồng âm thanh mic hay không (BUFFERING hoặc RECORDING)
bool ai_cloud_is_accepting_audio(void);

// Kiểm tra kết nối Live API đã sẵn sàng hay chưa
bool ai_cloud_is_ready(void);


#ifdef __cplusplus
}
#endif
