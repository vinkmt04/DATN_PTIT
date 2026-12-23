/*
 * THREAD COMMISSIONER MODULE - thread_gateway
 *
 * Quản lý cửa sổ ghép nối 60 giây (OpenThread Commissioner chuẩn Thread 1.1/1.3 MeshCoP),
 * tiếp nhận Joiner trực tiếp hoặc qua Joiner Router đa chặng, hiển thị đúng loại thiết bị
 * trên thẻ phê duyệt, xác minh vòng khứ hồi CoAP hai chiều trước khi lưu NVS và chủ động
 * trục xuất (/unpair) ứng viên nếu người dùng bấm Hủy hoặc hết hạn mà không phê duyệt.
 */

#include "thread_commissioner.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"

#include "openthread/instance.h"
#include "openthread/commissioner.h"
#include "openthread/coap.h"
#include "openthread/thread.h"
#include "openthread/thread_ftd.h"
#include "openthread/ip6.h"
#include "openthread/link.h"
#include "openthread/netdata.h"
#include "openthread/udp.h"

#include "device_registry.h"
#include "actuator_client.h"
#include "sensor_client.h"
#include "thread_gateway.h"

#define TAG "THREAD_COMM"
#define COMMISSIONER_UNIVERSAL_PSKD        "DATN2026"
#define COMMISSIONER_ACTIVATION_TIMEOUT_MS 45000LL
#define COMMISSIONER_LEADER_HEAL_DELAY_MS  6000LL
#define COMMISSIONER_RETRY_INTERVAL_MS     2000LL
#define COMMISSIONER_NETDATA_RETRY_MS      5000LL
#define COMMISSIONER_CARD_FALLBACK_MS      5000LL
#define COMMISSIONER_STALE_CANDIDATE_MS    10000LL
#define COMMISSIONER_VERIFY_TIMEOUT_MS     25000LL
#define COMMISSIONER_PAIRING_VERIFY_SEC    60U
#define COMMISSIONER_JOINER_GRACE_SEC      5U

static TaskHandle_t                  s_comm_task_handle = NULL;
static volatile bool                 s_scanning = false;
static volatile bool                 s_commissioner_ready = false;
static volatile bool                 s_commissioner_was_active = false;
static bool                          s_leader_heal_attempted = false;
static uint32_t                      s_scan_duration_sec = 60;
static uint32_t                      s_remaining_sec = 0;
static int64_t                       s_scan_deadline_ms = 0;

static commissioner_discovery_cb_t   s_discovery_cb = NULL;
static commissioner_pair_result_cb_t s_pair_result_cb = NULL;

static char                          s_approving_id_str[32] = {0};
static char                          s_discovered_id_str[17] = {0};
static char                          s_finalized_id_str[17] = {0};
static char                          s_reported_id_str[17] = {0};

static volatile bool                 s_joiner_finalized = false;
static int64_t                       s_finalized_at_ms = 0;
static volatile bool                 s_card_shown = false;
static volatile commissioner_dev_type_t s_shown_card_type = COMMISSIONER_DEV_UNKNOWN;
static volatile commissioner_dev_type_t s_reported_pairing_type = COMMISSIONER_DEV_UNKNOWN;
static otIp6Address                  s_candidate_peer_addr = {0};
static volatile bool                 s_has_candidate_peer = false;
static volatile int8_t               s_candidate_rssi = -45;
static volatile bool                 s_candidate_committed = false;

static volatile bool                 s_pairing_active = false;
static int64_t                       s_approve_started_ms = 0;
static bool                          s_coap_probe_sent = false;
static int64_t                       s_probe_start_ms = 0;
static int64_t                       s_probe_send_time_ms = 0;
static volatile bool                 s_discovery_pending = false;
static thread_dev_type_t             s_probing_type = THREAD_DEV_UNKNOWN;

static uint8_t                       s_commissioner_start_attempts = 0;
static int64_t                       s_activation_started_ms = 0;
static int64_t                       s_next_commissioner_retry_ms = 0;
static volatile bool                 s_joiner_permission_requested = false;
static volatile bool                 s_cleanup_pending = false;

static volatile bool                 s_eject_pending = false;
static commissioner_dev_type_t       s_eject_type = COMMISSIONER_DEV_UNKNOWN;
static otIp6Address                  s_eject_peer_addr = {0};
static bool                          s_has_eject_peer = false;
static char                          s_eject_id_str[17] = {0};

// Quan sát đường gói tin Joiner Discovery & UDP 1000 mà không nuốt gói của Joiner Router.
static bool                          s_joiner_udp_observer_added = false;
static uint32_t                      s_joiner_udp_packets = 0;
static uint32_t                      s_joiner_discovery_requests = 0;
static bool                          s_scan_path_logged = false;

static inline void comm_wake_worker(void)
{
    if (s_comm_task_handle != NULL) {
        xTaskNotifyGive(s_comm_task_handle);
    }
}

static const char *friendly_dev_name(commissioner_dev_type_t type)
{
    switch (type) {
        case COMMISSIONER_DEV_RELAY:  return "Công tắc Relay";
        case COMMISSIONER_DEV_DIMMER: return "Đèn Dimmer";
        case COMMISSIONER_DEV_SENSOR: return "Cảm biến DHT11";
        default:                      return "Thiết bị Thread";
    }
}

static void joiner_discovery_observer(const otThreadDiscoveryRequestInfo *info, void *context)
{
    (void)context;
    if (info != NULL && info->mIsJoiner && s_joiner_discovery_requests < UINT32_MAX) {
        s_joiner_discovery_requests++;
    }
}

static bool joiner_udp_observer(void *context, const otMessage *message,
                                const otMessageInfo *info)
{
    (void)context;
    (void)message;
    if (info->mSockPort == 1000 && s_joiner_udp_packets < UINT32_MAX) {
        s_joiner_udp_packets++;
    }
    return false;
}

