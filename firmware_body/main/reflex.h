#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ESP-B 10 ms reflex task (touch/motion/edge/obstacle -> link events + display override). */
void buno_reflex_init(void);

/* Copy the active local expression override (if not expired at now_ms). */
bool buno_reflex_get_override(uint32_t now_ms,
                              uint8_t *expr_base,
                              uint8_t *expr_intensity,
                              uint8_t *expr_modifier);

#ifdef __cplusplus
}
#endif
