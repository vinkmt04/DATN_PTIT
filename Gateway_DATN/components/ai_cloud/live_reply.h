#pragma once
#include <stdbool.h>
#include <stdint.h>

// A terminal event belongs to the socket and turn which received it.
typedef struct {
    uint32_t epoch, connection, received_ms;
} rx_stamp_t;

typedef enum {
    LIVE_IGNORE,
    LIVE_DRAIN,
    LIVE_INTERRUPTED,
} live_reply_end_t;

#ifdef __cplusplus
constexpr
#endif
static inline live_reply_end_t live_reply_end(rx_stamp_t event, uint32_t epoch,
                                             uint32_t connection, bool speaking,
                                             bool generated, bool muted) {
    if (!speaking || event.epoch != epoch || event.connection != connection)
        return LIVE_IGNORE;
    return generated || muted ? LIVE_DRAIN : LIVE_INTERRUPTED;
}