static otUdpReceiver s_joiner_udp_receiver = {
    .mHandler = joiner_udp_observer,
    .mContext = NULL,
};

// Caller holds the OpenThread lock (or runs in its callback).
static void log_joiner_path(otInstance *instance, const char *stage)
{
    if (LOG_LOCAL_LEVEL < ESP_LOG_INFO) return;
    otCommissioningDataset dataset = {0};
    otNetDataGetCommissioningDataset(instance, &dataset);
    bool joining_allowed = false;
    if (dataset.mIsSteeringDataSet) {
        for (uint8_t i = 0; i < dataset.mSteeringData.mLength; ++i) {
            joining_allowed |= (dataset.mSteeringData.m8[i] != 0);
        }
    }
    ESP_LOGI(TAG, "[JOINER_PATH] %s: channel=%u pan=0x%04x commissioner=%d locator=%d/0x%04x steering=%d len=%u allows_join=%d discovery_rx=%lu udp1000_rx=%lu",
             stage, (unsigned)otLinkGetChannel(instance), (unsigned)otLinkGetPanId(instance),
             (int)otCommissionerGetState(instance), (int)dataset.mIsLocatorSet,
             (unsigned)(dataset.mIsLocatorSet ? dataset.mLocator : 0),
             (int)dataset.mIsSteeringDataSet, (unsigned)dataset.mSteeringData.mLength,
             (int)joining_allowed, (unsigned long)s_joiner_discovery_requests,
             (unsigned long)s_joiner_udp_packets);
}

static bool joiner_permission_visible(otInstance *instance)
{
    otCommissioningDataset dataset = {0};
    otNetDataGetCommissioningDataset(instance, &dataset);
    if (!dataset.mIsSteeringDataSet || dataset.mSteeringData.mLength == 0) return false;
    for (uint8_t i = 0; i < dataset.mSteeringData.mLength; ++i) {
        if (dataset.mSteeringData.m8[i] != 0xff) return false;
    }
    return true;
}

// Caller holds the OpenThread lock.
static void log_pairing_leader_route(otInstance *instance, const char *stage)
{
    if (LOG_LOCAL_LEVEL < ESP_LOG_INFO) return;
    otLeaderData leader = {0};
    otRouterInfo route = {0};
    otError leader_err = otThreadGetLeaderData(instance, &leader);
    otError route_err = leader_err == OT_ERROR_NONE
                            ? otThreadGetRouterInfo(instance, leader.mLeaderRouterId, &route)
                            : leader_err;
    ESP_LOGI(TAG, "[PAIR_LEADER_ROUTE] %s role=%s own_rloc=0x%04x partition=0x%08lx leader_err=%d leader_id=%u weight=%u route_err=%d route_rloc=0x%04x next_hop=%u cost=%u link=%d age=%u",
             stage, otThreadDeviceRoleToString(otThreadGetDeviceRole(instance)),
             (unsigned)otThreadGetRloc16(instance),
             (unsigned long)otThreadGetPartitionId(instance), (int)leader_err,
             (unsigned)leader.mLeaderRouterId, (unsigned)leader.mWeighting,
             (int)route_err, (unsigned)route.mRloc16, (unsigned)route.mNextHop,
             (unsigned)route.mPathCost, (int)route.mLinkEstablished, (unsigned)route.mAge);
}

static void commissioner_state_changed_cb(otCommissionerState state, void *context);
static void commissioner_joiner_event_cb(otCommissionerJoinerEvent event,
                                         const otJoinerInfo *info,
                                         const otExtAddress *joiner_id,
                                         void *context);
static commissioner_dev_type_t thread_commissioner_poll_joined_device(void);

void thread_commissioner_set_discovery_callback(commissioner_discovery_cb_t cb)
{
    s_discovery_cb = cb;
}

void thread_commissioner_set_pair_result_callback(commissioner_pair_result_cb_t cb)
{
    s_pair_result_cb = cb;
}

bool thread_commissioner_is_scanning(void)
{
    return s_scanning;
}

bool thread_commissioner_is_ready(void)
{
    return s_commissioner_ready;
}

bool thread_commissioner_is_pairing_active(void)
{
    return s_pairing_active;
}

static void finish_commissioner_cleanup(void)
{
    if (!s_cleanup_pending) return;
    if (!esp_openthread_lock_acquire(pdMS_TO_TICKS(150))) return;
    if (s_cleanup_pending && !s_scanning && !s_pairing_active) {
        otInstance *instance = esp_openthread_get_instance();
        if (instance != NULL) {
            log_joiner_path(instance, "close");
            otThreadSetDiscoveryRequestCallback(instance, NULL, NULL);
            if (s_joiner_udp_observer_added) {
                otUdpRemoveReceiver(instance, &s_joiner_udp_receiver);
                s_joiner_udp_observer_added = false;
            }
            if (otCommissionerGetState(instance) == OT_COMMISSIONER_STATE_ACTIVE) {
                otCommissionerRemoveJoiner(instance, NULL);
            }
            otError stop_err = otCommissionerStop(instance);
            ESP_LOGI(TAG, "Pairing Commissioner stopped (result=%d)", (int)stop_err);
        }
        s_cleanup_pending = false;
        ESP_LOGI(TAG, "Pairing scan window closed (Wildcard Joiner CLOSED)");
    }
    esp_openthread_lock_release();
}

