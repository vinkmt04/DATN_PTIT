#include "mesh_controller.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "thread_gateway.h"
#include "thread_commissioner.h"
#include "device_registry.h"
#include "sensor_client.h"
#include "sys_core.h"

static const char *TAG = "mesh_controller";

// Bộ đệm bảo vệ chống nhảy trạng thái (In-flight command guard):
// Bỏ qua các bản tin heartbeat phản ánh trạng thái cũ đến trong vòng 3.6s sau khi Gateway vừa gửi lệnh điều khiển
static int64_t s_relay_cmd_in_flight_until_ms = 0;
static bool    s_relay_target_state = false;
static bool    s_relay_has_prev = false;
static bool    s_relay_prev_state = false;
static int     s_relay_fail_count = 0;

static int64_t s_dimmer_cmd_in_flight_until_ms = 0;
static uint8_t s_dimmer_target_bri = 0;
static bool    s_dimmer_has_prev = false;
static bool    s_dimmer_prev_on = false;
static uint8_t s_dimmer_prev_bri = 0;
static int     s_dimmer_fail_count = 0;

// Callback nhận dữ liệu DHT11 từ sensor_client (Thread CoAP)
static void on_thread_sensor_snapshot(const sensor_client_data_t *data) {
    if (!data) return;

    if (data->has_valid_sample && (data->state == SENSOR_STATE_GOOD)) {
        device_registry_record_activity("sensor");
        if (gateway_state_is_sensor_registered()) {
            gateway_state_set_sensor(data->temperature_c, data->humidity_pct);
            gateway_state_set_single_node_online("sensor", true);
        }
        ESP_LOGI(TAG, "Sensor DHT11 updated from Thread Mesh: Temp=%.1f C, Hum=%.1f %%",
                 data->temperature_c, data->humidity_pct);
    } else if (data->state == SENSOR_STATE_TIMEOUT || data->state == SENSOR_STATE_RESP_ERROR) {
        if (gateway_state_is_sensor_registered()) {
            // Chi danh dau Offline neu SRP & Registry cung xac nhan Sensor khong con online (khong co hb trong 70s)
            if (!thread_gateway_is_sensor_online()) {
                gateway_state_set_single_node_online("sensor", false);
                ESP_LOGW(TAG, "Sensor node unreachable or timed out");
            }
        }
    }
}

