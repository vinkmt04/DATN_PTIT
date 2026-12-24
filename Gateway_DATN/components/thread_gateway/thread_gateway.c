/*
 * THREAD GATEWAY - OpenThread Border Router Host Stack (ESP32-S3)
 *
 * Quan ly mang Thread Mesh qua Spinel UART (TX:18, RX:14 @ 460800bps) toi ESP32-H2 RCP.
 * Cung cap cac dich vu:
 *   - OpenThread Border Router Host stack
 *   - Tu dong khoi phuc hoac sinh Thread Operational Dataset
 *   - SRP Server & Dynamic Service Registry (relay-01, dimmer-01, sensor-01)
 *   - CoAP Server & CoAP Clients (Actuator & Sensor)
 *   - OpenThread Commissioner ho tro quy trinh phe duyet (Approval Flow)
 */

#include "thread_gateway.h"
#include "esp_ot_config.h"
#include "device_registry.h"
#include "thread_commissioner.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "freertos/timers.h"

#include "esp_log.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_vfs_eventfd.h"
#include "nvs_flash.h"
#include "mdns.h"

#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "esp_openthread_netif_glue.h"
#include "esp_openthread_types.h"
#include "esp_openthread_border_router.h"
#include "esp_openthread_spinel.h"

#include "openthread/instance.h"
#include "openthread/ip6.h"
#include "openthread/link.h"
#include "openthread/thread.h"
#include "openthread/thread_ftd.h"
#include "openthread/dataset.h"
#include "openthread/dataset_ftd.h"
#include "openthread/srp_server.h"
#include "openthread/border_agent.h"
#include "openthread/coap.h"
#include "openthread/message.h"
#include "openthread/logging.h"

#define TAG "THREAD_GW"

// Only the OT worker owns the Spinel lifecycle. Readers (including UI and
// AI) must never wait for a radio reset just to check availability.
typedef enum { RCP_STARTING, RCP_READY, RCP_RECOVERING, RCP_FAILED } rcp_state_t;
static rcp_state_t s_rcp_state = RCP_STARTING;
static StaticSemaphore_t s_init_storage;
static SemaphoreHandle_t s_ot_init_sem;
static TaskHandle_t s_ot_worker;
static uart_port_t s_rcp_uart;
// Only read or changed by the OT worker. During esp_openthread_init the
// Spinel driver can call the same hooks before the OT locks exist.
static bool s_in_mainloop;

static rcp_state_t rcp_state(void)
{
    return __atomic_load_n(&s_rcp_state, __ATOMIC_ACQUIRE);
}

static void set_rcp_state(rcp_state_t state)
{
    __atomic_store_n(&s_rcp_state, state, __ATOMIC_RELEASE);
}

bool thread_gateway_is_rcp_connected(void)
{
    return rcp_state() == RCP_READY;
}

