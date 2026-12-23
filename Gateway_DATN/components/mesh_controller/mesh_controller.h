#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "gateway_state_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

// Khởi tạo OpenThread Host & các luồng giám sát Thread Mesh (ESP32-H2 RCP qua Spinel UART)
void mesh_controller_init(void);

// Gửi một chuỗi lệnh điều khiển chung (VD: "CMD:DIMMER:ON", "<CMD:DIMMER:SET:70>", "CMD:RELAY:ON")
void mesh_controller_send_command(const char *cmd_str);

// Điều khiển Đèn Dimmer có chỉ định độ sáng (0 - 100%)
void mesh_controller_set_dimmer(bool on, uint8_t brightness);

// Điều khiển Công tắc Relay 1 kênh (Bật / Tắt)
void mesh_controller_set_relay(bool on);

// Callback báo kết quả xác nhận CoAP thực từ Node (confirmed=true: ACK, false: timeout/error)
typedef void (*mesh_actuator_result_cb_t)(bool is_dimmer, bool confirmed);
void mesh_controller_set_actuator_result_callback(mesh_actuator_result_cb_t cb);

#ifdef __cplusplus
}
#endif