// Callback nhận phản hồi từ actuator_client (Thread CoAP ACK / Response)
static void on_thread_actuator_event(actuator_device_t device, actuator_status_t status, int confirmed_value) {
    if (status == ACTUATOR_CONFIRMED) {
        if (device == ACTUATOR_RELAY) {
            s_relay_fail_count = 0;
            s_relay_has_prev = false;
            bool on = (confirmed_value == 1);
            s_relay_cmd_in_flight_until_ms = 0; // Đã nhận xác nhận từ node, kết thúc guard
            device_registry_record_activity("relay");
            if (gateway_state_is_relay_registered()) {
                gateway_state_set_relay(on);
                gateway_state_set_single_node_online("relay", true);
            }
            ESP_LOGI(TAG, "Relay state confirmed from Thread Mesh: %s", on ? "ON" : "OFF");
        } else if (device == ACTUATOR_DIMMER) {
            s_dimmer_fail_count = 0;
            s_dimmer_has_prev = false;
            bool on = (confirmed_value > 0);
            s_dimmer_cmd_in_flight_until_ms = 0; // Đã nhận xác nhận từ node, kết thúc guard
            device_registry_record_activity("dimmer");
            if (gateway_state_is_dimmer_registered()) {
                gateway_state_set_dimmer(on, (uint8_t)confirmed_value);
                gateway_state_set_single_node_online("dimmer", true);
            }
            ESP_LOGI(TAG, "Dimmer brightness confirmed from Thread Mesh: %d%%", confirmed_value);
        }
        return;
    }

    // Xử lý khi Gặp lỗi hoặc Hết thời gian chờ (TIMEOUT / ERROR)
    ESP_LOGW(TAG, "Actuator event error/timeout: dev=%d status=%d", (int)device, (int)status);

    if (device == ACTUATOR_RELAY) {
        s_relay_cmd_in_flight_until_ms = 0;
        s_relay_fail_count++;
        // Rollback lại trạng thái đã xác nhận gần nhất (hoặc trạng thái trước lệnh lạc quan)
        actuator_snapshot_t snap;
        if (actuator_get_snapshot(ACTUATOR_RELAY, &snap) == ESP_OK && snap.has_confirmed_value) {
            gateway_state_set_relay(snap.confirmed_value != 0);
            ESP_LOGW(TAG, "Relay command failed -> Rolled back state to %s", snap.confirmed_value ? "ON" : "OFF");
        } else if (s_relay_has_prev) {
            gateway_state_set_relay(s_relay_prev_state);
            ESP_LOGW(TAG, "Relay command failed (no snapshot) -> Rolled back state to %s", s_relay_prev_state ? "ON" : "OFF");
        }
        s_relay_has_prev = false;
        if (s_relay_fail_count >= 1) {
            ESP_LOGW(TAG, "Relay command TIMEOUT -> Marking OFFLINE immediately");
            device_registry_mark_type_offline(THREAD_DEV_RELAY);
            gateway_state_set_single_node_online("relay", false);
        }
    } else if (device == ACTUATOR_DIMMER) {
        s_dimmer_cmd_in_flight_until_ms = 0;
        s_dimmer_fail_count++;
        // Rollback lại giá trị đã xác nhận gần nhất (hoặc trạng thái trước lệnh lạc quan)
        actuator_snapshot_t snap;
        if (actuator_get_snapshot(ACTUATOR_DIMMER, &snap) == ESP_OK && snap.has_confirmed_value) {
            gateway_state_set_dimmer(snap.confirmed_value > 0, (uint8_t)snap.confirmed_value);
            ESP_LOGW(TAG, "Dimmer command failed -> Rolled back state to %d%%", snap.confirmed_value);
        } else if (s_dimmer_has_prev) {
            gateway_state_set_dimmer(s_dimmer_prev_on, s_dimmer_prev_bri);
            ESP_LOGW(TAG, "Dimmer command failed (no snapshot) -> Rolled back state to %s (%u%%)",
                     s_dimmer_prev_on ? "ON" : "OFF", s_dimmer_prev_bri);
        }
        s_dimmer_has_prev = false;
        if (s_dimmer_fail_count >= 1) {
            ESP_LOGW(TAG, "Dimmer command TIMEOUT -> Marking OFFLINE immediately");
            device_registry_mark_type_offline(THREAD_DEV_DIMMER);
            gateway_state_set_single_node_online("dimmer", false);
        }
    }
}

