#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "openthread/ip6.h"
#include "openthread/thread.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    COMMISSIONER_DEV_RELAY,
    COMMISSIONER_DEV_DIMMER,
    COMMISSIONER_DEV_SENSOR,
    COMMISSIONER_DEV_UNKNOWN
} commissioner_dev_type_t;

typedef void (*commissioner_discovery_cb_t)(commissioner_dev_type_t type, const char *name, const char *id_str, int8_t rssi);
typedef void (*commissioner_pair_result_cb_t)(bool success, const char *dev_type_str);

esp_err_t thread_commissioner_init(void);
esp_err_t thread_commissioner_start_scan(uint32_t timeout_sec);
esp_err_t thread_commissioner_stop(void);
bool      thread_commissioner_is_scanning(void);
bool      thread_commissioner_is_ready(void);
bool      thread_commissioner_is_pairing_active(void);

void      thread_commissioner_set_discovery_callback(commissioner_discovery_cb_t cb);
void      thread_commissioner_set_pair_result_callback(commissioner_pair_result_cb_t cb);
esp_err_t thread_commissioner_approve_device(const char *dev_id_str);
bool      thread_commissioner_is_current_candidate(const char *joiner_id);
void      thread_commissioner_notify_report_received(commissioner_dev_type_t type,
                                                     const char *joiner_id,
                                                     const otIp6Address *peer_addr,
                                                     int8_t rssi);

#ifdef __cplusplus
}
#endif