// IDF reopens the UART before this hook and reads the Spinel reset indication
// after it returns. There is no dedicated H2 reset GPIO on this board.
static void rcp_recovery_cb(void)
{
    if (rcp_state() == RCP_READY) set_rcp_state(RCP_RECOVERING);
    ESP_LOGW(TAG, "[RCP_RECOVERY] H2 unresponsive, pausing Thread requests");
    xSemaphoreGive(s_ot_init_sem);

    // Do not block a caller such as the commissioner or a CoAP client.
    if (xTaskGetCurrentTaskHandle() != s_ot_worker) return;

    // In IDF 5.4.3 platform_process runs under the OT API lock. Keep that
    // lock to serialize Spinel recovery, but let lwIP use its switching lock
    // while the worker sleeps. No OT API calls in the unlocked interval.
    if (s_in_mainloop) esp_openthread_task_switching_lock_release();
    size_t pending = 0;
    // Giới hạn tối đa 2 giây chờ H2 tự gửi byte trước khi trả quyền cho Spinel driver gửi software reset,
    // tránh treo chết vĩnh viễn khi H2 chỉ lỡ 1 khung UART và đang nằm im chờ S3.
    for (int tries = 0; tries < 10; tries++) {
        if (uart_get_buffered_data_len(s_rcp_uart, &pending) != ESP_OK || pending > 0) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    if (s_in_mainloop) esp_openthread_task_switching_lock_acquire(portMAX_DELAY);
}

static void rcp_reset_failure_cb(void)
{
    // IDF 5.4.3 SpinelDriver::ResetCoprocessor calls DieNow on return.
    // Never delete a mutex owner or start a second stack over the failed one.
    set_rcp_state(RCP_FAILED);
    xSemaphoreGive(s_ot_init_sem);
    ESP_LOGE(TAG, "[RCP_FAILED] H2 reset failed, Thread unavailable until restart");
    if (xTaskGetCurrentTaskHandle() == s_ot_worker && s_in_mainloop) {
        esp_openthread_task_switching_lock_release();
    }
    for (;;) vTaskSuspend(NULL);
}

static otCoapResource s_report_resource;
static thread_report_callback_t s_report_cb = NULL;
static const thread_dev_type_t s_unpair_types[THREAD_DEV_COUNT] = {
    THREAD_DEV_RELAY, THREAD_DEV_DIMMER, THREAD_DEV_SENSOR
};

static void unpair_response_cb(void *context, otMessage *response,
                               const otMessageInfo *message_info, otError result)
{
    (void)message_info;
    const char *label = (context != NULL)
                            ? device_registry_type_to_str(*(const thread_dev_type_t *)context)
                            : "candidate";
    bool acknowledged = result == OT_ERROR_NONE && response != NULL &&
                        otCoapMessageGetCode(response) == OT_COAP_CODE_CHANGED;
    if (acknowledged) {
        ESP_LOGI(TAG, "Node [%s] acknowledged /unpair; node will erase its Thread dataset", label);
    } else {
        ESP_LOGW(TAG, "Node [%s] did not acknowledge /unpair (result=%d); gateway remains unregistered and will reject later reports",
                 label, (int)result);
    }
}

// Caller holds the OpenThread lock. Sending a Confirmable CoAP request only
// queues it; the callback above reports whether the node actually replied.
static otError send_unpair_request_locked(otInstance *instance, thread_dev_type_t type,
                                          const otIp6Address *peer_addr, uint16_t peer_port,
                                          const char *expected_joiner_id)
{
    if (instance == NULL || peer_addr == NULL || expected_joiner_id == NULL ||
        strlen(expected_joiner_id) != 16) {
        return OT_ERROR_INVALID_ARGS;
    }
    void *cb_ctx = (type >= 0 && type < THREAD_DEV_COUNT) ? (void *)&s_unpair_types[type] : NULL;
    otMessage *request = otCoapNewMessage(instance, NULL);
    if (request == NULL) return OT_ERROR_NO_BUFS;
    otCoapMessageInit(request, OT_COAP_TYPE_CONFIRMABLE, OT_COAP_CODE_POST);
    otCoapMessageGenerateToken(request, OT_COAP_DEFAULT_TOKEN_LENGTH);
    otError err = otCoapMessageAppendUriPathOptions(request, "unpair");
    if (err == OT_ERROR_NONE) err = otCoapMessageSetPayloadMarker(request);
    if (err == OT_ERROR_NONE) err = otMessageAppend(request, "id=", 3);
    if (err == OT_ERROR_NONE) err = otMessageAppend(request, expected_joiner_id, 16);
    if (err == OT_ERROR_NONE) {
        otMessageInfo peer = {0};
        peer.mPeerAddr = *peer_addr;
        peer.mPeerPort = peer_port != 0 ? peer_port : OT_DEFAULT_COAP_PORT;
        err = otCoapSendRequest(instance, request, &peer, unpair_response_cb, cb_ctx);
    }
    if (err != OT_ERROR_NONE) otMessageFree(request);
    return err;
}

static esp_err_t send_unpair_to_registered_node(thread_dev_type_t type)
{
    char expected_joiner_id[17] = {0};
    if (!device_registry_get_joiner_id(type, expected_joiner_id)) {
        // A legacy registration without identity cannot safely address /unpair.
        // The next identified /report can trigger an identity-bound request.
        return ESP_ERR_NOT_FOUND;
    }
    if (!thread_gateway_is_rcp_connected()) return ESP_ERR_INVALID_STATE;
    if (!esp_openthread_lock_acquire(pdMS_TO_TICKS(100))) return ESP_ERR_TIMEOUT;
    otInstance *instance = esp_openthread_get_instance();
    if (instance == NULL) {
        esp_openthread_lock_release();
        return ESP_ERR_INVALID_STATE;
    }
    otIp6Address addr = {0};
    uint16_t port = 0;
    esp_err_t resolved = device_registry_resolve_address_locked(instance, type, &addr, &port);
    otError send_err = (resolved == ESP_OK)
                           ? send_unpair_request_locked(instance, type, &addr, port,
                                                        expected_joiner_id)
                           : OT_ERROR_NOT_FOUND;
    esp_openthread_lock_release();
    if (resolved != ESP_OK) return resolved;
    return send_err == OT_ERROR_NONE ? ESP_OK : ESP_FAIL;
}

static void process_node_leave(void *context, uint32_t expected_version)
{
    thread_dev_type_t type = (thread_dev_type_t)(uintptr_t)context;
    const char *name = device_registry_type_to_str(type);
    if (!device_registry_clear_if_version(type, expected_version)) {
        ESP_LOGI(TAG, "Ignoring stale leave notice for [%s]", name);
        return;
    }
    if (type == THREAD_DEV_RELAY) actuator_reset_snapshot(ACTUATOR_RELAY);
    if (type == THREAD_DEV_DIMMER) actuator_reset_snapshot(ACTUATOR_DIMMER);
    if (type == THREAD_DEV_SENSOR) sensor_client_reset_snapshot();
    if (s_report_cb != NULL) {
        const char *notice = (type == THREAD_DEV_RELAY) ? "relay:leave" :
                             (type == THREAD_DEV_DIMMER) ? "dimmer:leave" : "sensor:leave";
        s_report_cb(notice);
    }
    ESP_LOGI(TAG, "Node [%s] left Thread by local BOOT reset; registration cleared", name);
}

static void send_report_status(otInstance *instance, otMessage *request,
                               const otMessageInfo *info, const char *status)
{
    if (instance == NULL || info == NULL || status == NULL ||
        otCoapMessageGetType(request) != OT_COAP_TYPE_CONFIRMABLE) return;
    otMessage *response = otCoapNewMessage(instance, NULL);
    if (response == NULL) return;
    otError err = otCoapMessageInitResponse(response, request,
                                           OT_COAP_TYPE_ACKNOWLEDGMENT, OT_COAP_CODE_CHANGED);
    if (err == OT_ERROR_NONE) err = otCoapMessageSetPayloadMarker(response);
    if (err == OT_ERROR_NONE) err = otMessageAppend(response, status, strlen(status));
    if (err == OT_ERROR_NONE) err = otCoapSendResponse(instance, response, info);
    if (err != OT_ERROR_NONE) otMessageFree(response);
}

void thread_gateway_set_report_callback(thread_report_callback_t cb)
{
    s_report_cb = cb;
}

static void report_request_handler(void *aContext, otMessage *aMessage,
                                   const otMessageInfo *aMessageInfo)
{
    otInstance *instance = (aContext != NULL) ? (otInstance *)aContext : esp_openthread_get_instance();

    char payload[64] = {0};
    uint16_t offset = otMessageGetOffset(aMessage);
    uint16_t length = otMessageGetLength(aMessage) - offset;
    if (length > 0 && length < sizeof(payload)) {
        otMessageRead(aMessage, offset, payload, length);
        payload[length] = '\0';
    }
    char report_id[17] = {0};
    char *id_field = strstr(payload, "|id=");
    if (id_field != NULL) {
        if (strlen(id_field + 4) == 16 &&
            strspn(id_field + 4, "0123456789abcdefABCDEF") == 16) {
            memcpy(report_id, id_field + 4, 16);
        }
        *id_field = '\0';
    }
    ESP_LOGI(TAG, "Gateway CoAP received /report: '%s'", payload);

    thread_dev_type_t dev_type = THREAD_DEV_UNKNOWN;
    if (strncmp(payload, "relay:", 6) == 0) {
        dev_type = THREAD_DEV_RELAY;
    } else if (strncmp(payload, "dimmer:", 7) == 0) {
        dev_type = THREAD_DEV_DIMMER;
    } else if (strncmp(payload, "sensor", 6) == 0 || strncmp(payload, "temp:", 5) == 0) {
        dev_type = THREAD_DEV_SENSOR;
    }

    // Kiểm tra tính hợp lệ của thiết bị gửi report
    if (dev_type != THREAD_DEV_UNKNOWN) {
        char registered_id[17] = {0};
        bool has_registered_id = device_registry_get_joiner_id(dev_type, registered_id);
        bool registered = device_registry_is_type_registered(dev_type);
        const char *leave_payload = (dev_type == THREAD_DEV_RELAY) ? "relay:leave" :
                                    (dev_type == THREAD_DEV_DIMMER) ? "dimmer:leave" : "sensor:leave";
        if (strcmp(payload, leave_payload) == 0) {
            uint32_t version = 0;
            if (device_registry_match_registered_joiner(dev_type, report_id, &version) &&
                xTimerPendFunctionCall(process_node_leave, (void *)(uintptr_t)dev_type,
                                       version, 0) == pdPASS) {
                send_report_status(instance, aMessage, aMessageInfo, "accepted");
            } else {
                ESP_LOGW(TAG, "Rejected local leave for %s: missing/mismatched registered Joiner ID", leave_payload);
            }
            return;
        }
        // A node reset by its BOOT button can still have an old registration
        // on this Gateway. A finalized Joiner ID in the current scan wins over
        // that stale registration, but an ordinary heartbeat never does.
        bool valid_pairing_candidate =
            (thread_commissioner_is_scanning() || thread_commissioner_is_pairing_active()) &&
            thread_commissioner_is_current_candidate(report_id);
        if (valid_pairing_candidate) {
            ESP_LOGI(TAG, "Gateway received /report from finalized candidate (type=%d, previously_registered=%d)",
                     dev_type, registered);
            int8_t rssi = (aMessage != NULL) ? otMessageGetRss(aMessage) : -45;
            if (rssi >= 0 || rssi < -120) rssi = -45;
            if (aMessageInfo != NULL) {
                device_registry_update_candidate_ip_ram(dev_type, &aMessageInfo->mPeerAddr);
            }
            thread_commissioner_notify_report_received((commissioner_dev_type_t)dev_type,
                                                       report_id,
                                                       (aMessageInfo != NULL) ? &aMessageInfo->mPeerAddr : NULL,
                                                       rssi);
            send_report_status(instance, aMessage, aMessageInfo, "pending");
            return;
        }
        if (registered && !has_registered_id && report_id[0] != '\0') {
            esp_err_t bind_err = device_registry_set_joiner_id(dev_type, report_id);
            if (bind_err == ESP_OK) {
                has_registered_id = true;
                memcpy(registered_id, report_id, sizeof(registered_id));
            } else {
                ESP_LOGE(TAG, "Cannot bind legacy %s Joiner ID: %s",
                         device_registry_type_to_str(dev_type), esp_err_to_name(bind_err));
            }
        }
        if (!registered || !has_registered_id || strcmp(registered_id, report_id) != 0) {
                // Thiết bị này KHÔNG được đăng ký trong Gateway (hoặc chưa từng hoàn tất Joiner / vừa bị xóa)
                // -> Đẩy gói CoAP POST /unpair yêu cầu node xóa Dataset!
                ESP_LOGW(TAG, "Gateway received /report from unregistered/wrong-ID node (type=%d) -> removing", dev_type);
                // Report status alone must never erase a node. Send an
                // identity-bound /unpair to the reporting address instead.
                send_report_status(instance, aMessage, aMessageInfo, "rejected");
                if (aMessageInfo != NULL && report_id[0] != '\0') {
                    otError err = send_unpair_request_locked(instance, dev_type,
                                                              &aMessageInfo->mPeerAddr,
                                                              OT_DEFAULT_COAP_PORT,
                                                              report_id);
                    if (err != OT_ERROR_NONE) ESP_LOGW(TAG, "Ejection /unpair queue failed: %d", (int)err);
                } else {
                    ESP_LOGW(TAG, "Cannot safely unpair %s: report has no Joiner ID", device_registry_type_to_str(dev_type));
                }
                return; // Chặn hoàn toàn: Không cập nhật IP cache, không chuyển tiếp cho controller!
        }
    }

    send_report_status(instance, aMessage, aMessageInfo, "accepted");

    if (aMessageInfo != NULL && dev_type != THREAD_DEV_UNKNOWN) {
        device_registry_update_ip(dev_type, &aMessageInfo->mPeerAddr);
    }

    if (s_report_cb != NULL) {
        s_report_cb(payload);
    }
}

static esp_err_t thread_coap_server_start(void)
{
    if (!esp_openthread_lock_acquire(pdMS_TO_TICKS(500))) {
        return ESP_ERR_TIMEOUT;
    }
    otInstance *instance = esp_openthread_get_instance();
    if (instance == NULL) {
        esp_openthread_lock_release();
        return ESP_ERR_INVALID_STATE;
    }
    otError err = otCoapStart(instance, 5683);
    if (err == OT_ERROR_NONE || err == OT_ERROR_ALREADY) {
        memset(&s_report_resource, 0, sizeof(s_report_resource));
        s_report_resource.mUriPath = "report";
        s_report_resource.mHandler = report_request_handler;
        s_report_resource.mContext = instance;
        otCoapAddResource(instance, &s_report_resource);
    }
    esp_openthread_lock_release();
    if (err != OT_ERROR_NONE && err != OT_ERROR_ALREADY) {
        ESP_LOGE(TAG, "otCoapStart failed: %d", (int)err);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Gateway CoAP server ready on port 5683 (URI: /report)");
    return ESP_OK;
}

static void gateway_ot_state_changed_cb(otChangedFlags flags, void *context)
{
    otInstance *instance = (otInstance *)context;
    if (flags & (OT_CHANGED_THREAD_ROLE | OT_CHANGED_THREAD_PARTITION_ID)) {
        otDeviceRole role = otThreadGetDeviceRole(instance);
        if (flags & OT_CHANGED_THREAD_ROLE) {
            ESP_LOGI(TAG, "OpenThread Gateway role changed to: %d (%s)", (int)role, otThreadDeviceRoleToString(role));
        }
        if (role == OT_DEVICE_ROLE_CHILD || role == OT_DEVICE_ROLE_ROUTER ||
            role == OT_DEVICE_ROLE_LEADER) {
            const otExtAddress *ext_addr = otLinkGetExtendedAddress(instance);
            if (ext_addr != NULL) {
                ESP_LOGI(TAG, "[THREAD_TOPOLOGY] role=%s ext_addr=%02x%02x%02x%02x%02x%02x%02x%02x partition=0x%08lx",
                         otThreadDeviceRoleToString(role),
                         ext_addr->m8[0], ext_addr->m8[1], ext_addr->m8[2], ext_addr->m8[3],
                         ext_addr->m8[4], ext_addr->m8[5], ext_addr->m8[6], ext_addr->m8[7],
                         (unsigned long)otThreadGetPartitionId(instance));
            }
        }
    }
}

static void ot_task_worker(void *aContext)
{
    esp_openthread_platform_config_t config = {
        .radio_config = ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG(),
        .host_config  = ESP_OPENTHREAD_DEFAULT_HOST_CONFIG(),
        .port_config  = ESP_OPENTHREAD_DEFAULT_PORT_CONFIG(),
    };

    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_OPENTHREAD();
    esp_netif_t *openthread_netif = esp_netif_new(&cfg);
    if (!openthread_netif) {
        set_rcp_state(RCP_FAILED);
        xSemaphoreGive(s_ot_init_sem);
        vTaskDelete(NULL);
        return;
    }

    // Đăng ký callback an toàn: Bắt lỗi khi co-processor H2 không phản hồi
    s_rcp_uart = config.radio_config.radio_uart_config.port;
    esp_openthread_register_rcp_failure_handler(rcp_recovery_cb);
    esp_openthread_set_coprocessor_reset_failure_callback(rcp_reset_failure_cb);

    esp_err_t ot_err = esp_openthread_init(&config);
    if (ot_err != ESP_OK) {
        ESP_LOGE(TAG, "OpenThread init failed: %s", esp_err_to_name(ot_err));
        goto failed;
    }
    void *glue = esp_openthread_netif_glue_init(&config);
    if (!glue || esp_netif_attach(openthread_netif, glue) != ESP_OK) {
        ESP_LOGE(TAG, "OpenThread netif attach failed");
        if (glue) esp_openthread_netif_glue_deinit();
        goto failed;
    }

    if (!esp_openthread_lock_acquire(pdMS_TO_TICKS(500))) goto detach;
    otInstance *instance = esp_openthread_get_instance();
    bool network_started = false;
    if (instance != NULL) {
        otLoggingSetLevel(CONFIG_LOG_MAXIMUM_LEVEL >= ESP_LOG_WARN ? OT_LOG_LEVEL_WARN : OT_LOG_LEVEL_CRIT);

        otSrpServerSetEnabled(instance, true);
        otSrpServerLeaseConfig lease_cfg = {
            .mMinLease    = 30,
            .mMaxLease    = 7200,
            .mMinKeyLease = 30,
            .mMaxKeyLease = 45, // Giu Key-Lease ngan (30-45s) de du phong khi node reset mat nguon ngoai vung song
        };
        otSrpServerSetLeaseConfig(instance, &lease_cfg);
        ESP_LOGI(TAG, "OpenThread SRP Server enabled on port %u (Key-Lease: 30-45s)", (unsigned)otSrpServerGetPort(instance));

        otBorderAgentSetEnabled(instance, true);
        ESP_LOGI(TAG, "OpenThread Border Agent enabled (UDP port %u)", (unsigned)otBorderAgentGetUdpPort(instance));

        // Ưu tiên Gateway khi hình thành partition; trọng số không chiếm quyền
        // Leader của một partition mà Gateway đã tham gia với vai trò Router.
        otThreadSetLocalLeaderWeight(instance, 255);
        otSetStateChangedCallback(instance, gateway_ot_state_changed_cb, instance);

        if (otDatasetIsCommissioned(instance)) {
            ESP_LOGI(TAG, "Restoring existing Thread network dataset from NVS...");
            otError th_err = otIp6SetEnabled(instance, true);
            if (th_err == OT_ERROR_NONE) {
                th_err = otThreadSetEnabled(instance, true);
            }
            if (th_err == OT_ERROR_NONE) {
                network_started = true;
                ESP_LOGI(TAG, "Thread network restored from NVS (LeaderWeight=255)! Attaching naturally...");
            } else {
                ESP_LOGE(TAG, "Failed to restore Thread network: %d", (int)th_err);
            }
        } else {
            ESP_LOGI(TAG, "No dataset in NVS -> Generating Thread dataset (Channel 19, PAN 0xa05e)...");
            otOperationalDataset dataset;
            if (otDatasetCreateNewNetwork(instance, &dataset) == OT_ERROR_NONE) {
                static const uint8_t s_fixed_network_key[OT_NETWORK_KEY_SIZE] = {
                    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                    0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
                };
                static const otExtendedPanId s_fixed_ext_panid = {
                    .m8 = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88}
                };
                static const otMeshLocalPrefix s_fixed_mesh_local_prefix = {
                    .m8 = {0xfd, 0x00, 0x0d, 0xad, 0x00, 0x00, 0x00, 0x00}
                };

                dataset.mChannel = 19;
                dataset.mPanId = 0xa05e;
                dataset.mComponents.mIsChannelPresent = true;
                dataset.mComponents.mIsPanIdPresent = true;

                memcpy(dataset.mNetworkKey.m8, s_fixed_network_key, sizeof(s_fixed_network_key));
                dataset.mComponents.mIsNetworkKeyPresent = true;

                memcpy(dataset.mExtendedPanId.m8, s_fixed_ext_panid.m8, sizeof(s_fixed_ext_panid.m8));
                dataset.mComponents.mIsExtendedPanIdPresent = true;

                memcpy(dataset.mMeshLocalPrefix.m8, s_fixed_mesh_local_prefix.m8, sizeof(s_fixed_mesh_local_prefix.m8));
                dataset.mComponents.mIsMeshLocalPrefixPresent = true;

                const char *net_name = "OpenThread-PTIT";
                size_t name_len = strlen(net_name);
                memcpy(dataset.mNetworkName.m8, net_name, name_len);
                dataset.mNetworkName.m8[name_len] = '\0';
                dataset.mComponents.mIsNetworkNamePresent = true;

                network_started = otDatasetSetActive(instance, &dataset) == OT_ERROR_NONE &&
                                  otIp6SetEnabled(instance, true) == OT_ERROR_NONE &&
                                  otThreadSetEnabled(instance, true) == OT_ERROR_NONE;
                if (network_started) ESP_LOGI(TAG, "Thread dataset '%s' activated", net_name);
            } else {
                ESP_LOGE(TAG, "Failed to create random Thread network dataset");
            }
        }
    }
    esp_openthread_lock_release();

    // Publish availability only after all services have started, including
    // when H2 comes up after the application has already continued booting.
    ot_err = network_started ? thread_coap_server_start() : ESP_ERR_INVALID_STATE;
    if (ot_err == ESP_OK) ot_err = sensor_client_start();
    if (ot_err == ESP_OK) ot_err = actuator_client_start();
    if (ot_err == ESP_OK) ot_err = thread_commissioner_init();
    if (ot_err == ESP_OK) {
        set_rcp_state(RCP_READY);
        ESP_LOGI(TAG, "[RCP_READY] Spinel and Thread services ready");
    } else {
        set_rcp_state(RCP_FAILED);
        ESP_LOGE(TAG, "Thread services unavailable: %s", esp_err_to_name(ot_err));
    }
    xSemaphoreGive(s_ot_init_sem);
    s_in_mainloop = true;
    ot_err = esp_openthread_launch_mainloop();
    s_in_mainloop = false;
    ESP_LOGE(TAG, "OpenThread loop exited: %s", esp_err_to_name(ot_err));
detach:
    set_rcp_state(RCP_FAILED);
    esp_openthread_netif_glue_deinit();
failed:
    set_rcp_state(RCP_FAILED);
    xSemaphoreGive(s_ot_init_sem);
    esp_netif_destroy(openthread_netif);
    vTaskDelete(NULL);
}

esp_err_t thread_gateway_init(void)
{
    if (s_ot_init_sem) {
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Initializing Thread Gateway (Border Router on S3 via H2 RCP UART1 TX:18 RX:14 @ 460800)...");

    esp_vfs_eventfd_config_t eventfd_config = {
        .max_fds = 4,
    };
    esp_err_t err = esp_vfs_eventfd_register(&eventfd_config);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "eventfd register returned: %d", err);
    }

    s_ot_init_sem = xSemaphoreCreateBinaryStatic(&s_init_storage);
    if (!s_ot_init_sem) {
        ESP_LOGE(TAG, "Failed to create initialization semaphore");
        return ESP_ERR_NO_MEM;
    }

    // ot_br_main BẮT BUỘC có stack trong Internal DRAM vì OpenThread ghi NVS dataset khi cache PSRAM bị freeze
    BaseType_t ret = xTaskCreate(ot_task_worker, "ot_br_main", 8192, NULL, 5, &s_ot_worker);
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create ot_br_main task");
        vSemaphoreDelete(s_ot_init_sem);
        s_ot_init_sem = NULL;
        return ESP_FAIL;
    }

    // The semaphore has static lifetime: a later recovery cannot signal
    // a deleted object. Normal boot proceeds even if the H2 is unpowered.
    xSemaphoreTake(s_ot_init_sem, pdMS_TO_TICKS(1500));
    if (!thread_gateway_is_rcp_connected())
        ESP_LOGW(TAG, "Continuing startup without Thread; H2 not ready");
    return ESP_OK;
}

