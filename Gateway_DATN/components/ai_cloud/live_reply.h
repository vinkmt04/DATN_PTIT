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

// TX polls at most every 50 ms while waiting for a reply. Store the
// deadline with its originating epoch rather than tagging it at expiry.
typedef struct {
    int64_t due_us;
    uint32_t epoch;
} live_deadline_t;

#ifdef __cplusplus
constexpr
#endif
static inline bool live_due(live_deadline_t deadline, uint32_t epoch, int64_t now_us) {
    return deadline.due_us > 0 && deadline.epoch == epoch && now_us >= deadline.due_us;
}
