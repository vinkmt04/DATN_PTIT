/*
 * SENSOR CLIENT MODULE - thread_gateway
 *
 * Tiếp nhận và xử lý dữ liệu đo lường DHT11 từ Sensor Node qua Thread Mesh.
 * Hỗ trợ lưu trữ Snapshot an toàn và gửi CoAP GET dự phòng khi không nhận được Push Report.
 */

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "thread_gateway.h"

#include "openthread/coap.h"
#include "openthread/ip6.h"
#include "openthread/message.h"
#include "openthread/thread.h"

#include "cJSON.h"
#include "sensor_client.h"
#include "device_registry.h"

#define TAG                 "SENSOR_CLIENT"
#define SENSOR_URI          "sensor"
#define SENSOR_WATCHDOG_MS  20000  // Gửi CoAP GET nếu quá 20s không nhận được bản tin push từ sensor
#define SENSOR_PAYLOAD_MAX  512
#define SENSOR_NODE_ID      "sensor-01"

typedef enum {
    SENSOR_EVENT_RESPONSE,
    SENSOR_EVENT_TIMEOUT,
    SENSOR_EVENT_ERROR,
} sensor_event_type_t;

typedef struct {
    sensor_event_type_t type;
    otCoapCode          code;
    otError             error;
    int64_t             rx_time_ms;
    bool                has_peer_addr;
    otIp6Address        peer_addr;
    uint16_t            payload_len;
    char                payload[SENSOR_PAYLOAD_MAX];
} sensor_event_t;

static QueueHandle_t     s_sensor_queue = NULL;
static QueueHandle_t     s_snapshot_queue = NULL;
static SemaphoreHandle_t s_sensor_mutex = NULL;
static volatile int64_t  s_next_retry_after_ms = 0;
static sensor_callback_t s_sensor_callback = NULL;

static sensor_client_data_t s_sensor_data = {
    .has_valid_sample = false,
    .temperature_c    = 0.0f,
    .humidity_pct     = 0.0f,
    .sample_seq       = 0,
    .age_ms           = 0,
    .last_rx_time_ms  = 0,
    .last_read_ok     = false,
    .stale            = false,
    .state            = SENSOR_STATE_NO_DATA,
};

void sensor_client_set_callback(sensor_callback_t cb)
{
    s_sensor_callback = cb;
}
static void sensor_publish_event(const sensor_event_t *event)
{
    if (s_sensor_queue != NULL) {
        xQueueOverwrite(s_sensor_queue, event);
    }
}

static void sensor_response_handler(void *context,
                                    otMessage *message,
                                    const otMessageInfo *message_info,
                                    otError result)
{
    (void)context;

    sensor_event_t event;
    memset(&event, 0, sizeof(event));
    event.rx_time_ms = esp_timer_get_time() / 1000;
    event.error = result;

    if (result != OT_ERROR_NONE) {
        event.type = (result == OT_ERROR_RESPONSE_TIMEOUT) ? SENSOR_EVENT_TIMEOUT : SENSOR_EVENT_ERROR;
        sensor_publish_event(&event);
        return;
    }

    if (message == NULL) {
        event.type = SENSOR_EVENT_ERROR;
        event.error = OT_ERROR_FAILED;
        sensor_publish_event(&event);
        return;
    }

    event.type = SENSOR_EVENT_RESPONSE;
    event.code = otCoapMessageGetCode(message);
    if (message_info != NULL) {
        event.peer_addr = message_info->mPeerAddr;
        event.has_peer_addr = true;
    }

    uint16_t offset = otMessageGetOffset(message);
    uint16_t total = otMessageGetLength(message);
    if (offset <= total) {
        uint16_t length = total - offset;
        if (length < sizeof(event.payload)) {
            uint16_t bytes_read = 0;
            if (length > 0) {
                bytes_read = otMessageRead(message, offset, event.payload, length);
            }
            if (bytes_read == length) {
                event.payload[length] = '\0';
                event.payload_len = length;
            }
        }
    }

    sensor_publish_event(&event);
}

static otError sensor_send_get_locked(otInstance *instance)
{
    otMessageInfo message_info = {0};
    if (device_registry_find_sensor_locked(instance, &message_info.mPeerAddr, &message_info.mPeerPort) != ESP_OK) {
        return OT_ERROR_NOT_FOUND;
    }

    otMessage *message = otCoapNewMessage(instance, NULL);
    if (message == NULL) {
        return OT_ERROR_NO_BUFS;
    }

    otCoapMessageInit(message, OT_COAP_TYPE_CONFIRMABLE, OT_COAP_CODE_GET);
    otCoapMessageGenerateToken(message, OT_COAP_DEFAULT_TOKEN_LENGTH);

    otError err = otCoapMessageAppendUriPathOptions(message, SENSOR_URI);
    if (err != OT_ERROR_NONE) {
        otMessageFree(message);
        return err;
    }

    err = otCoapSendRequest(instance, message, &message_info, sensor_response_handler, NULL);
    if (err != OT_ERROR_NONE) {
        otMessageFree(message);
    }
    return err;
}