esp_err_t thread_gateway_set_relay(bool on)
{
    if (!thread_gateway_is_rcp_connected()) {
        ESP_LOGW(TAG, "Cannot control relay: Thread RCP not connected");
        return ESP_ERR_INVALID_STATE;
    }
    return actuator_set_relay(on);
}

esp_err_t thread_gateway_set_dimmer(uint8_t brightness)
{
    if (!thread_gateway_is_rcp_connected()) {
        ESP_LOGW(TAG, "Cannot control dimmer: Thread RCP not connected");
        return ESP_ERR_INVALID_STATE;
    }
    return actuator_set_brightness((int)brightness);
}

bool thread_gateway_is_attached(void)
{
    const rcp_state_t state = rcp_state();
    if (state != RCP_READY && state != RCP_RECOVERING) return false;
    bool attached = false;
    // A successful lock after recovery means Spinel has returned from its
    // synchronous reset path. A reset failure leaves the gateway offline.
    if (esp_openthread_lock_acquire(state == RCP_RECOVERING ? 0 : pdMS_TO_TICKS(50))) {
        otInstance *instance = esp_openthread_get_instance();
        if (instance != NULL) {
            otDeviceRole role = otThreadGetDeviceRole(instance);
            if (rcp_state() == RCP_RECOVERING && role != OT_DEVICE_ROLE_DISABLED) {
                set_rcp_state(RCP_READY);
                ESP_LOGI(TAG, "[RCP_READY] Spinel recovery completed");
            }
            attached = (role >= OT_DEVICE_ROLE_CHILD);
        }
        esp_openthread_lock_release();
    }
    return attached;
}

