/*
 * ACTUATOR CLIENT MODULE - thread_gateway
 *
 * Quan ly dieu khien Relay va Dimmer qua CoAP Confirmable (OpenThread).
 * - Relay:  PUT /relay ("ON"/"OFF") hoac GET /relay
 * - Dimmer: PUT /light ("0".."100") hoac GET /light
 */

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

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

#include "actuator_client.h"
#include "device_registry.h"

#define TAG                     "ACTUATOR_CLIENT"
#define RELAY_URI               "relay"
#define DIMMER_URI              "light"
#define ACTUATOR_PAYLOAD_MAX    64
#define ACTUATOR_EVT_QUEUE_LEN  12
#define ACTUATOR_DEVICE_COUNT   2
#define ACTUATOR_TIMEOUT_WAIT_MS 5000

typedef struct {
    actuator_device_t device;
    bool              is_get;
    int               value;
} actuator_command_t;

typedef enum {
    ACTUATOR_EVT_WAKE,
    ACTUATOR_EVT_RESPONSE,
    ACTUATOR_EVT_TIMEOUT,
    ACTUATOR_EVT_ERROR,
} actuator_event_type_t;

typedef struct {
    actuator_device_t     device;
    actuator_event_type_t type;
    otCoapCode            code;
    otError               error;
    int64_t               rx_time_ms;
    bool                  has_peer_addr;
    otIp6Address          peer_addr;
    uint32_t              seq_id;
    uint16_t              payload_len;
    char                  payload[ACTUATOR_PAYLOAD_MAX];
} actuator_event_t;

typedef struct {
    bool               has_pending_set;
    int                pending_set_value;
    bool               has_pending_get;
    bool               in_flight;
    actuator_command_t active_cmd;
    uint32_t           active_seq_id;
    int64_t            sent_at_ms;
    uint8_t            consecutive_timeouts;
} actuator_slot_t;

static QueueHandle_t       s_evt_queue = NULL;
static SemaphoreHandle_t   s_snapshot_mutex = NULL;
static actuator_callback_t s_callback = NULL;
static uint32_t            s_req_seq = 0;
static actuator_slot_t     s_slots[ACTUATOR_DEVICE_COUNT] = {0};

static actuator_snapshot_t s_relay_snapshot = {
    .has_confirmed_value = false,
    .confirmed_value     = 0,
    .requested_value     = 0,
    .status              = ACTUATOR_UNKNOWN,
    .last_confirmed_ms   = 0,
};

static actuator_snapshot_t s_dimmer_snapshot = {
    .has_confirmed_value = false,
    .confirmed_value     = 0,
    .requested_value     = 0,
    .status              = ACTUATOR_UNKNOWN,
    .last_confirmed_ms   = 0,
};

static inline int actuator_dev_index(actuator_device_t dev)
{
    return (dev == ACTUATOR_DIMMER) ? 1 : 0;
}

void actuator_client_set_callback(actuator_callback_t cb)
{
    s_callback = cb;
}

static void actuator_publish_event(const actuator_event_t *event)
{
    if (s_evt_queue == NULL || event == NULL) {
        return;
    }
    if (xQueueSend(s_evt_queue, event, 0) != pdTRUE) {
        // Nếu hàng đợi đầy do burst bất thường, chỉ bỏ sự kiện WAKE cũ nhất ở đầu để không mất phản hồi CoAP thực
        actuator_event_t dropped;
        if (xQueueReceive(s_evt_queue, &dropped, 0) == pdTRUE) {
            xQueueSend(s_evt_queue, event, 0);
        }
    }
}

static void actuator_wake_worker(void)
{
    if (s_evt_queue == NULL) {
        return;
    }
    actuator_event_t wake_evt = {
        .type = ACTUATOR_EVT_WAKE,
    };
    (void)xQueueSend(s_evt_queue, &wake_evt, 0);
}

