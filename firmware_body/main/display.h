#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void buno_display_init(void);
void buno_display_set_brightness(uint8_t pct);
/* Soft sleep display off/on; remembers the last explicit brightness. */
void buno_display_set_power(bool on);
bool buno_display_is_powered(void);
void buno_display_show_color_bars(void);

/* EMO-style procedural face renderer (pure black background, two glowing
 * rounded-rectangle eyes, no mouth/status lines). Rendering only: expression
 * base/intensity/modifier, clips and SOUND_REQ mapping are unchanged. */
void buno_display_render_expression(
    uint8_t expr_base,
    uint8_t intensity,
    uint8_t modifier,
    int8_t gaze_x,
    int8_t gaze_y,
    bool blink_pulse,
    uint8_t mouth_level,
    uint32_t now_ms
);

#ifdef __cplusplus
}
#endif