uint8_t thread_gateway_get_node_count(void)
{
    if (!thread_gateway_is_rcp_connected()) {
        return 0;
    }
    return device_registry_count_active_locked(NULL);
}

bool thread_gateway_is_relay_online(void)
{
    if (!thread_gateway_is_rcp_connected()) {
        return false;
    }
    return device_registry_is_node_online(NULL, "relay");
}

bool thread_gateway_is_dimmer_online(void)
{
    if (!thread_gateway_is_rcp_connected()) {
        return false;
    }
    return device_registry_is_node_online(NULL, "dimmer");
}

bool thread_gateway_is_sensor_online(void)
{
    if (!thread_gateway_is_rcp_connected()) {
        return false;
    }
    return device_registry_is_node_online(NULL, "sensor");
}

void thread_gateway_set_sensor_callback(sensor_callback_t cb)
{
    sensor_client_set_callback(cb);
}

void thread_gateway_set_actuator_callback(actuator_callback_t cb)
{
    actuator_client_set_callback(cb);
}

esp_err_t thread_gateway_remove_device(const char *dev_id_str)
{
    if (dev_id_str == NULL) return ESP_ERR_INVALID_ARG;
    ESP_LOGW(TAG, ">>> Removing device [%s] from Thread Gateway <<<", dev_id_str);

    thread_dev_type_t dev_type = device_registry_str_to_type(dev_id_str);
    if (dev_type == THREAD_DEV_UNKNOWN) return ESP_ERR_INVALID_ARG;

    // Remove the application registration immediately, including for an
    // offline node. A CoAP ACK is tracked separately; it cannot be assumed
    // merely because otCoapSendRequest() accepted the packet.
    esp_err_t unpair_err = send_unpair_to_registered_node(dev_type);
    if (unpair_err != ESP_OK) {
        ESP_LOGW(TAG, "Node [%s] unavailable for /unpair (%s); removal will be enforced on its next /report",
                 dev_id_str, esp_err_to_name(unpair_err));
    }
    if (dev_type == THREAD_DEV_RELAY) {
        actuator_reset_snapshot(ACTUATOR_RELAY);
    } else if (dev_type == THREAD_DEV_DIMMER) {
        actuator_reset_snapshot(ACTUATOR_DIMMER);
    } else if (dev_type == THREAD_DEV_SENSOR) {
        sensor_client_reset_snapshot();
    }

    // A later identified /report is rejected and followed by an identity-bound
    // /unpair request. Do not purge the SRP server for unrelated devices.
    device_registry_clear_cache(dev_id_str);
    ESP_LOGI(TAG, "Device [%s] removed from registry", dev_id_str);
    return ESP_OK;
}