static void actuator_response_handler(void *context,
                                      otMessage *message,
                                      const otMessageInfo *message_info,
                                      otError result)
{

    uintptr_t ctx = (uintptr_t)context;
    actuator_event_t event;
    memset(&event, 0, sizeof(event));
    event.device = (actuator_device_t)(ctx & 0xFFU);
    event.seq_id = (uint32_t)(ctx >> 8);
    event.rx_time_ms = esp_timer_get_time() / 1000;
    event.error = result;

    if (result != OT_ERROR_NONE) {
        event.type = (result == OT_ERROR_RESPONSE_TIMEOUT)
                         ? ACTUATOR_EVT_TIMEOUT
                         : ACTUATOR_EVT_ERROR;
        actuator_publish_event(&event);
        return;
    }

    if (message == NULL) {
        event.type = ACTUATOR_EVT_ERROR;
        event.error = OT_ERROR_FAILED;
        actuator_publish_event(&event);
        return;
    }

    event.type = ACTUATOR_EVT_RESPONSE;
    event.code = otCoapMessageGetCode(message);
    if (message_info != NULL) {
        event.peer_addr = message_info->mPeerAddr;
        event.has_peer_addr = true;
    }

    uint16_t offset = otMessageGetOffset(message);
    uint16_t total  = otMessageGetLength(message);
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

    actuator_publish_event(&event);
}

static otError actuator_send_request_locked(otInstance *instance, const actuator_command_t *cmd, uint32_t cur_seq_id)
{
    const char   *uri       = (cmd->device == ACTUATOR_RELAY) ? RELAY_URI : DIMMER_URI;
    otCoapCode    coap_code = cmd->is_get ? OT_COAP_CODE_GET : OT_COAP_CODE_PUT;
    otMessageInfo message_info = {0};

    if (cmd->device == ACTUATOR_RELAY) {
        if (device_registry_find_relay_locked(instance, &message_info.mPeerAddr, &message_info.mPeerPort) != ESP_OK) {
            ESP_LOGW(TAG, "RELAY_NOT_DISCOVERED: relay not in SRP Server or Cache");
            return OT_ERROR_NOT_FOUND;
        }
    } else if (cmd->device == ACTUATOR_DIMMER) {
        if (device_registry_find_dimmer_locked(instance, &message_info.mPeerAddr, &message_info.mPeerPort) != ESP_OK) {
            ESP_LOGW(TAG, "DIMMER_NOT_DISCOVERED: dimmer not in SRP Server or Cache");
            return OT_ERROR_NOT_FOUND;
        }
    } else {
        return OT_ERROR_INVALID_ARGS;
    }

    otMessage *msg = otCoapNewMessage(instance, NULL);
    if (msg == NULL) {
        return OT_ERROR_NO_BUFS;
    }

    otCoapMessageInit(msg, OT_COAP_TYPE_CONFIRMABLE, coap_code);
    otCoapMessageGenerateToken(msg, OT_COAP_DEFAULT_TOKEN_LENGTH);
    otCoapMessageAppendUriPathOptions(msg, uri);

    if (!cmd->is_get) {
        char payload[16];
        if (cmd->device == ACTUATOR_RELAY) {
            snprintf(payload, sizeof(payload), "%s", (cmd->value != 0) ? "ON" : "OFF");
        } else {
            snprintf(payload, sizeof(payload), "%d", cmd->value);
        }
        otCoapMessageSetPayloadMarker(msg);
        otMessageAppend(msg, payload, (uint16_t)strlen(payload));
    }

    uintptr_t ctx = ((uintptr_t)(cur_seq_id & 0xFFFFFFU) << 8) | ((uintptr_t)cmd->device & 0xFFU);
    // OpenThread yêu cầu mAckTimeout >= OT_COAP_MIN_ACK_TIMEOUT (1000 ms).
    // Với mAckTimeout = 1000 ms và mMaxRetransmit = 2 (gửi tối đa 3 lần theo exponential backoff):
    // đủ vượt qua đợt nhiễu Wi-Fi 2.4 GHz khi Gemini Live đang stream, khớp ACTUATOR_TIMEOUT_WAIT_MS (5.0s).
    otCoapTxParameters tx_params = {
        .mAckTimeout                 = 1000,
        .mAckRandomFactorNumerator   = 5,
        .mAckRandomFactorDenominator = 4,
        .mMaxRetransmit              = 2,
    };
    otError err = otCoapSendRequestWithParameters(instance, msg, &message_info,
                                                  actuator_response_handler, (void *)ctx, &tx_params);
    if (err != OT_ERROR_NONE) {
        otMessageFree(msg);
        ESP_LOGE(TAG, "Failed to send CoAP request: %d", (int)err);
    }
    return err;
}

