#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Procedural expression parameters (clean-room vector renderer input). */
typedef enum {
    BUNO_EYE_OVAL = 0,
    BUNO_EYE_ROUND,
    BUNO_EYE_HAPPY_ARC,
    BUNO_EYE_WIDE,
    BUNO_EYE_SQUINT,
    BUNO_EYE_HEART,
    BUNO_EYE_HALF_LID,
    BUNO_EYE_WINK,
    BUNO_EYE_SAD,
    BUNO_EYE_ANGRY,
    BUNO_EYE_DOT,
    BUNO_EYE_SLEEP_ARC,
    BUNO_EYE_SPIRAL,
    BUNO_EYE_COUNT,
} buno_eye_shape_t;

typedef enum {
    BUNO_MOUTH_LINE = 0,
    BUNO_MOUTH_SMILE,
    BUNO_MOUTH_OPEN_SMILE,
    BUNO_MOUTH_FROWN,
    BUNO_MOUTH_O_SHAPE,
    BUNO_MOUTH_WAVY,
    BUNO_MOUTH_SMIRK,
    BUNO_MOUTH_FLAT,
    BUNO_MOUTH_OPEN_FROWN,
    BUNO_MOUTH_TINY_SMILE,
    BUNO_MOUTH_WIDE_OPEN,
    BUNO_MOUTH_YAWN,
    BUNO_MOUTH_COUNT,
} buno_mouth_type_t;

#define BUNO_ACCENT_TEAR    0x0001u
#define BUNO_ACCENT_HEART   0x0002u
#define BUNO_ACCENT_ZZZ     0x0004u
#define BUNO_ACCENT_BLUSH   0x0008u
#define BUNO_ACCENT_SWEAT   0x0010u
#define BUNO_ACCENT_SPARKLE 0x0020u
#define BUNO_ACCENT_ANGER   0x0040u
#define BUNO_ACCENT_QUESTION 0x0080u
#define BUNO_ACCENT_ALERT   0x0100u
#define BUNO_ACCENT_TONGUE  0x0200u
#define BUNO_ACCENT_SPIRAL  0x0400u
#define BUNO_ACCENT_BATTERY_LOW 0x0800u
#define BUNO_ACCENT_BATTERY_CHARGE 0x1000u

typedef struct {
    uint8_t eye_shape;
    uint8_t eye_w;
    uint8_t eye_h;
    int8_t eye_slant;      /* -100..100 shear; positive slants angrily */
    uint8_t eye_r;
    uint8_t eye_g;
    uint8_t eye_b;
    uint8_t mouth_type;
    int8_t mouth_curve;    /* -10..10; positive = smile */
    uint8_t mouth_w;
    uint8_t mouth_h;
    uint16_t accent_flags;
    uint8_t brow;          /* 0 none, 1 raised, 2 angled */
    int8_t brow_angle;     /* -100..100 */
} buno_expr_params_t;

bool buno_expr_valid_base(uint8_t base);
bool buno_expr_valid_intensity(uint8_t intensity);
bool buno_expr_valid_modifier(uint8_t modifier);
const buno_expr_params_t *buno_expr_get_params(uint8_t base);
bool buno_expr_resolve(uint8_t base, uint8_t intensity, buno_expr_params_t *out);
/* Resolve base x intensity x modifier (36 x 3 x 5 = 540 combinations). */
bool buno_expr_resolve_mod(
    uint8_t base, uint8_t intensity, uint8_t modifier, buno_expr_params_t *out
);

/* Deterministic idle animation layer: blink + saccade. */
typedef struct {
    uint32_t rng;
    uint32_t next_blink_ms;
    uint32_t blink_start_ms;
    bool blinking;
    uint32_t next_saccade_ms;
    int8_t saccade_dx;
    int8_t saccade_dy;
} buno_idle_t;

void buno_idle_init(buno_idle_t *st, uint32_t now_ms, uint32_t seed);
void buno_idle_update(
    buno_idle_t *st,
    uint32_t now_ms,
    bool *out_blink_closed,
    int8_t *out_dx,
    int8_t *out_dy
);
/* Deterministic idle breathing offset in {-1, 0, 1} pixels (~2.8 s cycle). */
int8_t buno_idle_breathing(uint32_t now_ms);

/* Lip-sync: accepts fresh MOUTH_LEVEL frames, drops stale (>100 ms) frames. */
typedef struct {
    uint8_t level;
    uint16_t last_ts_ms;
    uint32_t last_rx_ms;
    bool has_frame;
} buno_lipsync_t;

void buno_lipsync_init(buno_lipsync_t *ls);
void buno_lipsync_reset(buno_lipsync_t *ls);
bool buno_lipsync_on_frame(buno_lipsync_t *ls, uint8_t level, uint16_t ts_ms, uint32_t now_ms);
uint8_t buno_lipsync_current_level(const buno_lipsync_t *ls, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