// Callback nhận bản tin báo cáo trạng thái tự động từ các Node (Heartbeat và State Report)
static void on_thread_report(const char *payload) {
    if (!payload) return;
    if (strcmp(payload, "relay:leave") == 0 || strcmp(payload, "dimmer:leave") == 0 ||
        strcmp(payload, "sensor:leave") == 0) {
        const char *type = (payload[0] == 'r') ? "relay" :
                           (payload[0] == 'd') ? "dimmer" : "sensor";
        gateway_state_set_device_registered(type, false);
        gateway_state_set_single_node_online(type, false);
        gateway_state_set_mesh_count(gateway_state_get_active_node_count());
        return;
    }
    int64_t now_ms = esp_timer_get_time() / 1000;

    if (strncmp(payload, "relay:", 6) == 0) {
        bool on = (payload[6] == '1' || strcasecmp(payload + 6, "ON") == 0);

        if (gateway_state_is_relay_registered()) {
            device_registry_record_activity("relay");
            s_relay_fail_count = 0;
            gateway_state_set_single_node_online("relay", true);

            // Nếu vừa gửi lệnh điều khiển mà bản tin heartbeat cũ đang bay trên mạng mang giá trị đối nghịch:
            if (now_ms < s_relay_cmd_in_flight_until_ms && on != s_relay_target_state) {
                ESP_LOGD(TAG, "Bỏ qua bản tin relay cũ đang bay (reported=%d, target=%d)", on, s_relay_target_state);
            } else {
                s_relay_cmd_in_flight_until_ms = 0;
                gateway_state_set_relay(on);
                ESP_LOGD(TAG, "Node Relay reported state: %s", on ? "ON" : "OFF");
            }
        }
    } else if (strncmp(payload, "dimmer:", 7) == 0) {
        int bri = atoi(payload + 7);
        if (bri < 0) bri = 0;
        if (bri > 100) bri = 100;

        if (gateway_state_is_dimmer_registered()) {
            device_registry_record_activity("dimmer");
            s_dimmer_fail_count = 0;
            gateway_state_set_single_node_online("dimmer", true);

            // Nếu vừa kéo slider hoặc bật tắt đèn mà heartbeat cũ gửi giá trị khác:
            if (now_ms < s_dimmer_cmd_in_flight_until_ms && abs(bri - (int)s_dimmer_target_bri) > 5) {
                ESP_LOGD(TAG, "Bỏ qua bản tin dimmer cũ đang bay (reported=%d, target=%d)", bri, s_dimmer_target_bri);
            } else {
                s_dimmer_cmd_in_flight_until_ms = 0;
                gateway_state_set_dimmer(bri > 0, (uint8_t)bri);
                ESP_LOGD(TAG, "Node Dimmer reported state: %d%%", bri);
            }
        }
    } else if (strcmp(payload, "sensor:hb") == 0 || strcmp(payload, "sensor") == 0) {
        ESP_LOGD(TAG, "Node Sensor heartbeat received");
        if (gateway_state_is_sensor_registered()) {
            device_registry_record_activity("sensor");
            sensor_client_notify_report_rx(0.0f, 0.0f, false);
            gateway_state_set_single_node_online("sensor", true);
        }
    } else if (strncmp(payload, "sensor:data:", 12) == 0 || strncmp(payload, "temp:", 5) == 0) {
        float temp = 0.0f, hum = 0.0f;
        const char *data_str = (strncmp(payload, "sensor:data:", 12) == 0) ? payload + 12 : payload;
        if (sscanf(data_str, "%f,%f", &temp, &hum) == 2 ||
            sscanf(data_str, "temp:%f,hum:%f", &temp, &hum) == 2) {
            ESP_LOGI(TAG, "Node Sensor DHT11 Report received: Temp=%.1f°C, Hum=%.1f%% -> Syncing State & Telemetry", temp, hum);
            if (gateway_state_is_sensor_registered()) {
                device_registry_record_activity("sensor");
                sensor_client_notify_report_rx(temp, hum, true);
                gateway_state_set_sensor(temp, hum);
                gateway_state_set_single_node_online("sensor", true);
            }
        }
    }
}

