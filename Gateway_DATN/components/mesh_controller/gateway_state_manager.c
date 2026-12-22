#include "gateway_state_manager.h"
#include "device_registry.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/timers.h"
#include "esp_memory_utils.h"
#include <string.h>
#include <math.h>

static const char *TAG = "gateway_state";

#define NVS_NS_STATE        "gw_dev_reg"
#define NVS_KEY_REG_RELAY   "reg_relay"
#define NVS_KEY_REG_DIMMER  "reg_dimmer"
#define NVS_KEY_REG_SENSOR  "reg_sensor"
#define NVS_KEY_LAST_BRI    "last_bri"
#define NVS_KEY_TOOL_VFB    "tool_vfb"
#define NVS_KEY_SPK_VOL     "spk_vol"

static gateway_device_state_t s_device_state = {
    .relay_registered = false,
    .dimmer_registered = false,
    .sensor_registered = false,
    .relay_node_online = false,
    .dimmer_node_online = false,
    .sensor_node_online = false,
    .mesh_node_count = 0,
    .dimmer_on = false,
    .dimmer_brightness = 0,
    .dimmer_last_brightness = 80,
    .relay_on = false,
    .temperature = 0.0f,
    .humidity = 0.0f,
    .sensor_valid = false,
    .tool_voice_feedback = false,
    .speaker_volume = GATEWAY_DEFAULT_SPEAKER_VOLUME,
};

static SemaphoreHandle_t s_state_mutex = NULL;

#define MAX_STATE_CALLBACKS 4
static gateway_state_change_cb_t s_change_cbs[MAX_STATE_CALLBACKS] = {0};
static uint8_t s_num_change_cbs = 0;

static void notify_state_changed(const gateway_device_state_t *state) {
    for (int i = 0; i < s_num_change_cbs; i++) {
        if (s_change_cbs[i] != NULL) {
            s_change_cbs[i](state);
        }
    }
}

