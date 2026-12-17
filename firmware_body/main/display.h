#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BUNO_DISP_LINK_WAITING = 0,
    BUNO_DISP_LINK_OK = 1,
    BUNO_DISP_LINK_LOST = 2,
    BUNO_DISP_LINK_PROTO_MISMATCH = 3,
} buno_disp_link_state_t;

void buno_display_init(void);
void buno_display_set_brightness(uint8_t pct);
void buno_display_show_color_bars(void);

/* M2 procedural expression renderer v1 (vector only, no stored images). */
void buno_display_render_expression(
    uint8_t expr_base,
    uint8_t intensity,
    uint8_t modifier,
    int8_t gaze_x,
    int8_t gaze_y,
    bool blink_closed,
    uint8_t mouth_level,
    int8_t idle_dx,
    int8_t idle_dy,
    buno_disp_link_state_t link_state
);

#ifdef __cplusplus
}
#endif