esp_err_t thread_gateway_eject_candidate(commissioner_dev_type_t comm_type,
                                         const otIp6Address *peer_addr,
                                         const char *joiner_id)
{
    if (!thread_gateway_is_rcp_connected() || joiner_id == NULL || strlen(joiner_id) != 16) {
        return ESP_ERR_INVALID_ARG;
    }

    // Nếu node từng đăng ký trước đó rồi bị reset cục bộ ngoài vùng sóng và nay người dùng bấm Hủy,
    // gỡ luôn bản ghi cũ khớp cùng Joiner ID để lần /report kế tiếp cũng bị từ chối sạch sẽ.
    for (int i = 0; i < THREAD_DEV_COUNT; i++) {
        uint32_t ver = 0;
        thread_dev_type_t t = (thread_dev_type_t)i;
        if (device_registry_match_registered_joiner(t, joiner_id, &ver)) {
            ESP_LOGW(TAG, "Clearing stale registration for rejected re-pairing candidate [%s] (%s)",
                     device_registry_type_to_str(t), joiner_id);
            process_node_leave((void *)(uintptr_t)t, ver);
        }
    }

    thread_dev_type_t dev_type = (comm_type == COMMISSIONER_DEV_RELAY)  ? THREAD_DEV_RELAY :
                                 (comm_type == COMMISSIONER_DEV_DIMMER) ? THREAD_DEV_DIMMER :
                                 (comm_type == COMMISSIONER_DEV_SENSOR) ? THREAD_DEV_SENSOR :
                                                                          THREAD_DEV_UNKNOWN;

    otIp6Address target_ip = {0};
    bool has_target_ip = false;
    if (peer_addr != NULL && !otIp6IsAddressUnspecified(peer_addr)) {
        target_ip = *peer_addr;
        has_target_ip = true;
    }

    if (!esp_openthread_lock_acquire(pdMS_TO_TICKS(500))) {
        return ESP_ERR_TIMEOUT;
    }
    otInstance *instance = esp_openthread_get_instance();
    otError send_err = OT_ERROR_NOT_FOUND;
    if (instance != NULL) {
        if (!has_target_ip && dev_type != THREAD_DEV_UNKNOWN) {
            uint16_t port = 0;
            if (device_registry_resolve_address_locked(instance, dev_type, &target_ip, &port) == ESP_OK) {
                has_target_ip = true;
            }
        }
        if (has_target_ip) {
            send_err = send_unpair_request_locked(instance, dev_type, &target_ip,
                                                  OT_DEFAULT_COAP_PORT, joiner_id);
        }
    }
    esp_openthread_lock_release();

    if (send_err == OT_ERROR_NONE) {
        ESP_LOGW(TAG, ">>> Sent immediate /unpair ejection to rejected/unapproved candidate [%s] <<<", joiner_id);
        return ESP_OK;
    }
    ESP_LOGI(TAG, "Candidate [%s] has not reported unicast IP yet (err=%d); will auto-eject on its first /report",
             joiner_id, (int)send_err);
    return ESP_ERR_NOT_FOUND;
}