// Task định kỳ giám sát sự hiện diện của các Node Thread Mesh qua SRP Server & Health Check
static void mesh_monitor_task(void *pvParameters) {
    ESP_LOGI(TAG, "Thread Mesh Presence Monitor Task started.");

    bool was_attached = false;
    int64_t last_relay_probe_ms = 0;
    int64_t last_dimmer_probe_ms = 0;
    int64_t last_sensor_probe_ms = 0;
    uint8_t relay_boot_probes = 0;
    uint8_t dimmer_boot_probes = 0;
    uint8_t sensor_boot_probes = 0;

    vTaskDelay(pdMS_TO_TICKS(1000));

    while (1) {
        bool attached = thread_gateway_is_attached();
        int64_t now_ms = esp_timer_get_time() / 1000;

        if (attached && !was_attached) {
            ESP_LOGI(TAG, ">>> Thread Host ATTACHED -> Scheduling immediate Proactive Probe for registered nodes <<<");
            relay_boot_probes = 0;
            dimmer_boot_probes = 0;
            sensor_boot_probes = 0;
            last_relay_probe_ms = 0;
            last_dimmer_probe_ms = 0;
            last_sensor_probe_ms = 0;
        }
        was_attached = attached;

        bool relay_on  = thread_gateway_is_relay_online();
        bool dimmer_on = thread_gateway_is_dimmer_online();
        bool sensor_on = thread_gateway_is_sensor_online();
        uint8_t count  = thread_gateway_get_node_count();

        gateway_state_set_node_presence(relay_on, dimmer_on, sensor_on);
        gateway_state_set_mesh_count(count);

        // Chủ động đồng bộ trạng thái ngay khi Gateway đã attach vào mạng Thread (tối đa 2 lần cách nhau 8s nếu node chưa kịp phản hồi),
        // tránh bắn trượt ở mốc 1.5s khi Host còn detached khiến Relay phải đợi hết chu kỳ heartbeat 30s!
        if (attached && !thread_commissioner_is_scanning() && !thread_commissioner_is_pairing_active()) {
            if (gateway_state_is_relay_registered() && !relay_on &&
                relay_boot_probes < 2 && (now_ms - last_relay_probe_ms >= 8000)) {
                relay_boot_probes++;
                last_relay_probe_ms = now_ms;
                ESP_LOGI(TAG, ">>> Proactive Probe (%u/2): Relay registered & not synced -> Sending CoAP GET /relay <<<",
                         (unsigned)relay_boot_probes);
                actuator_read_relay();
            }
            if (gateway_state_is_dimmer_registered() && !dimmer_on &&
                dimmer_boot_probes < 2 && (now_ms - last_dimmer_probe_ms >= 8000)) {
                dimmer_boot_probes++;
                last_dimmer_probe_ms = now_ms;
                ESP_LOGI(TAG, ">>> Proactive Probe (%u/2): Dimmer registered & not synced -> Sending CoAP GET /light <<<",
                         (unsigned)dimmer_boot_probes);
                actuator_read_brightness();
            }
            if (gateway_state_is_sensor_registered() && !sensor_on &&
                sensor_boot_probes < 2 && (now_ms - last_sensor_probe_ms >= 8000)) {
                sensor_boot_probes++;
                last_sensor_probe_ms = now_ms;
                ESP_LOGI(TAG, ">>> Proactive Probe (%u/2): Sensor registered & not synced -> Polling DHT11 telemetry <<<",
                         (unsigned)sensor_boot_probes);
                sensor_client_poll_now();
            }
        }

        static uint32_t s_mem_log_cycle = 0;
        if (++s_mem_log_cycle >= 30) { // Mỗi 60 giây in audit bộ nhớ
            s_mem_log_cycle = 0;
            sys_core_print_memory_stats("RUNTIME_HEALTH");
        }

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void mesh_controller_init(void) {
    ESP_LOGI(TAG, "Initializing Mesh Controller (OpenThread Host on ESP32-S3)...");

    // 1. Khởi tạo OpenThread Border Router Host stack (Spinel UART TX:18 RX:14 @ 460800bps tới H2 RCP)
    esp_err_t ret = thread_gateway_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "thread_gateway_init failed: %d", ret);
        return;
    }

    // 3. Đăng ký callback nhận dữ liệu cảm biến và thiết bị chấp hành
    thread_gateway_set_sensor_callback(on_thread_sensor_snapshot);
    thread_gateway_set_actuator_callback(on_thread_actuator_event);
    thread_gateway_set_report_callback(on_thread_report);

    // 4. Tạo Task giám sát định kỳ sự hiện diện của các node trong Mesh (Stack trong PSRAM để tiết kiệm DRAM)
    xTaskCreatePinnedToCoreWithCaps(mesh_monitor_task, "mesh_mon_task", 4096, NULL, 3, NULL, 0, MALLOC_CAP_SPIRAM);

    ESP_LOGI(TAG, "Mesh Controller initialized successfully!");
}