static void actuator_verify_and_update(const actuator_command_t *cmd,
                                       const actuator_event_t *evt,
                                       bool suppress_callback_for_newer_set)
{
    if (xSemaphoreTake(s_snapshot_mutex, portMAX_DELAY) != pdTRUE) {
        return;
    }

    if (evt->device != cmd->device) {
        ESP_LOGW(TAG, "Actuator event dev mismatch: expected dev=%d, got evt dev=%d (type=%d)", (int)cmd->device, (int)evt->device, (int)evt->type);
        xSemaphoreGive(s_snapshot_mutex);
        return;
    }

    actuator_snapshot_t *snap = (cmd->device == ACTUATOR_RELAY) ? &s_relay_snapshot : &s_dimmer_snapshot;
    int confirmed_val = snap->confirmed_value;

    if (evt->type == ACTUATOR_EVT_TIMEOUT) {
        snap->status = ACTUATOR_TIMEOUT;
        ESP_LOGW(TAG, "Actuator %s TIMEOUT after 5.0s", (cmd->device == ACTUATOR_RELAY) ? "relay" : "dimmer");
    } else if (evt->type == ACTUATOR_EVT_ERROR) {
        snap->status = ACTUATOR_ERROR;
        ESP_LOGE(TAG, "Actuator %s ERROR", (cmd->device == ACTUATOR_RELAY) ? "relay" : "dimmer");
    } else {
        bool match = false;
        if (cmd->device == ACTUATOR_RELAY) {
            if (evt->code == OT_COAP_CODE_CHANGED || evt->code == OT_COAP_CODE_CONTENT) {
                if (evt->payload_len > 0) {
                    if (strcasecmp(evt->payload, "ON") == 0 || strcmp(evt->payload, "1") == 0) {
                        confirmed_val = 1; match = true;
                    } else if (strcasecmp(evt->payload, "OFF") == 0 || strcmp(evt->payload, "0") == 0) {
                        confirmed_val = 0; match = true;
                    }
                } else if (!cmd->is_get) {
                    confirmed_val = cmd->value ? 1 : 0; match = true;
                }
            }
        } else {
            if (evt->code == OT_COAP_CODE_CHANGED || evt->code == OT_COAP_CODE_CONTENT) {
                if (evt->payload_len > 0) {
                    int val = atoi(evt->payload);
                    if (val >= 0 && val <= 100) {
                        confirmed_val = val; match = true;
                    }
                } else if (!cmd->is_get) {
                    confirmed_val = cmd->value; match = true;
                }
            }
        }

        if (match) {
            snap->status = ACTUATOR_CONFIRMED;
            snap->has_confirmed_value = true;
            snap->confirmed_value = confirmed_val;
            snap->last_confirmed_ms = evt->rx_time_ms;
            if (cmd->is_get && evt->code == OT_COAP_CODE_CONTENT && evt->has_peer_addr) {
                snap->last_get_response_ms = evt->rx_time_ms;
                snap->last_get_peer = evt->peer_addr;
                snap->has_last_get_peer = true;
            }
            device_registry_record_activity((cmd->device == ACTUATOR_RELAY) ? "relay" : "dimmer");
            ESP_LOGI(TAG, "Actuator %s CONFIRMED: value=%d%s",
                     (cmd->device == ACTUATOR_RELAY) ? "relay" : "dimmer",
                     confirmed_val,
                     suppress_callback_for_newer_set ? " (superseded by newer SET)" : "");
        } else {
            snap->status = ACTUATOR_ERROR;
        }
    }

    actuator_status_t final_status = snap->status;
    actuator_slot_t *slot = &s_slots[actuator_dev_index(cmd->device)];
    const int64_t sent_at_ms = slot->sent_at_ms;
    uint8_t timeout_streak = 0;
    if (final_status == ACTUATOR_CONFIRMED) {
        slot->consecutive_timeouts = 0;
    } else if (final_status == ACTUATOR_TIMEOUT && !cmd->is_get) {
        if (slot->consecutive_timeouts < 255) slot->consecutive_timeouts++;
        timeout_streak = slot->consecutive_timeouts;
    }
    xSemaphoreGive(s_snapshot_mutex);

    // A failed GET has no optimistic state to undo. Its snapshot is still
    // available to the commissioner. Expire presence only after 2 consecutive
    // SET timeouts so a single Wi-Fi burst glitch never falsely marks a live node offline.
    if (cmd->is_get && final_status != ACTUATOR_CONFIRMED) return;
    if (final_status == ACTUATOR_TIMEOUT && !suppress_callback_for_newer_set && timeout_streak >= 2) {
        device_registry_expire_before(cmd->device == ACTUATOR_RELAY ? THREAD_DEV_RELAY : THREAD_DEV_DIMMER,
                                      sent_at_ms);
    }

    // Nếu người dùng đã bấm lệnh SET mới hơn đang chờ phát ngay sau gói này, không bắn callback trạng thái cũ
    // lên UI/ThingsBoard để tránh công tắc/slider giật ngược về trạng thái trung gian đã lỗi thời.
    if (s_callback != NULL && !suppress_callback_for_newer_set) {
        s_callback(cmd->device, final_status, confirmed_val);
    }
}