static void comm_worker_step(void)
{
    if (!thread_gateway_is_rcp_connected()) {
        if (s_scanning || s_pairing_active) {
            commissioner_pair_result_cb_t cb = s_pair_result_cb;
            thread_commissioner_stop();
            if (cb) cb(false, NULL);
        }
        return;
    }
    // 1. Trục xuất ứng viên bị bấm Hủy / hết hạn chưa duyệt trước khi đóng hoàn toàn
    if (s_eject_pending) {
        commissioner_dev_type_t ej_type = s_eject_type;
        otIp6Address ej_peer = s_eject_peer_addr;
        bool has_peer = s_has_eject_peer;
        char ej_id[17] = {0};
        memcpy(ej_id, s_eject_id_str, sizeof(ej_id));
        s_eject_pending = false;
        s_eject_id_str[0] = '\0';
        s_has_eject_peer = false;
        s_eject_type = COMMISSIONER_DEV_UNKNOWN;

        if (ej_id[0] != '\0') {
            thread_gateway_eject_candidate(ej_type, has_peer ? &ej_peer : NULL, ej_id);
        }
    }

    // 2. Dọn dẹp Commissioner khi phiên quét đã đóng
    if (s_cleanup_pending && !s_scanning && !s_pairing_active) {
        finish_commissioner_cleanup();
        if (!s_scanning && !s_pairing_active) return;
    }

    int64_t now_ms = esp_timer_get_time() / 1000;

    // 3. Duy trì trạng thái OpenThread Commissioner & Steering Data trong suốt phiên quét/duyệt
    if (s_scanning || s_pairing_active) {
        otCommissionerState state = OT_COMMISSIONER_STATE_DISABLED;
        bool state_known = false;

        if (esp_openthread_lock_acquire(pdMS_TO_TICKS(60))) {
            otInstance *instance = esp_openthread_get_instance();
            if (instance != NULL) {
                state = otCommissionerGetState(instance);
                state_known = true;
                otDeviceRole role = otThreadGetDeviceRole(instance);

                if (s_commissioner_ready && !s_scan_path_logged) {
                    log_joiner_path(instance, "active");
                    s_scan_path_logged = true;
                }

                // Tự phục hồi vai trò Leader nếu Leader cũ bị rút điện/reset làm kẹt Petition hoặc rớt Keep-Alive 25s
                if (state != OT_COMMISSIONER_STATE_ACTIVE &&
                    !s_leader_heal_attempted &&
                    role >= OT_DEVICE_ROLE_CHILD &&
                    role != OT_DEVICE_ROLE_LEADER &&
                    (s_commissioner_was_active ||
                     (now_ms - s_activation_started_ms >= COMMISSIONER_LEADER_HEAL_DELAY_MS))) {
                    log_pairing_leader_route(instance, "self_heal_leader");
                    otError heal_err = otThreadBecomeLeader(instance);
                    s_leader_heal_attempted = true;
                    s_next_commissioner_retry_ms = now_ms + 350;
                    ESP_LOGW(TAG, "[PAIR_SELF_HEAL] Former Leader unreachable -> Gateway promoted to Leader (err=%d)",
                             (int)heal_err);
                } else if (state == OT_COMMISSIONER_STATE_DISABLED &&
                           now_ms >= s_next_commissioner_retry_ms &&
                           role >= OT_DEVICE_ROLE_CHILD) {
                    otError err = otCommissionerStart(instance, commissioner_state_changed_cb,
                                                      commissioner_joiner_event_cb, NULL);
                    if (s_commissioner_start_attempts < UINT8_MAX) s_commissioner_start_attempts++;
                    s_next_commissioner_retry_ms = now_ms + COMMISSIONER_RETRY_INTERVAL_MS;
                    ESP_LOGW(TAG, "Commissioner inactive during scan: petition attempt %u (result=%d)",
                             s_commissioner_start_attempts, (int)err);
                } else if (state == OT_COMMISSIONER_STATE_ACTIVE) {
                    s_commissioner_was_active = true;
                    bool visible = joiner_permission_visible(instance);
                    if (s_joiner_permission_requested && visible) {
                        if (!s_commissioner_ready) {
                            s_commissioner_ready = true;
                            if (s_scan_deadline_ms == 0) {
                                s_scan_deadline_ms = now_ms + (int64_t)s_scan_duration_sec * 1000LL;
                            }
                            ESP_LOGI(TAG, "[PAIR_READY] Commissioner ACTIVE, wildcard steering data visible, %lus window started",
                                     (unsigned long)s_scan_duration_sec);
                        }
                    } else if (s_discovery_pending || s_pairing_active || s_joiner_finalized) {
                        // Không ghi đè Steering Data khi Joiner đang bắt tay hoặc đang xác minh CoAP.
                    } else {
                        if (s_commissioner_ready) {
                            log_joiner_path(instance, "permission_lost");
                            s_activation_started_ms = now_ms;
                        }
                        s_commissioner_ready = false;
                        if (now_ms >= s_next_commissioner_retry_ms) {
                            uint32_t grant_sec = (s_remaining_sec > 0 ? s_remaining_sec : s_scan_duration_sec) +
                                                 COMMISSIONER_PAIRING_VERIFY_SEC + COMMISSIONER_JOINER_GRACE_SEC;
                            otError err = otCommissionerAddJoiner(instance, NULL,
                                                                  COMMISSIONER_UNIVERSAL_PSKD,
                                                                  grant_sec);
                            s_joiner_permission_requested = (err == OT_ERROR_NONE);
                            s_next_commissioner_retry_ms = now_ms +
                                (err == OT_ERROR_NONE ? COMMISSIONER_NETDATA_RETRY_MS
                                                      : COMMISSIONER_RETRY_INTERVAL_MS);
                            ESP_LOGW(TAG, "Commissioner ACTIVE; installing Joiner permission (result=%d)", (int)err);
                        }
                    }
                }
            }
            esp_openthread_lock_release();
        }

        if (state_known && !s_commissioner_ready && !s_pairing_active && !s_joiner_finalized &&
            (now_ms - s_activation_started_ms >= COMMISSIONER_ACTIVATION_TIMEOUT_MS)) {
            if (esp_openthread_lock_acquire(pdMS_TO_TICKS(100))) {
                otInstance *instance = esp_openthread_get_instance();
                if (instance != NULL) log_pairing_leader_route(instance, "petition_timeout");
                esp_openthread_lock_release();
            }
            ESP_LOGE(TAG, "Commissioner/Joiner permission not ready within %lldms (state=%d); aborting scan",
                     COMMISSIONER_ACTIVATION_TIMEOUT_MS, (int)state);
            commissioner_pair_result_cb_t cb = s_pair_result_cb;
            thread_commissioner_stop();
            if (cb != NULL) cb(false, NULL);
            return;
        }
    }

    // 4. Nếu Joiner đã Finalize > 5.0s mà gói /report định danh chưa kịp tới, mới hiện thẻ fallback
    //    (bình thường node đã sửa race s_pairing_in_progress sẽ gửi /report trong <1s nên thẻ hiện thẳng tên chuẩn ngay từ đầu).
    if (s_scanning && !s_pairing_active && s_joiner_finalized && !s_card_shown &&
        s_finalized_at_ms > 0 && (now_ms - s_finalized_at_ms >= COMMISSIONER_CARD_FALLBACK_MS)) {
        s_card_shown = true;
        s_shown_card_type = s_reported_pairing_type;
        if (s_discovery_cb != NULL) {
            s_discovery_cb(s_shown_card_type, friendly_dev_name(s_shown_card_type),
                           s_finalized_id_str, s_candidate_rssi);
        }
    }

    // 5. Cập nhật đồng hồ đếm ngược 60s theo thời gian thực monotonic
    if (s_commissioner_ready && s_scan_deadline_ms > 0) {
        if (now_ms < s_scan_deadline_ms) {
            s_remaining_sec = (uint32_t)((s_scan_deadline_ms - now_ms + 999) / 1000);
        } else {
            s_remaining_sec = 0;
            if (s_scanning && !s_pairing_active) {
                ESP_LOGI(TAG, "Pairing window expired (60s)");
                thread_commissioner_stop();
                return;
            }
        }
    }

    // 6. Khi người dùng đã bấm Duyệt (✔), xác minh vòng khứ hồi CoAP hai chiều và lưu Registry NVS
    if (s_pairing_active) {
        commissioner_dev_type_t dev_type = thread_commissioner_poll_joined_device();
        if (dev_type != COMMISSIONER_DEV_UNKNOWN) {
            s_pairing_active = false;
            s_candidate_committed = true;
            const char *type_str = (dev_type == COMMISSIONER_DEV_RELAY)  ? "relay" :
                                   (dev_type == COMMISSIONER_DEV_DIMMER) ? "dimmer" : "sensor";
            ESP_LOGI(TAG, ">>> Pairing SUCCESS: Node verified as '%s' (after %lld ms) <<<",
                     type_str, (long long)(now_ms - s_approve_started_ms));
            commissioner_pair_result_cb_t cb = s_pair_result_cb;
            thread_commissioner_stop();
            if (cb != NULL) {
                cb(true, type_str);
            }
            return;
        }

        if (now_ms - s_approve_started_ms >= COMMISSIONER_VERIFY_TIMEOUT_MS) {
            s_pairing_active = false;
            ESP_LOGW(TAG, ">>> Pairing TIMEOUT after %lld ms! No verified CoAP probe response <<<",
                     (long long)(now_ms - s_approve_started_ms));
            commissioner_pair_result_cb_t cb = s_pair_result_cb;
            thread_commissioner_stop();
            if (cb != NULL) {
                cb(false, NULL);
            }
            return;
        }
    }
}