static void save_last_brightness_nvs_internal(uint8_t bri) {
    if (bri == 0) return;
    nvs_handle_t h;
    if (nvs_open(NVS_NS_STATE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, NVS_KEY_LAST_BRI, bri);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void save_last_brightness_deferred(void *pvParameter1, uint32_t ulParameter2) {
    (void)ulParameter2;
    uint8_t bri = (uint8_t)(uintptr_t)pvParameter1;
    save_last_brightness_nvs_internal(bri);
}

static void save_last_brightness_nvs(uint8_t bri) {
    if (bri == 0) return;
    if (esp_ptr_external_ram(&bri)) {
        xTimerPendFunctionCall(save_last_brightness_deferred, (void *)(uintptr_t)bri, 0, pdMS_TO_TICKS(100));
    } else {
        save_last_brightness_nvs_internal(bri);
    }
}

static uint8_t load_last_brightness_nvs(void) {
    nvs_handle_t h;
    uint8_t bri = 80;
    if (nvs_open(NVS_NS_STATE, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, NVS_KEY_LAST_BRI, &bri);
        nvs_close(h);
    }
    if (bri == 0 || bri > 100) bri = 80;
    return bri;
}

static void save_tool_voice_feedback_nvs_internal(bool enabled) {
    nvs_handle_t h;
    if (nvs_open(NVS_NS_STATE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, NVS_KEY_TOOL_VFB, enabled ? 1 : 0);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void save_tool_voice_feedback_deferred(void *pvParameter1, uint32_t ulParameter2) {
    (void)ulParameter2;
    bool enabled = ((uintptr_t)pvParameter1 != 0);
    save_tool_voice_feedback_nvs_internal(enabled);
}

static void save_tool_voice_feedback_nvs(bool enabled) {
    if (esp_ptr_external_ram(&enabled)) {
        xTimerPendFunctionCall(save_tool_voice_feedback_deferred, (void *)(uintptr_t)(enabled ? 1 : 0), 0, pdMS_TO_TICKS(100));
    } else {
        save_tool_voice_feedback_nvs_internal(enabled);
    }
}

static bool load_tool_voice_feedback_nvs(void) {
    nvs_handle_t h;
    uint8_t val = 0; // Mặc định tắt (Im lặng khi thành công)
    if (nvs_open(NVS_NS_STATE, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, NVS_KEY_TOOL_VFB, &val);
        nvs_close(h);
    }
    return (val != 0);
}

static void save_speaker_volume_nvs_internal(uint8_t vol) {
    if (vol > 100) vol = 100;
    nvs_handle_t h;
    if (nvs_open(NVS_NS_STATE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, NVS_KEY_SPK_VOL, vol);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void save_speaker_volume_deferred(void *pvParameter1, uint32_t ulParameter2) {
    (void)ulParameter2;
    uint8_t vol = (uint8_t)(uintptr_t)pvParameter1;
    save_speaker_volume_nvs_internal(vol);
}

static void save_speaker_volume_nvs(uint8_t vol) {
    if (vol > 100) vol = 100;
    if (esp_ptr_external_ram(&vol)) {
        xTimerPendFunctionCall(save_speaker_volume_deferred, (void *)(uintptr_t)vol, 0, pdMS_TO_TICKS(100));
    } else {
        save_speaker_volume_nvs_internal(vol);
    }
}

static uint8_t load_speaker_volume_nvs(void) {
    nvs_handle_t h;
    uint8_t vol = GATEWAY_DEFAULT_SPEAKER_VOLUME;
    if (nvs_open(NVS_NS_STATE, NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_u8(h, NVS_KEY_SPK_VOL, &vol) != ESP_OK || vol > 100) {
            vol = GATEWAY_DEFAULT_SPEAKER_VOLUME;
        }
        nvs_close(h);
    }
    return vol;
}

void gateway_state_manager_init(void) {
    if (s_state_mutex == NULL) {
        s_state_mutex = xSemaphoreCreateMutex();
    }

    // Đọc trạng thái đã đăng ký (enrolled) trực tiếp từ Device Registry NVS
    bool reg_r = false, reg_d = false, reg_s = false;
    device_registry_get_registered(&reg_r, &reg_d, &reg_s);

    uint8_t last_bri = load_last_brightness_nvs();
    bool tool_vfb = load_tool_voice_feedback_nvs();
    uint8_t spk_vol = load_speaker_volume_nvs();

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        s_device_state.relay_registered = reg_r;
        s_device_state.dimmer_registered = reg_d;
        s_device_state.sensor_registered = reg_s;

        // Ban đầu sau khi khởi động: Các node tạm thời Offline cho đến khi mesh_monitor xác nhận
        s_device_state.relay_node_online = false;
        s_device_state.dimmer_node_online = false;
        s_device_state.sensor_node_online = false;
        s_device_state.mesh_node_count = (reg_r ? 1 : 0) + (reg_d ? 1 : 0) + (reg_s ? 1 : 0);

        s_device_state.dimmer_last_brightness = last_bri;
        s_device_state.tool_voice_feedback = tool_vfb;
        s_device_state.speaker_volume = spk_vol;
        xSemaphoreGive(s_state_mutex);
    }

    ESP_LOGI(TAG, "Gateway State Manager initialized (Registered Nodes: Relay=%d, Dimmer=%d, Sensor=%d, LastBri=%u%%, VoiceFB=%d, SpkVol=%u%%)",
             reg_r, reg_d, reg_s, last_bri, tool_vfb, spk_vol);
}

uint8_t gateway_state_get_registered_node_count(void) {
    bool reg_r = false, reg_d = false, reg_s = false;
    device_registry_get_registered(&reg_r, &reg_d, &reg_s);
    return (reg_r ? 1 : 0) + (reg_d ? 1 : 0) + (reg_s ? 1 : 0);
}

bool gateway_state_is_relay_registered(void) {
    return device_registry_is_type_registered(THREAD_DEV_RELAY);
}

bool gateway_state_is_dimmer_registered(void) {
    return device_registry_is_type_registered(THREAD_DEV_DIMMER);
}

bool gateway_state_is_sensor_registered(void) {
    return device_registry_is_type_registered(THREAD_DEV_SENSOR);
}

void gateway_state_set_device_registered(const char *dev_type, bool registered) {
    if (dev_type == NULL) return;
    bool changed = false;
    const char *reg_name = NULL;
    gateway_device_state_t copy;

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        if (strstr(dev_type, "relay") != NULL) {
            reg_name = "relay";
            if (s_device_state.relay_registered != registered) {
                s_device_state.relay_registered = registered;
                changed = true;
            }
            if (!registered) s_device_state.relay_node_online = false;
        } else if (strstr(dev_type, "dimmer") != NULL) {
            reg_name = "dimmer";
            if (s_device_state.dimmer_registered != registered) {
                s_device_state.dimmer_registered = registered;
                changed = true;
            }
            if (!registered) s_device_state.dimmer_node_online = false;
        } else if (strstr(dev_type, "sensor") != NULL) {
            reg_name = "sensor";
            if (s_device_state.sensor_registered != registered) {
                s_device_state.sensor_registered = registered;
                changed = true;
            }
            if (!registered) {
                s_device_state.sensor_node_online = false;
                s_device_state.sensor_valid = false;
            }
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    }

    if (reg_name != NULL && device_registry_is_registered(reg_name) != registered) {
        device_registry_set_registered(reg_name, registered);
    }

    if (changed) {
        ESP_LOGI(TAG, "Device registration changed: dev='%s', registered=%d", dev_type, registered);
        notify_state_changed(&copy);
    }
}

uint8_t gateway_state_get_active_node_count(void) {
    uint8_t count = 0;
    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (s_device_state.relay_node_online) count++;
        if (s_device_state.dimmer_node_online) count++;
        if (s_device_state.sensor_node_online) count++;
        xSemaphoreGive(s_state_mutex);
    }
    return count;
}

bool gateway_state_is_relay_online(void) {
    bool online = false;
    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        online = s_device_state.relay_node_online;
        xSemaphoreGive(s_state_mutex);
    }
    return online;
}

bool gateway_state_is_dimmer_online(void) {
    bool online = false;
    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        online = s_device_state.dimmer_node_online;
        xSemaphoreGive(s_state_mutex);
    }
    return online;
}

bool gateway_state_is_sensor_online(void) {
    bool online = false;
    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        online = s_device_state.sensor_node_online;
        xSemaphoreGive(s_state_mutex);
    }
    return online;
}

void gateway_state_get(gateway_device_state_t *out_state) {
    if (!out_state) return;
    if (s_state_mutex == NULL) {
        gateway_state_manager_init();
    }
    bool reg_r = false, reg_d = false, reg_s = false;
    device_registry_get_registered(&reg_r, &reg_d, &reg_s);

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        s_device_state.relay_registered = reg_r;
        s_device_state.dimmer_registered = reg_d;
        s_device_state.sensor_registered = reg_s;
        memcpy(out_state, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    } else {
        ESP_LOGW(TAG, "gateway_state_get mutex timeout");
        memset(out_state, 0, sizeof(gateway_device_state_t));
        out_state->relay_registered = reg_r;
        out_state->dimmer_registered = reg_d;
        out_state->sensor_registered = reg_s;
    }
}

void gateway_state_set_dimmer(bool on, uint8_t brightness) {
    bool changed = false;
    gateway_device_state_t copy;

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (s_device_state.dimmer_on != on || s_device_state.dimmer_brightness != brightness) {
            changed = true;
            s_device_state.dimmer_on = on;
            s_device_state.dimmer_brightness = brightness;
            if (on && brightness > 0) {
                s_device_state.dimmer_last_brightness = brightness;
                save_last_brightness_nvs(brightness);
            }
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    }

    if (changed) {
        ESP_LOGI(TAG, "Dimmer State Updated: ON=%d, Brightness=%u%% (Last=%u%%)",
                 copy.dimmer_on, copy.dimmer_brightness, copy.dimmer_last_brightness);
        notify_state_changed(&copy);
    }
}

void gateway_state_set_relay(bool on) {
    bool changed = false;
    gateway_device_state_t copy;

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (s_device_state.relay_on != on) {
            changed = true;
            s_device_state.relay_on = on;
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    }

    if (changed) {
        ESP_LOGI(TAG, "Relay State Updated: ON=%d", copy.relay_on);
        notify_state_changed(&copy);
    }
}

void gateway_state_set_sensor(float temperature, float humidity) {
    bool changed = false;
    gateway_device_state_t copy;

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        // Chỉ coi là thay đổi khi lần đầu nhận dữ liệu hoặc độ lệch nhiệt độ >= 0.2°C / độ ẩm >= 1.0%
        if (!s_device_state.sensor_valid ||
            fabsf(s_device_state.temperature - temperature) >= 0.2f ||
            fabsf(s_device_state.humidity - humidity) >= 1.0f) {
            changed = true;
            s_device_state.temperature = temperature;
            s_device_state.humidity = humidity;
            s_device_state.sensor_valid = true;
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    }

    if (changed) {
        ESP_LOGI(TAG, "Sensor DHT11 Updated: Temp=%.1f°C, Humidity=%.1f%% -> Notifying listeners (Cloud & UI)", temperature, humidity);
        notify_state_changed(&copy);
    }
}

void gateway_state_set_node_presence(bool relay_online, bool dimmer_online, bool sensor_online) {
    bool changed = false;
    gateway_device_state_t copy;
    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (s_device_state.relay_node_online != relay_online ||
            s_device_state.dimmer_node_online != dimmer_online ||
            s_device_state.sensor_node_online != sensor_online ||
            (!sensor_online && s_device_state.sensor_valid)) {
            changed = true;
            s_device_state.relay_node_online = relay_online;
            s_device_state.dimmer_node_online = dimmer_online;
            s_device_state.sensor_node_online = sensor_online;
            if (!sensor_online) {
                s_device_state.sensor_valid = false;
            }
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    }
    if (changed) {
        ESP_LOGI(TAG, "Mesh Node Presence Changed: Relay=%d, Dimmer=%d, Sensor=%d",
                 relay_online, dimmer_online, sensor_online);
        notify_state_changed(&copy);
    }
}

void gateway_state_set_single_node_online(const char *dev_type, bool online) {
    if (dev_type == NULL) return;
    bool changed = false;
    gateway_device_state_t copy;

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (strstr(dev_type, "relay") != NULL) {
            if (s_device_state.relay_node_online != online) {
                s_device_state.relay_node_online = online;
                changed = true;
            }
        } else if (strstr(dev_type, "dimmer") != NULL) {
            if (s_device_state.dimmer_node_online != online) {
                s_device_state.dimmer_node_online = online;
                changed = true;
            }
        } else if (strstr(dev_type, "sensor") != NULL) {
            if (s_device_state.sensor_node_online != online ||
                (!online && s_device_state.sensor_valid)) {
                s_device_state.sensor_node_online = online;
                if (!online) {
                    s_device_state.sensor_valid = false;
                }
                changed = true;
            }
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    }

    if (changed) {
        ESP_LOGI(TAG, "Mesh Node Presence Changed (%s=%d): Relay=%d, Dimmer=%d, Sensor=%d",
                 dev_type, online, copy.relay_node_online, copy.dimmer_node_online, copy.sensor_node_online);
        notify_state_changed(&copy);
    }
}

void gateway_state_set_mesh_count(uint8_t count) {
    bool changed = false;
    gateway_device_state_t copy;
    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (s_device_state.mesh_node_count != count) {
            changed = true;
            s_device_state.mesh_node_count = count;
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    }
    if (changed) {
        notify_state_changed(&copy);
    }
}

bool gateway_state_get_tool_voice_feedback(void) {
    bool enabled = false;
    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        enabled = s_device_state.tool_voice_feedback;
        xSemaphoreGive(s_state_mutex);
    } else {
        ESP_LOGW(TAG, "gateway_state_get_tool_voice_feedback mutex timeout");
    }
    return enabled;
}