void mesh_controller_send_command(const char *cmd_str) {
    if (cmd_str == NULL) return;

    char clean_cmd[128];
    const char *src = cmd_str;

    // Loại bỏ dấu ngoặc nhọn nếu có: <CMD:...> -> CMD:...
    if (src[0] == '<') src++;
    size_t len = strlen(src);
    if (len > 0 && src[len - 1] == '>') {
        len--;
    }
    if (len >= sizeof(clean_cmd)) len = sizeof(clean_cmd) - 1;
    memcpy(clean_cmd, src, len);
    clean_cmd[len] = '\0';

    ESP_LOGI(TAG, "Processing command from Voice/UI/Cloud: '%s'", clean_cmd);

    if (strcmp(clean_cmd, "CMD:LIGHT:ON") == 0 || strcmp(clean_cmd, "CMD:DIMMER:ON") == 0) {
        gateway_device_state_t st;
        gateway_state_get(&st);
        uint8_t target_bright = st.dimmer_last_brightness > 0 ? st.dimmer_last_brightness : 80;
        mesh_controller_set_dimmer(true, target_bright);
    } else if (strcmp(clean_cmd, "CMD:LIGHT:OFF") == 0 || strcmp(clean_cmd, "CMD:DIMMER:OFF") == 0) {
        mesh_controller_set_dimmer(false, 0);
    } else if (strncmp(clean_cmd, "CMD:DIMMER:SET:", 15) == 0) {
        int val = atoi(clean_cmd + 15);
        if (val < 0) val = 0;
        if (val > 100) val = 100;
        mesh_controller_set_dimmer(val > 0, (uint8_t)val);
    } else if (strcmp(clean_cmd, "CMD:SWITCH:ON") == 0 || strcmp(clean_cmd, "CMD:RELAY:ON") == 0) {
        mesh_controller_set_relay(true);
    } else if (strcmp(clean_cmd, "CMD:SWITCH:OFF") == 0 || strcmp(clean_cmd, "CMD:RELAY:OFF") == 0) {
        mesh_controller_set_relay(false);
    } else {
        ESP_LOGW(TAG, "Unrecognized mesh command: %s", clean_cmd);
    }
}

void mesh_controller_set_dimmer(bool on, uint8_t brightness) {
    if (!gateway_state_is_dimmer_registered()) {
        ESP_LOGW(TAG, "Cannot control Dimmer: not registered in NVS");
        return;
    }
    gateway_device_state_t st;
    gateway_state_get(&st);
    s_dimmer_prev_on = st.dimmer_on;
    s_dimmer_prev_bri = st.dimmer_brightness;
    s_dimmer_has_prev = true;

    int64_t now_ms = esp_timer_get_time() / 1000;
    if (on) {
        if (brightness == 0) {
            brightness = st.dimmer_last_brightness > 0 ? st.dimmer_last_brightness : 80;
        }
        s_dimmer_cmd_in_flight_until_ms = now_ms + 3600;
        s_dimmer_target_bri = brightness;
        gateway_state_set_dimmer(true, brightness);
        thread_gateway_set_dimmer(brightness);
    } else {
        s_dimmer_cmd_in_flight_until_ms = now_ms + 3600;
        s_dimmer_target_bri = 0;
        gateway_state_set_dimmer(false, 0);
        thread_gateway_set_dimmer(0);
    }
}

void mesh_controller_set_relay(bool on) {
    if (!gateway_state_is_relay_registered()) {
        ESP_LOGW(TAG, "Cannot control Relay: not registered in NVS");
        return;
    }
    gateway_device_state_t st;
    gateway_state_get(&st);
    s_relay_prev_state = st.relay_on;
    s_relay_has_prev = true;

    int64_t now_ms = esp_timer_get_time() / 1000;
    s_relay_cmd_in_flight_until_ms = now_ms + 3600;
    s_relay_target_state = on;
    gateway_state_set_relay(on);
    thread_gateway_set_relay(on);
}