static void comm_worker_task(void *arg)
{
    (void)arg;
    for (;;) {
        bool active = s_scanning || s_pairing_active || s_cleanup_pending || s_eject_pending;
        ulTaskNotifyTake(pdTRUE, active ? pdMS_TO_TICKS(250) : portMAX_DELAY);
        comm_worker_step();
    }
}

static void commissioner_state_changed_cb(otCommissionerState aState, void *aContext)
{
    (void)aContext;
    if (aState != OT_COMMISSIONER_STATE_ACTIVE) {
        if (s_commissioner_ready) s_activation_started_ms = esp_timer_get_time() / 1000;
        s_commissioner_ready = false;
        s_joiner_permission_requested = false;
    } else {
        s_commissioner_was_active = true;
    }

    const char *state_str = (aState == OT_COMMISSIONER_STATE_ACTIVE)   ? "ACTIVE" :
                            (aState == OT_COMMISSIONER_STATE_PETITION) ? "PETITIONING" : "DISABLED";
    ESP_LOGI(TAG, "Commissioner state changed: %d (%s), scan=%d pairing=%d finalized=%d remaining=%lu",
             (int)aState, state_str, (int)s_scanning, (int)s_pairing_active,
             (int)s_joiner_finalized, (unsigned long)s_remaining_sec);

    if (aState == OT_COMMISSIONER_STATE_DISABLED && (s_scanning || s_pairing_active) &&
        !s_cleanup_pending) {
        otInstance *instance = esp_openthread_get_instance();
        if (instance != NULL) {
            log_pairing_leader_route(instance, "commissioner_lost");
            log_joiner_path(instance, "commissioner_lost");
        }
        s_next_commissioner_retry_ms = esp_timer_get_time() / 1000 + 200;
    }

    if (aState == OT_COMMISSIONER_STATE_ACTIVE) {
        otInstance *instance = esp_openthread_get_instance();
        if (instance != NULL) {
            if ((s_scanning || s_pairing_active) && !s_cleanup_pending) {
                uint32_t grant_sec = (s_remaining_sec > 0 ? s_remaining_sec : s_scan_duration_sec) +
                                     COMMISSIONER_PAIRING_VERIFY_SEC + COMMISSIONER_JOINER_GRACE_SEC;
                otError add_err = otCommissionerAddJoiner(instance, NULL, COMMISSIONER_UNIVERSAL_PSKD, grant_sec);
                if (add_err == OT_ERROR_NONE) {
                    s_joiner_permission_requested = true;
                    s_next_commissioner_retry_ms = esp_timer_get_time() / 1000 + COMMISSIONER_NETDATA_RETRY_MS;
                    ESP_LOGI(TAG, ">>> COMMISSIONER ACTIVE: Đã yêu cầu mở Wildcard Joiner (PSKd='%s', grant=%lu s) <<<",
                             COMMISSIONER_UNIVERSAL_PSKD, (unsigned long)grant_sec);
                } else {
                    ESP_LOGE(TAG, "otCommissionerAddJoiner thất bại trong callback: %d", (int)add_err);
                    s_next_commissioner_retry_ms = esp_timer_get_time() / 1000 + COMMISSIONER_RETRY_INTERVAL_MS;
                }
            } else {
                otCommissionerRemoveJoiner(instance, NULL);
            }
        }
    }
    comm_wake_worker();
}

