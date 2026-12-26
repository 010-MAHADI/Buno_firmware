#pragma once

#include <stdint.h>

static inline uint32_t buno_ms_to_ticks(uint32_t ms, uint32_t tick_rate_hz) {
    const uint64_t ticks = ((uint64_t)ms * tick_rate_hz) / 1000u;
    return ticks == 0u ? 1u : (uint32_t)ticks;
}
