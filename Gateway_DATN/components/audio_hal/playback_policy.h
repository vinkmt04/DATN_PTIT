#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t target_bytes;
    uint32_t timeout_ms;
} playback_policy_t;

// 24 kHz mono PCM16. Use a shorter refill after the first stall.
// Repeated stalls restore the initial buffer target for this turn.
#ifdef __cplusplus
constexpr
#endif
static inline playback_policy_t playback_policy(unsigned underruns)
{
    if (underruns == 1) return (playback_policy_t){19200, 500};
    return (playback_policy_t){43200, 1200};
}

#ifdef __cplusplus
constexpr
#endif
static inline bool playback_ready(playback_policy_t policy, uint32_t bytes,
                                  uint32_t elapsed_ms, bool active)
{
    return bytes && (!active || bytes >= policy.target_bytes || elapsed_ms >= policy.timeout_ms);
}