bool thread_commissioner_is_current_candidate(const char *joiner_id)
{
    return joiner_id != NULL && strlen(joiner_id) == 16 &&
           s_joiner_finalized && strcmp(joiner_id, s_finalized_id_str) == 0 &&
           (s_scanning || s_pairing_active);
}

void thread_commissioner_notify_report_received(commissioner_dev_type_t type,
                                                const char *joiner_id,
                                                const otIp6Address *peer_addr,
                                                int8_t rssi)
{
    if (!thread_commissioner_is_current_candidate(joiner_id)) {
        return;
    }

    s_reported_pairing_type = type;
    memcpy(s_reported_id_str, joiner_id, 17);
    if (peer_addr != NULL && !otIp6IsAddressUnspecified(peer_addr)) {
        s_candidate_peer_addr = *peer_addr;
        s_has_candidate_peer = true;
    }
    if (rssi < 0 && rssi >= -120) {
        s_candidate_rssi = rssi;
    }
    device_registry_set_pairing_probe((thread_dev_type_t)type, true);
    ESP_LOGI(TAG, "Candidate [%s] identified via /report as '%s' (type=%d, rssi=%d dBm)",
             joiner_id, friendly_dev_name(type), (int)type, (int)s_candidate_rssi);

    // Hiển thị ngay (hoặc nâng cấp tên thiết bị thật trên) thẻ phê duyệt nếu người dùng chưa bấm Duyệt
    if (s_scanning && !s_pairing_active && s_discovery_cb != NULL &&
        (!s_card_shown || s_shown_card_type != type)) {
        s_card_shown = true;
        s_shown_card_type = type;
        s_discovery_cb(type, friendly_dev_name(type), s_finalized_id_str, s_candidate_rssi);
    }

    comm_wake_worker();
}