static void sensor_process_response(const sensor_event_t *event)
{
    if (event->type == SENSOR_EVENT_TIMEOUT) {
        sensor_client_data_t snap = {0};
        if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
            s_sensor_data.state = SENSOR_STATE_TIMEOUT;
            snap = s_sensor_data;
            xSemaphoreGive(s_sensor_mutex);
        }
        ESP_LOGW(TAG, "SENSOR_TIMEOUT: %s", SENSOR_NODE_ID);
        if (s_sensor_callback != NULL) {
            s_sensor_callback(&snap);
        }
        return;
    }

    if (event->type == SENSOR_EVENT_ERROR) {
        sensor_client_data_t snap = {0};
        if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
            s_sensor_data.state = SENSOR_STATE_RESP_ERROR;
            snap = s_sensor_data;
            xSemaphoreGive(s_sensor_mutex);
        }
        ESP_LOGE(TAG, "SENSOR_ERROR: %s (code=%d)", SENSOR_NODE_ID, event->error);
        if (s_sensor_callback != NULL) {
            s_sensor_callback(&snap);
        }
        return;
    }

    if (event->code != OT_COAP_CODE_CONTENT) {
        if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
            s_sensor_data.state = SENSOR_STATE_RESP_ERROR;
            xSemaphoreGive(s_sensor_mutex);
        }
        return;
    }

    cJSON *root = cJSON_Parse(event->payload);
    if (root == NULL) {
        if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
            s_sensor_data.state = SENSOR_STATE_RESP_ERROR;
            xSemaphoreGive(s_sensor_mutex);
        }
        return;
    }

    cJSON *j_node  = cJSON_GetObjectItem(root, "node_id");
    cJSON *j_sens  = cJSON_GetObjectItem(root, "sensor");
    cJSON *j_ready = cJSON_GetObjectItem(root, "ready");
    cJSON *j_temp  = cJSON_GetObjectItem(root, "temperature_c");
    cJSON *j_hum   = cJSON_GetObjectItem(root, "humidity_pct");
    cJSON *j_seq   = cJSON_GetObjectItem(root, "sample_seq");
    cJSON *j_ok    = cJSON_GetObjectItem(root, "last_read_ok");
    cJSON *j_stale = cJSON_GetObjectItem(root, "stale");

    bool valid_identity = (j_node && cJSON_IsString(j_node) && strcmp(j_node->valuestring, SENSOR_NODE_ID) == 0) ||
                          (j_sens && cJSON_IsString(j_sens) && strcmp(j_sens->valuestring, "DHT11") == 0);
    bool has_sample = (j_temp && cJSON_IsNumber(j_temp) && j_hum && cJSON_IsNumber(j_hum)) &&
                      (!j_ready || !cJSON_IsBool(j_ready) || cJSON_IsTrue(j_ready));

    if (has_sample) {
        sensor_client_data_t snap = {0};
        if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
            s_sensor_data.has_valid_sample = true;
            s_sensor_data.temperature_c = (float)j_temp->valuedouble;
            s_sensor_data.humidity_pct = (float)j_hum->valuedouble;
            s_sensor_data.sample_seq = (j_seq && cJSON_IsNumber(j_seq)) ? (uint32_t)j_seq->valuedouble : 0;
            s_sensor_data.last_rx_time_ms = event->rx_time_ms;
            if (event->has_peer_addr) {
                s_sensor_data.last_coap_response_ms = event->rx_time_ms;
                s_sensor_data.last_coap_peer = event->peer_addr;
                s_sensor_data.has_last_coap_peer = true;
            }
            s_sensor_data.last_read_ok = (j_ok && cJSON_IsBool(j_ok)) ? cJSON_IsTrue(j_ok) : true;
            s_sensor_data.stale = (j_stale && cJSON_IsBool(j_stale)) ? cJSON_IsTrue(j_stale) : false;
            s_sensor_data.state = s_sensor_data.stale ? SENSOR_STATE_STALE : SENSOR_STATE_GOOD;
            snprintf(s_sensor_data.node_id, sizeof(s_sensor_data.node_id), "%s", SENSOR_NODE_ID);
            s_next_retry_after_ms = 0;
            snap = s_sensor_data;
            xSemaphoreGive(s_sensor_mutex);
        }
        if (device_registry_is_registered("sensor")) {
            device_registry_record_activity("sensor");
        }

        ESP_LOGI(TAG, "SENSOR_RX: temp=%.1f C, hum=%.1f %%, seq=%" PRIu32,
                 snap.temperature_c, snap.humidity_pct, snap.sample_seq);

        if (s_sensor_callback != NULL) {
            s_sensor_callback(&snap);
        }
    } else if (valid_identity) {
        // Node Sensor đã phản hồi CoAP 2.05 hợp lệ nhưng cảm biến DHT11 chưa kịp có mẫu đo đầu tiên
        if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
            s_sensor_data.last_rx_time_ms = event->rx_time_ms;
            if (event->has_peer_addr) {
                s_sensor_data.last_coap_response_ms = event->rx_time_ms;
                s_sensor_data.last_coap_peer = event->peer_addr;
                s_sensor_data.has_last_coap_peer = true;
            }
            if (!s_sensor_data.has_valid_sample) {
                s_sensor_data.state = SENSOR_STATE_NO_DATA;
            }
            snprintf(s_sensor_data.node_id, sizeof(s_sensor_data.node_id), "%s", SENSOR_NODE_ID);
            s_next_retry_after_ms = 0;
            xSemaphoreGive(s_sensor_mutex);
        }
        if (device_registry_is_registered("sensor")) {
            device_registry_record_activity("sensor");
        }
        ESP_LOGI(TAG, "SENSOR_RX: node '%s' alive (DHT11 warming up, ready=false)", SENSOR_NODE_ID);
    }

    cJSON_Delete(root);
}

