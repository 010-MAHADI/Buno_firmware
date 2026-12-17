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
void buno_display_render_face(
    uint8_t expr_base,
    int8_t gaze_x,
    int8_t gaze_y,
    bool blink_closed,
    buno_disp_link_state_t link_state
);

#ifdef __cplusplus
}
#endif