static void actuator_dispatch_pending_for_device(otInstance *instance, actuator_device_t dev)
{
    int idx = actuator_dev_index(dev);
    actuator_command_t cmd = {0};
    uint32_t cur_seq_id = 0;
    bool have_cmd = false;

    if (xSemaphoreTake(s_snapshot_mutex, portMAX_DELAY) != pdTRUE) {
        return;
    }

    actuator_slot_t *slot = &s_slots[idx];

    // Nếu đang có lệnh GET thăm dò nền chưa xong nhưng người dùng bấm điều khiển SET trực tiếp:
    // Ưu tiên hủy chờ GET nền để bắn lệnh PUT của người dùng ngay lập tức (0ms độ trễ)!
    if (slot->in_flight && slot->active_cmd.is_get && slot->has_pending_set) {
        slot->in_flight = false;
    }

    if (!slot->in_flight) {
        if (slot->has_pending_set) {
            cmd.device = dev;
            cmd.is_get = false;
            cmd.value  = slot->pending_set_value;
            slot->has_pending_set = false;
            slot->has_pending_get = false;
            have_cmd = true;
        } else if (slot->has_pending_get) {
            cmd.device = dev;
            cmd.is_get = true;
            cmd.value  = 0;
            slot->has_pending_get = false;
            have_cmd = true;
        }

        if (have_cmd) {
            cur_seq_id = ++s_req_seq;
            if (cur_seq_id == 0) {
                cur_seq_id = ++s_req_seq;
            }
            actuator_snapshot_t *snap = (dev == ACTUATOR_RELAY) ? &s_relay_snapshot : &s_dimmer_snapshot;
            snap->status = ACTUATOR_PENDING;
            if (!cmd.is_get) {
                snap->requested_value = cmd.value;
            }
            slot->in_flight = true;
            slot->active_cmd = cmd;
            slot->active_seq_id = (cur_seq_id & 0xFFFFFFU);
            slot->sent_at_ms = esp_timer_get_time() / 1000;
        }
    }

    xSemaphoreGive(s_snapshot_mutex);

    if (!have_cmd) {
        return;
    }

    bool sent = false;
    if (thread_gateway_is_rcp_connected() && esp_openthread_lock_acquire(pdMS_TO_TICKS(500))) {
        otDeviceRole role = otThreadGetDeviceRole(instance);
        bool in_network = (role == OT_DEVICE_ROLE_CHILD ||
                           role == OT_DEVICE_ROLE_ROUTER ||
                           role == OT_DEVICE_ROLE_LEADER);
        if (in_network) {
            if (actuator_send_request_locked(instance, &cmd, cur_seq_id) == OT_ERROR_NONE) {
                sent = true;
            }
        } else {
            ESP_LOGW(TAG, "Host not attached to Thread network (role=%d)", role);
        }
        esp_openthread_lock_release();
    }

    if (!sent) {
        bool has_newer_set = false;
        if (xSemaphoreTake(s_snapshot_mutex, portMAX_DELAY) == pdTRUE) {
            actuator_slot_t *s = &s_slots[idx];
            if (s->in_flight && s->active_seq_id == (cur_seq_id & 0xFFFFFFU)) {
                s->in_flight = false;
            }
            has_newer_set = s->has_pending_set;
            actuator_snapshot_t *snap = (dev == ACTUATOR_RELAY) ? &s_relay_snapshot : &s_dimmer_snapshot;
            snap->status = ACTUATOR_ERROR;
            xSemaphoreGive(s_snapshot_mutex);
        }
        if (s_callback != NULL && !has_newer_set && !cmd.is_get) {
            s_callback(cmd.device, ACTUATOR_ERROR, cmd.value);
        }
    }
}