static void sensor_poll_task(void *pvParameters)
{
    (void)pvParameters;

    otInstance *instance = NULL;
    while ((instance = esp_openthread_get_instance()) == NULL) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    bool request_pending = false;
    int64_t request_sent_ms = 0;

    // Chờ 2 giây sau khi Thread stack sẵn sàng, chủ động lấy mẫu đầu tiên ngay lập tức
    vTaskDelay(pdMS_TO_TICKS(2000));
    if (device_registry_is_registered("sensor")) {
        if (thread_gateway_is_rcp_connected() && esp_openthread_lock_acquire(pdMS_TO_TICKS(150))) {
            otDeviceRole role = otThreadGetDeviceRole(instance);
            if (role >= OT_DEVICE_ROLE_CHILD) {
                if (sensor_send_get_locked(instance) == OT_ERROR_NONE) {
                    request_pending = true;
                    request_sent_ms = esp_timer_get_time() / 1000;
                }
            }
            esp_openthread_lock_release();
        }
    }

    while (1) {
        // Chờ sự kiện CoAP trả về tối đa 3 giây: phản hồi tới sẽ xử lý tức thì (0ms trễ)
        sensor_event_t event;
        if (xQueueReceive(s_sensor_queue, &event, pdMS_TO_TICKS(3000)) == pdTRUE) {
            request_pending = false;
            if (event.type == SENSOR_EVENT_TIMEOUT || event.type == SENSOR_EVENT_ERROR) {
                if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
                    s_next_retry_after_ms = (esp_timer_get_time() / 1000) + 45000;
                    xSemaphoreGive(s_sensor_mutex);
                }
            }
            sensor_process_response(&event);

            if (s_snapshot_queue != NULL) {
                sensor_client_data_t snap = {0};
                if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
                    snap = s_sensor_data;
                    xSemaphoreGive(s_sensor_mutex);
                }
                xQueueOverwrite(s_snapshot_queue, &snap);
            }
            continue;
        }

        int64_t now_ms = esp_timer_get_time() / 1000;
        if (request_pending && (now_ms - request_sent_ms > 105000)) {
            ESP_LOGW(TAG, "Sensor request_pending watchdog expired (>105s), resetting");
            request_pending = false;
        }

        int64_t last_rx_ms = 0;
        int64_t retry_after_ms = 0;
        if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
            last_rx_ms = s_sensor_data.last_rx_time_ms;
            retry_after_ms = s_next_retry_after_ms;
            xSemaphoreGive(s_sensor_mutex);
        }

        // Gửi CoAP GET nếu Node Sensor đã đăng ký VÀ chưa có dữ liệu hoặc quá ngưỡng watchdog không có bản tin push
        if (!request_pending &&
            now_ms >= retry_after_ms &&
            device_registry_is_registered("sensor") &&
            (last_rx_ms == 0 || (now_ms - last_rx_ms > SENSOR_WATCHDOG_MS))) {

            if (thread_gateway_is_rcp_connected() && esp_openthread_lock_acquire(pdMS_TO_TICKS(150))) {
                otDeviceRole role = otThreadGetDeviceRole(instance);
                bool in_network = (role == OT_DEVICE_ROLE_CHILD ||
                                   role == OT_DEVICE_ROLE_ROUTER ||
                                   role == OT_DEVICE_ROLE_LEADER);

                if (in_network) {
                    if (sensor_send_get_locked(instance) == OT_ERROR_NONE) {
                        request_pending = true;
                        request_sent_ms = now_ms;
                    }
                }
                esp_openthread_lock_release();
            }
        }
    }
}