void gateway_state_set_tool_voice_feedback(bool enabled) {
    bool changed = false;
    gateway_device_state_t copy;

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        if (s_device_state.tool_voice_feedback != enabled) {
            changed = true;
            s_device_state.tool_voice_feedback = enabled;
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    } else {
        ESP_LOGW(TAG, "gateway_state_set_tool_voice_feedback mutex timeout");
    }

    if (changed) {
        save_tool_voice_feedback_nvs(enabled);
        ESP_LOGI(TAG, "Tool Voice Feedback setting updated: %s", enabled ? "ON (No-Mute)" : "OFF (Silent)");
        notify_state_changed(&copy);
    }
}

uint8_t gateway_state_get_speaker_volume(void) {
    uint8_t vol = GATEWAY_DEFAULT_SPEAKER_VOLUME;
    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        vol = s_device_state.speaker_volume;
        xSemaphoreGive(s_state_mutex);
    } else {
        ESP_LOGW(TAG, "gateway_state_get_speaker_volume mutex timeout");
    }
    return vol;
}

void gateway_state_set_speaker_volume(uint8_t volume_pct) {
    if (volume_pct > 100) volume_pct = 100;
    bool changed = false;
    gateway_device_state_t copy;

    if (s_state_mutex && xSemaphoreTake(s_state_mutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        if (s_device_state.speaker_volume != volume_pct) {
            changed = true;
            s_device_state.speaker_volume = volume_pct;
        }
        memcpy(&copy, &s_device_state, sizeof(gateway_device_state_t));
        xSemaphoreGive(s_state_mutex);
    } else {
        ESP_LOGW(TAG, "gateway_state_set_speaker_volume mutex timeout");
    }

    if (changed) {
        save_speaker_volume_nvs(volume_pct);
        ESP_LOGI(TAG, "Speaker volume persisted: %u%%", (unsigned)volume_pct);
        notify_state_changed(&copy);
    }
}

void gateway_state_register_callback(gateway_state_change_cb_t cb) {
    if (cb == NULL) return;
    for (int i = 0; i < s_num_change_cbs; i++) {
        if (s_change_cbs[i] == cb) {
            return; // Đã đăng ký rồi
        }
    }
    if (s_num_change_cbs < MAX_STATE_CALLBACKS) {
        s_change_cbs[s_num_change_cbs++] = cb;
        ESP_LOGI(TAG, "Registered state callback subscriber #%d", s_num_change_cbs);
    } else {
        ESP_LOGW(TAG, "Max state callbacks reached (%d)", MAX_STATE_CALLBACKS);
    }
}