static void actuator_process_event(const actuator_event_t *evt)
{
    if (evt == NULL || evt->type == ACTUATOR_EVT_WAKE) {
        return;
    }

    int idx = actuator_dev_index(evt->device);
    actuator_command_t matched_cmd = {0};
    bool matched = false;
    bool has_newer_set = false;

    if (xSemaphoreTake(s_snapshot_mutex, portMAX_DELAY) == pdTRUE) {
        actuator_slot_t *slot = &s_slots[idx];
        if (slot->in_flight && slot->active_cmd.device == evt->device &&
            slot->active_seq_id == (evt->seq_id & 0xFFFFFFU)) {
            matched = true;
            matched_cmd = slot->active_cmd;
            slot->in_flight = false;
            has_newer_set = slot->has_pending_set;
        }
        xSemaphoreGive(s_snapshot_mutex);
    }

    if (matched) {
        actuator_verify_and_update(&matched_cmd, evt, has_newer_set);
    }
}

static void actuator_task(void *pvParameters)
{
    (void)pvParameters;

    otInstance *instance = NULL;
    while ((instance = esp_openthread_get_instance()) == NULL) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    while (1) {
        // 1. Phát song song các lệnh mới nhất của từng thiết bị (Relay và Dimmer độc lập 100%, không chặn chéo nhau)
        actuator_dispatch_pending_for_device(instance, ACTUATOR_RELAY);
        actuator_dispatch_pending_for_device(instance, ACTUATOR_DIMMER);

        // 2. Tính thời gian ngủ tối ưu tới hạn timeout gần nhất của thiết bị đang bay (0% CPU khi nhàn rỗi)
        TickType_t wait_ticks = portMAX_DELAY;
        int64_t now_ms = esp_timer_get_time() / 1000;
        int64_t min_remain_ms = INT64_MAX;

        if (xSemaphoreTake(s_snapshot_mutex, portMAX_DELAY) == pdTRUE) {
            for (int i = 0; i < ACTUATOR_DEVICE_COUNT; i++) {
                if (s_slots[i].in_flight) {
                    int64_t elapsed = now_ms - s_slots[i].sent_at_ms;
                    int64_t remain = (int64_t)ACTUATOR_TIMEOUT_WAIT_MS - elapsed;
                    if (remain < min_remain_ms) {
                        min_remain_ms = remain;
                    }
                }
            }
            xSemaphoreGive(s_snapshot_mutex);
        }

        if (min_remain_ms != INT64_MAX) {
            if (min_remain_ms <= 0) {
                wait_ticks = 0;
            } else {
                wait_ticks = pdMS_TO_TICKS((uint32_t)min_remain_ms);
                if (wait_ticks == 0) {
                    wait_ticks = 1;
                }
            }
        }

        // 3. Chờ sự kiện phản hồi CoAP hoặc lệnh mới từ người dùng
        actuator_event_t evt;
        if (xQueueReceive(s_evt_queue, &evt, wait_ticks) == pdTRUE) {
            actuator_process_event(&evt);
            while (xQueueReceive(s_evt_queue, &evt, 0) == pdTRUE) {
                actuator_process_event(&evt);
            }
        }

        // 4. Kiểm tra timeout độc lập cho từng thiết bị
        now_ms = esp_timer_get_time() / 1000;
        for (int i = 0; i < ACTUATOR_DEVICE_COUNT; i++) {
            actuator_command_t timed_out_cmd = {0};
            uint32_t timed_out_seq = 0;
            bool is_timed_out = false;
            bool has_newer_set = false;

            if (xSemaphoreTake(s_snapshot_mutex, portMAX_DELAY) == pdTRUE) {
                actuator_slot_t *slot = &s_slots[i];
                if (slot->in_flight && (now_ms - slot->sent_at_ms >= ACTUATOR_TIMEOUT_WAIT_MS)) {
                    is_timed_out = true;
                    timed_out_cmd = slot->active_cmd;
                    timed_out_seq = slot->active_seq_id;
                    slot->in_flight = false;
                    has_newer_set = slot->has_pending_set;
                }
                xSemaphoreGive(s_snapshot_mutex);
            }

            if (is_timed_out) {
                actuator_event_t timeout_evt = {
                    .device = timed_out_cmd.device,
                    .type   = ACTUATOR_EVT_TIMEOUT,
                    .error  = OT_ERROR_RESPONSE_TIMEOUT,
                    .seq_id = timed_out_seq,
                };
                actuator_verify_and_update(&timed_out_cmd, &timeout_evt, has_newer_set);
            }
        }
    }
}

