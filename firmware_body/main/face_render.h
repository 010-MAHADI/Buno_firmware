#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Clean-room EMO-style procedural face renderer for ESP-B.
 *
 * The face is purely vector/parametric and draws into a caller-provided
 * RGB565 framebuffer (native uint16_t values; the display driver handles
 * panel byte order). Nothing here depends on ESP-IDF or libm so the exact
 * firmware renderer can be compiled and pixel-tested on the host.
 *
 * Visual contract:
 *   - pure black background (RGB565 0x0000), no mouth, no status lines or text
 *   - two large cyan squircle (superellipse) eyes by default, bright
 *     (0,240,255) interior with a soft darker teal rim on pure black
 *   - all motion uses eased curves; no linear robotic jumps
 *   - expression changes crossfade/spring in 150..300 ms
 */

#define BUNO_FACE_DEFAULT_W 240
#define BUNO_FACE_DEFAULT_H 240

typedef enum {
    BUNO_FACE_SHAPE_ROUND_RECT = 0,
    BUNO_FACE_SHAPE_HAPPY_ARC,
    BUNO_FACE_SHAPE_HEART,
    BUNO_FACE_SHAPE_X,
    BUNO_FACE_SHAPE_SPIRAL,
    BUNO_FACE_SHAPE_SAME = 255,
} buno_face_shape_t;

/* Style parameters (Q8 multipliers: 256 = 1.0). */
typedef struct {
    uint8_t shape;          /* buno_face_shape_t for the left eye */
    uint8_t right_shape;    /* right eye shape, or BUNO_FACE_SHAPE_SAME */
    int16_t w_q8;
    int16_t h_q8;
    int16_t r_q8;
    int16_t tilt_q8;        /* vertical shear slope (Q8, positive = inner-down) */
    int16_t right_w_q8;
    int16_t right_h_q8;
    int16_t right_tilt_q8;
    int16_t dy_q8;          /* vertical eye offset in Q8 pixels */
    int16_t bounce_q8;      /* bounce amplitude in Q8 pixels */
    uint16_t bounce_period_ms;
    int16_t shiver_q8;      /* tremble amplitude in Q8 pixels */
    int16_t pop_q8;         /* quick reaction scale pulse (Q8 fraction) */
    int16_t pulse_q8;       /* heartbeat scale pulse (Q8 fraction) */
    int16_t idle_amp_q8;    /* idle saccade amplitude multiplier (Q8) */
    uint16_t blink_min_ms;
    uint16_t blink_max_ms;
    uint16_t blink_slow_q8; /* blink duration multiplier (Q8) */
    int8_t gaze_bias_x;     /* pixels */
    int8_t gaze_bias_y;     /* pixels */
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t symbols;        /* bitmask of BUNO_FACE_SYM_* */
    uint8_t sleepy_full_close;
    uint8_t reserved;
} buno_face_style_t;

#define BUNO_FACE_SYM_TEARS      0x01u
#define BUNO_FACE_SYM_THINK_DOTS 0x02u

typedef struct {
    uint16_t width;
    uint16_t height;
    uint32_t rng;
    uint32_t start_ms;
    uint32_t last_ms;
    uint32_t frame_count;
    bool initialized;

    uint8_t active_base;
    uint8_t active_intensity;
    uint8_t active_modifier;
    bool style_valid;

    buno_face_style_t cur;
    buno_face_style_t prev;
    bool has_prev;
    uint32_t trans_start_ms;
    uint16_t trans_dur_ms;

    /* Blink state */
    bool blink_active;
    bool blink_forced;
    bool blink_second_cycle;
    bool double_pending;
    bool double_waiting;
    uint32_t blink_t0;
    uint32_t double_at_ms;
    uint16_t blink_close_ms;
    uint16_t blink_hold_ms;
    uint16_t blink_open_ms;
    uint32_t next_blink_ms;
    bool prev_blink_pulse;

    /* Gaze state (Q4 fixed pixels: 16 = 1 px) */
    int32_t proto_gaze_x;
    int32_t proto_gaze_y;
    bool gaze_valid;

    /* Idle saccade state */
    uint8_t saccade_phase; /* 0 idle, 1 moving, 2 holding, 3 returning */
    uint32_t next_saccade_ms;
    uint32_t sacc_move_start_ms;
    uint16_t sacc_move_dur_ms;
    uint32_t sacc_hold_until_ms;
    int32_t sacc_from_x;
    int32_t sacc_from_y;
    int32_t sacc_to_x;
    int32_t sacc_to_y;
    int32_t sacc_cur_x;
    int32_t sacc_cur_y;
    int16_t sacc_activity_q8;

    /* Speaking eye-height pulse (Q8 0..256) */
    int32_t speak_q8;

    /* Per-frame geometry/state snapshot (useful for host tests) */
    int16_t blink_q8;       /* 0 open .. 256 closed, negative = reopen overshoot */
    int32_t gaze_x_q4;
    int32_t gaze_y_q4;
    int32_t eye_cy_q4;
    int32_t left_cx_q4;
    int32_t right_cx_q4;
    int32_t left_w_q4;
    int32_t left_h_q4;
    int32_t right_w_q4;
    int32_t right_h_q4;
    int32_t left_radius_q4;
    int32_t right_radius_q4;
    uint8_t left_shape;
    uint8_t right_shape;
    int16_t left_tilt_q8;
    int16_t right_tilt_q8;
    uint8_t color_r;
    uint8_t color_g;
    uint8_t color_b;
    uint16_t shape_weight_q8;
} buno_face_t;

void buno_face_init(buno_face_t *face, uint16_t width, uint16_t height,
                    uint32_t now_ms, uint32_t seed);

/* Build the target style for a base/intensity/modifier combination. */
void buno_face_build_style(uint8_t expr_base, uint8_t intensity, uint8_t modifier,
                           buno_face_style_t *out);

/* Render one frame into `fb` (width * height RGB565 pixels). */
void buno_face_render(buno_face_t *face,
                      uint8_t expr_base,
                      uint8_t intensity,
                      uint8_t modifier,
                      int8_t gaze_x,
                      int8_t gaze_y,
                      bool blink_pulse,
                      uint8_t mouth_level,
                      uint32_t now_ms,
                      uint16_t *fb);

#ifdef __cplusplus
}
#endif