static commissioner_dev_type_t thread_commissioner_poll_joined_device(void)
{
    if (!esp_openthread_lock_acquire(pdMS_TO_TICKS(100))) {
        return COMMISSIONER_DEV_UNKNOWN;
    }

    otInstance *instance = esp_openthread_get_instance();
    if (instance == NULL) {
        esp_openthread_lock_release();
        return COMMISSIONER_DEV_UNKNOWN;
    }

    thread_dev_type_t matched_type = THREAD_DEV_UNKNOWN;
    otIp6Address addr = {0};
    uint16_t port = 0;

    if (!s_joiner_finalized) {
        s_probe_start_ms = 0;
    }

    if (s_joiner_finalized &&
        strcmp(s_approving_id_str, s_finalized_id_str) == 0 &&
        strcmp(s_reported_id_str, s_finalized_id_str) == 0 &&
        s_reported_pairing_type != COMMISSIONER_DEV_UNKNOWN) {
        thread_dev_type_t t = (thread_dev_type_t)s_reported_pairing_type;
        if (device_registry_resolve_address_locked(instance, t, &addr, &port) == ESP_OK) {
            matched_type = t;
        } else if (s_has_candidate_peer) {
            addr = s_candidate_peer_addr;
            port = OT_DEFAULT_COAP_PORT;
            matched_type = t;
        }
    }

    esp_openthread_lock_release();

    if (matched_type == THREAD_DEV_UNKNOWN) {
        return COMMISSIONER_DEV_UNKNOWN;
    }

    int64_t now_ms = esp_timer_get_time() / 1000;

    if (!s_coap_probe_sent || s_probing_type != matched_type) {
        if (s_probing_type != THREAD_DEV_UNKNOWN && s_probing_type != matched_type) {
            device_registry_set_pairing_probe(s_probing_type, false);
        }
        s_probing_type = matched_type;
        s_coap_probe_sent = true;
        s_probe_start_ms = now_ms;
        s_probe_send_time_ms = now_ms;
        device_registry_set_pairing_probe(matched_type, true);

        ESP_LOGI(TAG, "Sending CoAP GET verification probe to approved candidate '%s'...",
                 device_registry_type_to_str(matched_type));

        if (matched_type == THREAD_DEV_RELAY) {
            actuator_read_relay();
        } else if (matched_type == THREAD_DEV_DIMMER) {
            actuator_read_brightness();
        } else if (matched_type == THREAD_DEV_SENSOR) {
            sensor_client_poll_now();
        }
        return COMMISSIONER_DEV_UNKNOWN;
    }

    bool coap_confirmed = false;
    if (matched_type == THREAD_DEV_RELAY) {
        actuator_snapshot_t snap = {0};
        actuator_get_snapshot(ACTUATOR_RELAY, &snap);
        if (snap.has_last_get_peer && snap.last_get_response_ms >= s_probe_start_ms &&
            memcmp(&snap.last_get_peer, &addr, sizeof(addr)) == 0) {
            coap_confirmed = true;
            ESP_LOGI(TAG, ">>> Relay CoAP Round-Trip CONFIRMED (val=%d, RTT=%lld ms)! <<<",
                     snap.confirmed_value, (long long)(snap.last_get_response_ms - s_probe_start_ms));
        } else if (now_ms - s_probe_send_time_ms >= 1200) {
            actuator_read_relay();
            s_probe_send_time_ms = now_ms;
        }
    } else if (matched_type == THREAD_DEV_DIMMER) {
        actuator_snapshot_t snap = {0};
        actuator_get_snapshot(ACTUATOR_DIMMER, &snap);
        if (snap.has_last_get_peer && snap.last_get_response_ms >= s_probe_start_ms &&
            memcmp(&snap.last_get_peer, &addr, sizeof(addr)) == 0) {
            coap_confirmed = true;
            ESP_LOGI(TAG, ">>> Dimmer CoAP Round-Trip CONFIRMED (bri=%d%%, RTT=%lld ms)! <<<",
                     snap.confirmed_value, (long long)(snap.last_get_response_ms - s_probe_start_ms));
        } else if (now_ms - s_probe_send_time_ms >= 1200) {
            actuator_read_brightness();
            s_probe_send_time_ms = now_ms;
        }
    } else if (matched_type == THREAD_DEV_SENSOR) {
        sensor_client_data_t snap = {0};
        sensor_client_get_snapshot(&snap);
        if (snap.has_last_coap_peer &&
            snap.last_coap_response_ms >= s_probe_start_ms &&
            memcmp(&snap.last_coap_peer, &addr, sizeof(addr)) == 0) {
            coap_confirmed = true;
            ESP_LOGI(TAG, ">>> Sensor CoAP GET Round-Trip CONFIRMED (valid_sample=%d, Temp=%.1f C, Hum=%.1f %%, RTT=%lld ms)! <<<",
                     (int)snap.has_valid_sample, snap.temperature_c, snap.humidity_pct,
                     (long long)(snap.last_coap_response_ms - s_probe_start_ms));
        } else if (now_ms - s_probe_send_time_ms >= 1200) {
            sensor_client_poll_now();
            s_probe_send_time_ms = now_ms;
        }
    }

    if (!coap_confirmed) {
        return COMMISSIONER_DEV_UNKNOWN;
    }

    const char *type_str = device_registry_type_to_str(matched_type);
    ESP_LOGI(TAG, ">>> Device [%s] verified via Joiner ID + CoAP round-trip; committing to NVS registry <<<", type_str);

    esp_err_t save_err = device_registry_register_verified(matched_type, s_approving_id_str);
    if (save_err != ESP_OK) {
        ESP_LOGE(TAG, "Verified node %s could not be registered: %s",
                 type_str, esp_err_to_name(save_err));
        return COMMISSIONER_DEV_UNKNOWN;
    }
    device_registry_set_pairing_probe(matched_type, false);

    return (commissioner_dev_type_t)matched_type;
}

static void commissioner_joiner_event_cb(otCommissionerJoinerEvent aEvent,
                                         const otJoinerInfo       *aJoinerInfo,
                                         const otExtAddress       *aJoinerId,
                                         void                     *aContext)
{
    (void)aJoinerInfo;
    (void)aContext;

    char id_str[24] = "unknown";
    if (aJoinerId != NULL) {
        snprintf(id_str, sizeof(id_str), "%02x%02x%02x%02x%02x%02x%02x%02x",
                 aJoinerId->m8[0], aJoinerId->m8[1], aJoinerId->m8[2], aJoinerId->m8[3],
                 aJoinerId->m8[4], aJoinerId->m8[5], aJoinerId->m8[6], aJoinerId->m8[7]);
    }

    ESP_LOGI(TAG, "Joiner Event %d from [%s]", (int)aEvent, id_str);

    // Chỉ xác lập ứng viên sau khi vượt qua xác thực DTLS PSKd & JoinerFinalize (Event 2)
    // để tuyệt đối không hiện thẻ ảo khi bắt tay chưa hoàn tất.
    if (aEvent == OT_COMMISSIONER_JOINER_FINALIZE) {
        if ((!s_scanning && !s_pairing_active) || aJoinerId == NULL) return;

        int64_t now_ms = esp_timer_get_time() / 1000;
        if (s_pairing_active) {
            if (strcmp(id_str, s_approving_id_str) != 0) return;
        } else if (s_discovery_pending && strcmp(id_str, s_discovered_id_str) != 0) {
            bool prev_stale = (s_reported_id_str[0] == '\0') &&
                              (s_finalized_at_ms > 0) &&
                              (now_ms - s_finalized_at_ms >= COMMISSIONER_STALE_CANDIDATE_MS);
            if (!prev_stale) {
                ESP_LOGW(TAG, "Ignoring concurrent Joiner [%s] while candidate [%s] awaits user approval",
                         id_str, s_discovered_id_str);
                return;
            }
            ESP_LOGW(TAG, "Replacing unresponsive candidate [%s] with new finalized Joiner [%s]",
                     s_discovered_id_str, id_str);
        }

        bool is_new_id = (strcmp(id_str, s_finalized_id_str) != 0);
        s_discovery_pending = true;
        snprintf(s_discovered_id_str, sizeof(s_discovered_id_str), "%s", id_str);
        snprintf(s_finalized_id_str, sizeof(s_finalized_id_str), "%s", id_str);
        s_joiner_finalized = true;
        s_finalized_at_ms = now_ms;
        s_coap_probe_sent = false;

        if (is_new_id) {
            s_card_shown = false;
            s_shown_card_type = COMMISSIONER_DEV_UNKNOWN;
            s_reported_pairing_type = COMMISSIONER_DEV_UNKNOWN;
            s_reported_id_str[0] = '\0';
            s_has_candidate_peer = false;
            s_candidate_rssi = -45;
        }

        ESP_LOGI(TAG, ">>> Joiner FINALIZED for [%s]! Waiting briefly for /report type identification... <<<", id_str);
        comm_wake_worker();
    }
}