esp_err_t actuator_client_start(void)
{
    if (s_evt_queue != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    s_snapshot_mutex = xSemaphoreCreateMutex();
    if (s_snapshot_mutex == NULL) return ESP_ERR_NO_MEM;

    s_evt_queue = xQueueCreate(ACTUATOR_EVT_QUEUE_LEN, sizeof(actuator_event_t));
    if (s_evt_queue == NULL) {
        vSemaphoreDelete(s_snapshot_mutex);
        s_snapshot_mutex = NULL;
        return ESP_ERR_NO_MEM;
    }

    memset(s_slots, 0, sizeof(s_slots));

    BaseType_t ret = xTaskCreatePinnedToCoreWithCaps(actuator_task, "actuator_task", 4096, NULL, 5, NULL, 0, MALLOC_CAP_SPIRAM);
    return (ret == pdPASS) ? ESP_OK : ESP_FAIL;
}

esp_err_t actuator_set_relay(bool on)
{
    if (!thread_gateway_is_rcp_connected() || !s_evt_queue || !s_snapshot_mutex) return ESP_ERR_INVALID_STATE;
    if (xSemaphoreTake(s_snapshot_mutex, pdMS_TO_TICKS(100)) != pdTRUE) return ESP_ERR_TIMEOUT;
    actuator_slot_t *slot = &s_slots[actuator_dev_index(ACTUATOR_RELAY)];
    slot->has_pending_set   = true;
    slot->pending_set_value = on ? 1 : 0;
    slot->has_pending_get   = false;
    xSemaphoreGive(s_snapshot_mutex);
    actuator_wake_worker();
    return ESP_OK;
}

esp_err_t actuator_set_brightness(int percent)
{
    if (!thread_gateway_is_rcp_connected() || !s_evt_queue || !s_snapshot_mutex) return ESP_ERR_INVALID_STATE;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    if (xSemaphoreTake(s_snapshot_mutex, pdMS_TO_TICKS(100)) != pdTRUE) return ESP_ERR_TIMEOUT;
    actuator_slot_t *slot = &s_slots[actuator_dev_index(ACTUATOR_DIMMER)];
    slot->has_pending_set   = true;
    slot->pending_set_value = percent;
    slot->has_pending_get   = false;
    xSemaphoreGive(s_snapshot_mutex);
    actuator_wake_worker();
    return ESP_OK;
}

esp_err_t actuator_read_relay(void)
{
    if (!thread_gateway_is_rcp_connected() || !s_evt_queue || !s_snapshot_mutex) return ESP_ERR_INVALID_STATE;
    if (xSemaphoreTake(s_snapshot_mutex, pdMS_TO_TICKS(100)) != pdTRUE) return ESP_ERR_TIMEOUT;
    actuator_slot_t *slot = &s_slots[actuator_dev_index(ACTUATOR_RELAY)];
    if (!slot->has_pending_set) {
        slot->has_pending_get = true;
    }
    xSemaphoreGive(s_snapshot_mutex);
    actuator_wake_worker();
    return ESP_OK;
}

esp_err_t actuator_read_brightness(void)
{
    if (!thread_gateway_is_rcp_connected() || !s_evt_queue || !s_snapshot_mutex) return ESP_ERR_INVALID_STATE;
    if (xSemaphoreTake(s_snapshot_mutex, pdMS_TO_TICKS(100)) != pdTRUE) return ESP_ERR_TIMEOUT;
    actuator_slot_t *slot = &s_slots[actuator_dev_index(ACTUATOR_DIMMER)];
    if (!slot->has_pending_set) {
        slot->has_pending_get = true;
    }
    xSemaphoreGive(s_snapshot_mutex);
    actuator_wake_worker();
    return ESP_OK;
}

esp_err_t actuator_get_snapshot(actuator_device_t device, actuator_snapshot_t *out)
{
    if (out == NULL || s_snapshot_mutex == NULL) return ESP_ERR_INVALID_ARG;
    if (xSemaphoreTake(s_snapshot_mutex, pdMS_TO_TICKS(100)) != pdTRUE) return ESP_ERR_TIMEOUT;
    *out = (device == ACTUATOR_RELAY) ? s_relay_snapshot : s_dimmer_snapshot;
    xSemaphoreGive(s_snapshot_mutex);
    return ESP_OK;
}

void actuator_reset_snapshot(actuator_device_t device)
{
    if (s_snapshot_mutex == NULL) return;
    if (xSemaphoreTake(s_snapshot_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        actuator_snapshot_t *snap = (device == ACTUATOR_RELAY) ? &s_relay_snapshot : &s_dimmer_snapshot;
        snap->has_confirmed_value = false;
        snap->confirmed_value = 0;
        snap->requested_value = 0;
        snap->status = ACTUATOR_UNKNOWN;
        snap->last_confirmed_ms = 0;
        snap->last_get_response_ms = 0;
        snap->has_last_get_peer = false;
        memset(&snap->last_get_peer, 0, sizeof(snap->last_get_peer));
        memset(&s_slots[actuator_dev_index(device)], 0, sizeof(actuator_slot_t));
        ++s_req_seq;
        xSemaphoreGive(s_snapshot_mutex);
    }
}