esp_err_t sensor_client_poll_now(void)
{
    if (!thread_gateway_is_rcp_connected()) return ESP_ERR_INVALID_STATE;
    otInstance *instance = esp_openthread_get_instance();
    if (instance == NULL) return ESP_ERR_INVALID_STATE;

    if (!esp_openthread_lock_acquire(pdMS_TO_TICKS(500))) {
        return ESP_ERR_TIMEOUT;
    }
    otDeviceRole role = otThreadGetDeviceRole(instance);
    esp_err_t ret = ESP_FAIL;
    if (role >= OT_DEVICE_ROLE_CHILD) {
        otError err = sensor_send_get_locked(instance);
        ret = (err == OT_ERROR_NONE) ? ESP_OK : ESP_FAIL;
    }
    esp_openthread_lock_release();
    return ret;
}

esp_err_t sensor_client_start(void)
{
    if (s_sensor_queue != NULL) return ESP_ERR_INVALID_STATE;

    s_sensor_mutex = xSemaphoreCreateMutex();
    s_sensor_queue = xQueueCreate(1, sizeof(sensor_event_t));
    if (s_sensor_mutex == NULL || s_sensor_queue == NULL) {
        if (s_sensor_queue) { vQueueDelete(s_sensor_queue); s_sensor_queue = NULL; }
        if (s_sensor_mutex) { vSemaphoreDelete(s_sensor_mutex); s_sensor_mutex = NULL; }
        return ESP_ERR_NO_MEM;
    }

    s_snapshot_queue = xQueueCreate(1, sizeof(sensor_client_data_t));
    if (s_snapshot_queue == NULL) {
        vQueueDelete(s_sensor_queue);
        s_sensor_queue = NULL;
        vSemaphoreDelete(s_sensor_mutex);
        s_sensor_mutex = NULL;
        return ESP_ERR_NO_MEM;
    }

    xQueueOverwrite(s_snapshot_queue, &s_sensor_data);

    BaseType_t ret = xTaskCreatePinnedToCoreWithCaps(sensor_poll_task, "sensor_watchdog", 4096, NULL, 4, NULL, 0, MALLOC_CAP_SPIRAM);
    if (ret != pdPASS) {
        vQueueDelete(s_snapshot_queue);
        s_snapshot_queue = NULL;
        vQueueDelete(s_sensor_queue);
        s_sensor_queue = NULL;
        vSemaphoreDelete(s_sensor_mutex);
        s_sensor_mutex = NULL;
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t sensor_client_get_snapshot(sensor_client_data_t *out)
{
    if (out == NULL || s_snapshot_queue == NULL) return ESP_ERR_INVALID_ARG;
    return (xQueuePeek(s_snapshot_queue, out, 0) == pdTRUE) ? ESP_OK : ESP_ERR_NOT_FOUND;
}

void sensor_client_reset_snapshot(void)
{
    sensor_client_data_t empty = {0};
    empty.state = SENSOR_STATE_NO_DATA;
    if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        s_sensor_data = empty;
        s_next_retry_after_ms = 0;
        xSemaphoreGive(s_sensor_mutex);
    }
    if (s_snapshot_queue != NULL) {
        xQueueOverwrite(s_snapshot_queue, &empty);
    }
    if (s_sensor_queue != NULL) {
        xQueueReset(s_sensor_queue);
    }
}

void sensor_client_notify_report_rx(float temp, float hum, bool is_data)
{
    int64_t now_ms = esp_timer_get_time() / 1000;
    sensor_client_data_t snap = {0};
    if (s_sensor_mutex && xSemaphoreTake(s_sensor_mutex, portMAX_DELAY) == pdTRUE) {
        s_sensor_data.last_rx_time_ms = now_ms;
        s_next_retry_after_ms = 0;
        if (is_data) {
            s_sensor_data.has_valid_sample = true;
            s_sensor_data.temperature_c = temp;
            s_sensor_data.humidity_pct = hum;
            s_sensor_data.last_read_ok = true;
            s_sensor_data.stale = false;
            s_sensor_data.state = SENSOR_STATE_GOOD;
        } else {
            if (s_sensor_data.state == SENSOR_STATE_TIMEOUT || s_sensor_data.state == SENSOR_STATE_NO_DATA) {
                s_sensor_data.state = s_sensor_data.has_valid_sample ? SENSOR_STATE_GOOD : SENSOR_STATE_NO_DATA;
            }
        }
        snprintf(s_sensor_data.node_id, sizeof(s_sensor_data.node_id), "%s", SENSOR_NODE_ID);
        snap = s_sensor_data;
        xSemaphoreGive(s_sensor_mutex);
    }
    if (s_snapshot_queue != NULL) {
        xQueueOverwrite(s_snapshot_queue, &snap);
    }
}