esp_err_t thread_commissioner_init(void)
{
    if (s_comm_task_handle == NULL) {
        // Stack đặt trong Internal DRAM để ghi Flash NVS an toàn tuyệt đối và không nghẽn Tmr Svc
        BaseType_t ret = xTaskCreate(comm_worker_task, "comm_worker", 4096, NULL, 4, &s_comm_task_handle);
        if (ret != pdPASS) {
            s_comm_task_handle = NULL;
            return ESP_ERR_NO_MEM;
        }
    }
    return ESP_OK;
}

esp_err_t thread_commissioner_start_scan(uint32_t timeout_sec)
{
    if (s_scanning || s_pairing_active) return ESP_ERR_INVALID_STATE;
    if (!thread_gateway_is_rcp_connected()) return ESP_ERR_INVALID_STATE;

    // Nếu người dùng vừa bấm Hủy rồi mở lại ngay lập tức, chờ tối đa 500ms cho phiên dọn trước hoàn tất
    for (int w = 0; w < 10 && (s_cleanup_pending || s_eject_pending); w++) {
        comm_wake_worker();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    if (s_cleanup_pending) return ESP_ERR_INVALID_STATE;

    if (timeout_sec == 0) timeout_sec = 60;
    int64_t now_ms = esp_timer_get_time() / 1000;

    s_scan_duration_sec = timeout_sec;
    s_remaining_sec = timeout_sec;
    s_scan_deadline_ms = 0;
    s_scanning = true;
    s_commissioner_ready = false;
    s_commissioner_was_active = false;
    s_leader_heal_attempted = false;
    s_pairing_active = false;
    s_candidate_committed = false;

    s_commissioner_start_attempts = 0;
    s_activation_started_ms = now_ms;
    s_next_commissioner_retry_ms = now_ms + COMMISSIONER_RETRY_INTERVAL_MS;
    s_joiner_permission_requested = false;
    s_joiner_udp_packets = 0;
    s_joiner_discovery_requests = 0;
    s_scan_path_logged = false;

    s_joiner_finalized = false;
    s_finalized_at_ms = 0;
    s_card_shown = false;
    s_shown_card_type = COMMISSIONER_DEV_UNKNOWN;
    s_finalized_id_str[0] = '\0';
    s_reported_id_str[0] = '\0';
    s_discovered_id_str[0] = '\0';
    s_discovery_pending = false;
    s_has_candidate_peer = false;
    s_candidate_rssi = -45;

    s_approve_started_ms = 0;
    s_probe_start_ms = 0;
    s_probe_send_time_ms = 0;
    s_coap_probe_sent = false;
    s_probing_type = THREAD_DEV_UNKNOWN;
    s_approving_id_str[0] = '\0';
    s_reported_pairing_type = COMMISSIONER_DEV_UNKNOWN;
    device_registry_clear_candidate_ram();

    if (!esp_openthread_lock_acquire(pdMS_TO_TICKS(100))) {
        s_scanning = false;
        return ESP_ERR_TIMEOUT;
    }

    otInstance *instance = esp_openthread_get_instance();
    if (instance == NULL) {
        s_scanning = false;
        esp_openthread_lock_release();
        return ESP_ERR_INVALID_STATE;
    }

    otDeviceRole role = otThreadGetDeviceRole(instance);
    if (role != OT_DEVICE_ROLE_LEADER && role != OT_DEVICE_ROLE_ROUTER &&
        role != OT_DEVICE_ROLE_CHILD) {
        ESP_LOGW(TAG, "Gateway role is %s; Thread network is not ready for pairing", otThreadDeviceRoleToString(role));
        s_scanning = false;
        esp_openthread_lock_release();
        return ESP_ERR_INVALID_STATE;
    }

    const otExtAddress *ext_addr = otLinkGetExtendedAddress(instance);
    if (ext_addr != NULL) {
        ESP_LOGI(TAG, "[PAIR_TOPOLOGY] role=%s ext_addr=%02x%02x%02x%02x%02x%02x%02x%02x partition=0x%08lx commissioner=%d",
                 otThreadDeviceRoleToString(role),
                 ext_addr->m8[0], ext_addr->m8[1], ext_addr->m8[2], ext_addr->m8[3],
                 ext_addr->m8[4], ext_addr->m8[5], ext_addr->m8[6], ext_addr->m8[7],
                 (unsigned long)otThreadGetPartitionId(instance),
                 (int)otCommissionerGetState(instance));
    }
    log_pairing_leader_route(instance, "petition_start");

    otCommissionerState cur_state = otCommissionerGetState(instance);
    if (cur_state == OT_COMMISSIONER_STATE_ACTIVE) {
        s_commissioner_was_active = true;
        uint32_t grant_sec = timeout_sec + COMMISSIONER_PAIRING_VERIFY_SEC + COMMISSIONER_JOINER_GRACE_SEC;
        otError add_err = otCommissionerAddJoiner(instance, NULL, COMMISSIONER_UNIVERSAL_PSKD, grant_sec);
        if (add_err == OT_ERROR_NONE) {
            s_joiner_permission_requested = true;
            s_next_commissioner_retry_ms = now_ms + COMMISSIONER_NETDATA_RETRY_MS;
            ESP_LOGI(TAG, "Commissioner đã ACTIVE: Đang cập nhật quyền Joiner (PSKd='%s', timeout=%lu s)",
                     COMMISSIONER_UNIVERSAL_PSKD, (unsigned long)timeout_sec);
        } else {
            ESP_LOGW(TAG, "otCommissionerAddJoiner chưa thành công: %d; sẽ thử lại", (int)add_err);
            s_next_commissioner_retry_ms = now_ms + COMMISSIONER_RETRY_INTERVAL_MS;
        }
    } else {
        otError err = otCommissionerStart(instance, commissioner_state_changed_cb, commissioner_joiner_event_cb, NULL);
        if (err != OT_ERROR_NONE && err != OT_ERROR_ALREADY) {
            ESP_LOGW(TAG, "otCommissionerStart chưa thành công: %d; sẽ thử lại", (int)err);
        }
        s_commissioner_start_attempts = 1;
        ESP_LOGI(TAG, "otCommissionerStart đã kích hoạt (state=%d), chờ ACTIVE...", (int)cur_state);
    }

    if (!s_joiner_udp_observer_added) {
        otError observer_err = otUdpAddReceiver(instance, &s_joiner_udp_receiver);
        s_joiner_udp_observer_added = (observer_err == OT_ERROR_NONE || observer_err == OT_ERROR_ALREADY);
    }
    otThreadSetDiscoveryRequestCallback(instance, joiner_discovery_observer, NULL);

    esp_openthread_lock_release();
    comm_wake_worker();
    return ESP_OK;
}

esp_err_t thread_commissioner_stop(void)
{
    if (!s_scanning && !s_pairing_active && s_remaining_sec == 0 && !s_cleanup_pending) {
        return ESP_OK;
    }

    // Nếu ứng viên đã vào mạng (Finalize / Report) nhưng chưa được lưu thành công (do người dùng bấm Hủy hoặc hết hạn),
    // xếp hàng gửi ngay lệnh POST /unpair để đẩy thiết bị ra khỏi mạng Thread.
    if (!s_candidate_committed && (s_joiner_finalized || s_reported_id_str[0] != '\0')) {
        const char *cand_id = (s_finalized_id_str[0] != '\0') ? s_finalized_id_str : s_reported_id_str;
        if (strlen(cand_id) == 16) {
            memcpy(s_eject_id_str, cand_id, 17);
            s_eject_type = s_reported_pairing_type;
            s_eject_peer_addr = s_candidate_peer_addr;
            s_has_eject_peer = s_has_candidate_peer;
            s_eject_pending = true;
            ESP_LOGW(TAG, "Candidate [%s] was not approved/committed -> queuing /unpair ejection", s_eject_id_str);
        }
    }

    if (s_probing_type != THREAD_DEV_UNKNOWN) {
        device_registry_set_pairing_probe(s_probing_type, false);
    }
    if (s_reported_pairing_type != COMMISSIONER_DEV_UNKNOWN) {
        device_registry_set_pairing_probe((thread_dev_type_t)s_reported_pairing_type, false);
    }

    s_scanning = false;
    s_commissioner_ready = false;
    s_commissioner_was_active = false;
    s_leader_heal_attempted = false;
    s_pairing_active = false;
    s_candidate_committed = false;
    s_remaining_sec = 0;
    s_scan_deadline_ms = 0;
    s_commissioner_start_attempts = 0;
    s_activation_started_ms = 0;
    s_next_commissioner_retry_ms = 0;
    s_joiner_permission_requested = false;

    s_joiner_finalized = false;
    s_finalized_at_ms = 0;
    s_card_shown = false;
    s_shown_card_type = COMMISSIONER_DEV_UNKNOWN;
    s_finalized_id_str[0] = '\0';
    s_reported_id_str[0] = '\0';
    s_discovered_id_str[0] = '\0';
    s_discovery_pending = false;
    s_has_candidate_peer = false;

    s_coap_probe_sent = false;
    s_probing_type = THREAD_DEV_UNKNOWN;
    s_reported_pairing_type = COMMISSIONER_DEV_UNKNOWN;
    s_approving_id_str[0] = '\0';
    s_approve_started_ms = 0;
    s_probe_start_ms = 0;
    s_probe_send_time_ms = 0;
    device_registry_clear_candidate_ram();

    s_cleanup_pending = true;
    comm_wake_worker();
    return ESP_OK;
}

esp_err_t thread_commissioner_approve_device(const char *dev_id_str)
{
    if (dev_id_str == NULL) return ESP_ERR_INVALID_ARG;
    if (!s_scanning || s_pairing_active || !s_discovery_pending ||
        strcmp(dev_id_str, s_discovered_id_str) != 0) {
        ESP_LOGW(TAG, "Rejecting approve_device('%s'): scan window already closed or mismatched", dev_id_str);
        return ESP_ERR_INVALID_STATE;
    }

    int64_t now_ms = esp_timer_get_time() / 1000;
    strncpy(s_approving_id_str, dev_id_str, sizeof(s_approving_id_str) - 1);
    s_approving_id_str[sizeof(s_approving_id_str) - 1] = '\0';
    s_pairing_active = true;
    s_approve_started_ms = now_ms;
    s_coap_probe_sent = false;
    s_probing_type = THREAD_DEV_UNKNOWN;
    if (strcmp(s_reported_id_str, s_approving_id_str) != 0) {
        s_reported_pairing_type = COMMISSIONER_DEV_UNKNOWN;
    }
    s_probe_start_ms = now_ms;
    s_probe_send_time_ms = 0;

    ESP_LOGI(TAG, "Device [%s] approved by user; starting immediate CoAP round-trip verification...", dev_id_str);
    comm_wake_worker();
    return ESP_OK;
}
