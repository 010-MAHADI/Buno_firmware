#include "face_render.h"

#include <string.h>

#include "protocol_gen.h"

/* Fixed point: 4 fractional bits for geometry (16 = 1 px) and Q8 (256 = 1.0)
 * for style multipliers/easing. No libm, no dynamic allocation. */
#define FACE_FIX       16
#define FACE_FIX_SHIFT 4

/* Style field limits */
#define STYLE_W_MIN 96
#define STYLE_W_MAX 440
#define STYLE_H_MIN 32
#define STYLE_H_MAX 460
#define STYLE_R_MIN 32
#define STYLE_R_MAX 460

static const uint16_t kSinQuarter[65] = {
      0,   6,  13,  19,  25,  31,  38,  44,  50,  56,  62,  68,  74,  80,  86,  92,
     98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
    181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
    237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256, 256
};

static inline int32_t face_clamp(int32_t v, int32_t lo, int32_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline int32_t face_abs(int32_t v) {
    return v < 0 ? -v : v;
}

static inline int32_t face_min(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static inline int32_t face_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static inline int32_t face_scale_q8(int32_t value, int32_t q8) {
    return (int32_t)(((int64_t)value * (int64_t)q8) / 256);
}

static uint32_t face_rand(buno_face_t *f) {
    uint32_t x = f->rng;
    if (x == 0u) {
        x = 0x9E3779B9u;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    f->rng = x;
    return x;
}

static uint32_t face_rand_range(buno_face_t *f, uint32_t lo, uint32_t hi) {
    if (hi <= lo) {
        return lo;
    }
    return lo + (face_rand(f) % (hi - lo + 1u));
}

/* ---- Integer trig / easing ------------------------------------------------ */

static int32_t face_sin_quarter(uint32_t idx) {
    uint32_t base = idx >> 2;
    uint32_t frac = idx & 3u;
    if (base >= 64u) {
        return 256;
    }
    int32_t a = kSinQuarter[base];
    int32_t b = kSinQuarter[base + 1u];
    return a + ((b - a) * (int32_t)frac) / 4;
}

static int32_t face_sin_q8(uint32_t phase) {
    uint32_t p = phase & 1023u;
    uint32_t q = p >> 8;
    uint32_t t = p & 255u;
    if (q == 0u) return face_sin_quarter(t);
    if (q == 1u) return face_sin_quarter(256u - t);
    if (q == 2u) return -face_sin_quarter(t);
    return -face_sin_quarter(256u - t);
}

static int32_t face_cos_q8(uint32_t phase) {
    return face_sin_q8(phase + 256u);
}

static int32_t face_ease_out_cubic_q8(int32_t p) {
    p = face_clamp(p, 0, 256);
    int32_t q = 256 - p;
    return 256 - (int32_t)(((int64_t)q * q * q) / 65536);
}

static int32_t face_ease_in_out_cubic_q8(int32_t p) {
    p = face_clamp(p, 0, 256);
    if (p < 128) {
        return (int32_t)(((int64_t)p * p * p) / 16384);
    }
    int32_t q = 256 - p;
    return 256 - (int32_t)(((int64_t)q * q * q) / 16384);
}

/* 150-300 ms expression transition envelope: slight anticipation (-10%),
 * smooth travel, ~10% overshoot, settle at 1.0. */
static int32_t face_spring_curve_q8(int32_t p) {
    p = face_clamp(p, 0, 256);
    if (p < 46) {
        return -face_scale_q8(26, face_ease_out_cubic_q8((p * 256) / 46));
    }
    if (p < 179) {
        int32_t u = ((p - 46) * 256) / 133;
        return -26 + face_scale_q8(308, face_ease_in_out_cubic_q8(u));
    }
    int32_t u = ((p - 179) * 256) / 77;
    return 282 - face_scale_q8(26, face_ease_in_out_cubic_q8(u));
}

/* Gaze saccade ease-out with ~6% overshoot. */
static int32_t face_ease_out_back_q8(int32_t p) {
    p = face_clamp(p, 0, 256);
    if (p < 179) {
        int32_t u = (p * 256) / 179;
        return face_scale_q8(272, face_ease_out_cubic_q8(u));
    }
    int32_t u = ((p - 179) * 256) / 77;
    return 272 - face_scale_q8(16, face_ease_in_out_cubic_q8(u));
}

/* Blink reopening progress: 0 -> 1.11 (overshoot) -> 1.0. */
static int32_t face_blink_open_curve_q8(int32_t p) {
    p = face_clamp(p, 0, 256);
    if (p < 154) {
        int32_t u = (p * 256) / 154;
        return face_scale_q8(284, face_ease_out_cubic_q8(u));
    }
    int32_t u = ((p - 154) * 256) / 102;
    return 284 - face_scale_q8(28, face_ease_in_out_cubic_q8(u));
}

/* Approximate Euclidean distance (octagonal), error < 2%. */
static inline int32_t face_dist_approx(int32_t dx, int32_t dy) {
    int32_t ax = face_abs(dx);
    int32_t ay = face_abs(dy);
    int32_t mx = face_max(ax, ay);
    int32_t mn = face_min(ax, ay);
    return mx + (mn * 27) / 64;
}

static int32_t face_seg_dist(int32_t px, int32_t py,
                             int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    int32_t vx = bx - ax;
    int32_t vy = by - ay;
    int32_t wx = px - ax;
    int32_t wy = py - ay;
    int64_t len2 = (int64_t)vx * vx + (int64_t)vy * vy;
    int32_t ex = ax;
    int32_t ey = ay;
    if (len2 > 0) {
        int64_t dot = (int64_t)wx * vx + (int64_t)wy * vy;
        if (dot >= len2) {
            ex = bx;
            ey = by;
        } else if (dot > 0) {
            ex = ax + (int32_t)(((int64_t)vx * dot) / len2);
            ey = ay + (int32_t)(((int64_t)vy * dot) / len2);
        }
    }
    return face_dist_approx(px - ex, py - ey);
}

/* Simple deterministic PRNG state helper used by tests/simulation. */
static inline uint32_t face_hash_seed(uint32_t seed, uint32_t salt) {
    uint32_t x = seed ^ (salt * 0x9E3779B9u);
    if (x == 0u) x = 0x42554E4Fu;
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

/* ---- Style construction --------------------------------------------------- */

static void face_style_default(buno_face_style_t *s) {
    memset(s, 0, sizeof(*s));
    s->shape = BUNO_FACE_SHAPE_ROUND_RECT;
    s->right_shape = BUNO_FACE_SHAPE_SAME;
    s->w_q8 = 256;
    s->h_q8 = 256;
    s->r_q8 = 256;
    s->right_w_q8 = 256;
    s->right_h_q8 = 256;
    s->idle_amp_q8 = 256;
    s->blink_min_ms = 2500;
    s->blink_max_ms = 5000;
    s->blink_slow_q8 = 256;
    s->r = 0;
    s->g = 240;
    s->b = 255;
}

static void face_set_rgb(buno_face_style_t *s, uint8_t r, uint8_t g, uint8_t b) {
    s->r = r;
    s->g = g;
    s->b = b;
}

static void face_style_blink_rates(buno_face_style_t *s, uint16_t lo, uint16_t hi,
                                   uint16_t slow_q8) {
    s->blink_min_ms = lo;
    s->blink_max_ms = hi;
    s->blink_slow_q8 = slow_q8;
}

static void face_style_clamp(buno_face_style_t *s) {
    s->w_q8 = (int16_t)face_clamp(s->w_q8, STYLE_W_MIN, STYLE_W_MAX);
    s->h_q8 = (int16_t)face_clamp(s->h_q8, STYLE_H_MIN, STYLE_H_MAX);
    s->r_q8 = (int16_t)face_clamp(s->r_q8, STYLE_R_MIN, STYLE_R_MAX);
    s->right_w_q8 = (int16_t)face_clamp(s->right_w_q8, 20, 500);
    s->right_h_q8 = (int16_t)face_clamp(s->right_h_q8, 12, 500);
    s->tilt_q8 = (int16_t)face_clamp(s->tilt_q8, -200, 200);
    s->right_tilt_q8 = (int16_t)face_clamp(s->right_tilt_q8, -200, 200);
    s->idle_amp_q8 = (int16_t)face_clamp(s->idle_amp_q8, 64, 512);
    s->blink_slow_q8 = (uint16_t)face_clamp(s->blink_slow_q8, 160, 700);
    if (s->blink_min_ms < 1000) s->blink_min_ms = 1000;
    if (s->blink_max_ms < s->blink_min_ms) s->blink_max_ms = s->blink_min_ms;
    if (s->bounce_q8 < 0) s->bounce_q8 = 0;
    if (s->shiver_q8 < 0) s->shiver_q8 = 0;
    if (s->pop_q8 < 0) s->pop_q8 = 0;
    if (s->pulse_q8 < 0) s->pulse_q8 = 0;
    s->gaze_bias_x = (int8_t)face_clamp(s->gaze_bias_x, -8, 8);
    s->gaze_bias_y = (int8_t)face_clamp(s->gaze_bias_y, -8, 8);
}

void buno_face_build_style(uint8_t expr_base, uint8_t intensity, uint8_t modifier,
                           buno_face_style_t *out) {
    if (out == NULL) {
        return;
    }
    if (expr_base >= BUNO_EXPR_BASE_COUNT) {
        expr_base = BUNO_EXPR_BASE_NEUTRAL;
    }
    if (intensity < 1u) intensity = 1u;
    if (intensity > 3u) intensity = 3u;
    if (modifier >= BUNO_EXPR_MODIFIER_COUNT) modifier = BUNO_EXPR_MODIFIER_NONE;

    buno_face_style_t s;
    face_style_default(&s);

    switch (expr_base) {
        case BUNO_EXPR_BASE_HAPPY:
            s.shape = BUNO_FACE_SHAPE_HAPPY_ARC;
            s.w_q8 = 252; s.h_q8 = 232; s.bounce_q8 = 640;
            s.bounce_period_ms = 1200;
            face_set_rgb(&s, 10, 232, 255);
            break;
        case BUNO_EXPR_BASE_JOY:
            s.shape = BUNO_FACE_SHAPE_HAPPY_ARC;
            s.w_q8 = 258; s.h_q8 = 235; s.bounce_q8 = 768;
            s.bounce_period_ms = 900;
            face_set_rgb(&s, 20, 234, 255);
            break;
        case BUNO_EXPR_BASE_LAUGHING:
            s.shape = BUNO_FACE_SHAPE_HAPPY_ARC;
            s.w_q8 = 268; s.h_q8 = 242; s.bounce_q8 = 960;
            s.bounce_period_ms = 265;
            face_set_rgb(&s, 30, 236, 255);
            break;
        case BUNO_EXPR_BASE_LOVE:
            s.shape = BUNO_FACE_SHAPE_HEART;
            s.w_q8 = 278; s.h_q8 = 278; s.pulse_q8 = 24;
            face_set_rgb(&s, 255, 92, 170);
            break;
        case BUNO_EXPR_BASE_MISCHIEVOUS:
            s.w_q8 = 262; s.h_q8 = 222; s.r_q8 = 240;
            s.tilt_q8 = 34; s.right_tilt_q8 = -24;
            s.right_w_q8 = 238; s.right_h_q8 = 198;
            s.bounce_q8 = 384; s.bounce_period_ms = 700;
            face_set_rgb(&s, 30, 232, 255);
            break;
        case BUNO_EXPR_BASE_EMBARRASSED:
            s.w_q8 = 242; s.h_q8 = 198; s.r_q8 = 300;
            s.tilt_q8 = 22; s.right_tilt_q8 = -22;
            s.gaze_bias_y = 1;
            face_style_blink_rates(&s, 2700, 5200, 300);
            face_set_rgb(&s, 120, 232, 255);
            break;
        case BUNO_EXPR_BASE_SURPRISED:
            s.w_q8 = 270; s.h_q8 = 312; s.r_q8 = 335;
            s.pop_q8 = 38;
            face_set_rgb(&s, 40, 234, 255);
            break;
        case BUNO_EXPR_BASE_SHOCKED:
            s.shape = BUNO_FACE_SHAPE_X;
            s.w_q8 = 284; s.h_q8 = 284; s.pop_q8 = 52; s.shiver_q8 = 150;
            face_set_rgb(&s, 255, 224, 80);
            break;
        case BUNO_EXPR_BASE_THINKING:
            s.w_q8 = 250; s.h_q8 = 266; s.r_q8 = 272;
            s.right_w_q8 = 214; s.right_h_q8 = 204;
            s.tilt_q8 = 20; s.right_tilt_q8 = -18;
            s.gaze_bias_x = 4; s.gaze_bias_y = -4;
            s.symbols = BUNO_FACE_SYM_THINK_DOTS;
            s.idle_amp_q8 = 300;
            face_set_rgb(&s, 60, 228, 255);
            break;
        case BUNO_EXPR_BASE_WINK:
            s.w_q8 = 252; s.h_q8 = 256;
            s.right_shape = BUNO_FACE_SHAPE_ROUND_RECT;
            s.right_w_q8 = 236; s.right_h_q8 = 38;
            s.bounce_q8 = 320; s.bounce_period_ms = 850;
            face_set_rgb(&s, 10, 232, 255);
            break;
        case BUNO_EXPR_BASE_SMUG:
            s.w_q8 = 252; s.h_q8 = 182; s.r_q8 = 235;
            s.tilt_q8 = -22; s.right_tilt_q8 = 22;
            s.right_h_q8 = 188;
            s.gaze_bias_y = 1;
            face_style_blink_rates(&s, 2700, 5200, 300);
            face_set_rgb(&s, 20, 234, 255);
            break;
        case BUNO_EXPR_BASE_PROUD:
            s.w_q8 = 256; s.h_q8 = 282; s.r_q8 = 288;
            s.bounce_q8 = 384; s.bounce_period_ms = 1600;
            face_set_rgb(&s, 20, 234, 255);
            break;
        case BUNO_EXPR_BASE_CONFUSED:
            s.w_q8 = 266; s.h_q8 = 270; s.r_q8 = 280;
            s.right_w_q8 = 214; s.right_h_q8 = 220;
            s.tilt_q8 = 30; s.right_tilt_q8 = -35;
            s.gaze_bias_y = -1;
            s.idle_amp_q8 = 300;
            face_set_rgb(&s, 110, 225, 255);
            break;
        case BUNO_EXPR_BASE_LISTENING:
            s.w_q8 = 266; s.h_q8 = 278; s.r_q8 = 275;
            s.gaze_bias_y = -1;
            s.idle_amp_q8 = 160;
            face_style_blink_rates(&s, 3000, 5500, 330);
            face_set_rgb(&s, 0, 240, 255);
            break;
        case BUNO_EXPR_BASE_SAD:
            s.w_q8 = 246; s.h_q8 = 236; s.r_q8 = 295;
            s.tilt_q8 = 56; s.right_tilt_q8 = -56;
            s.dy_q8 = 512; s.gaze_bias_y = 3;
            face_style_blink_rates(&s, 3000, 5500, 340);
            face_set_rgb(&s, 70, 210, 250);
            break;
        case BUNO_EXPR_BASE_CRYING:
            s.w_q8 = 242; s.h_q8 = 222; s.r_q8 = 300;
            s.tilt_q8 = 64; s.right_tilt_q8 = -64;
            s.dy_q8 = 512; s.gaze_bias_y = 3;
            s.symbols = BUNO_FACE_SYM_TEARS;
            face_style_blink_rates(&s, 3200, 5600, 360);
            face_set_rgb(&s, 80, 215, 250);
            break;
        case BUNO_EXPR_BASE_SLEEPY:
            s.w_q8 = 252; s.h_q8 = 136; s.r_q8 = 320;
            s.sleepy_full_close = 1;
            s.gaze_bias_y = 2;
            face_style_blink_rates(&s, 3200, 6000, 420);
            face_set_rgb(&s, 80, 200, 240);
            break;
        case BUNO_EXPR_BASE_ANGRY:
            s.w_q8 = 256; s.h_q8 = 192; s.r_q8 = 232;
            s.tilt_q8 = 70; s.right_tilt_q8 = -70;
            face_style_blink_rates(&s, 2500, 5000, 280);
            face_set_rgb(&s, 255, 175, 150);
            break;
        case BUNO_EXPR_BASE_ALERT:
            s.w_q8 = 266; s.h_q8 = 292; s.r_q8 = 312;
            s.pop_q8 = 20;
            face_set_rgb(&s, 30, 233, 255);
            break;
        case BUNO_EXPR_BASE_OFFLINE:
            s.w_q8 = 178; s.h_q8 = 158; s.r_q8 = 345;
            s.gaze_bias_y = 1;
            face_style_blink_rates(&s, 3000, 5500, 360);
            face_set_rgb(&s, 70, 195, 225);
            break;
        case BUNO_EXPR_BASE_EXCITED:
            s.w_q8 = 270; s.h_q8 = 296; s.r_q8 = 312;
            s.bounce_q8 = 896; s.bounce_period_ms = 310;
            s.pop_q8 = 30;
            face_set_rgb(&s, 25, 235, 255);
            break;
        case BUNO_EXPR_BASE_SHY:
            s.w_q8 = 236; s.h_q8 = 200; s.r_q8 = 310;
            s.tilt_q8 = 20; s.right_tilt_q8 = -20;
            s.gaze_bias_y = 1;
            face_style_blink_rates(&s, 2700, 5200, 300);
            face_set_rgb(&s, 140, 230, 255);
            break;
        case BUNO_EXPR_BASE_CURIOUS:
            s.w_q8 = 258; s.h_q8 = 282; s.r_q8 = 290;
            s.right_w_q8 = 224; s.right_h_q8 = 204;
            s.tilt_q8 = -22; s.right_tilt_q8 = 22;
            s.gaze_bias_x = 2; s.gaze_bias_y = -2;
            s.pop_q8 = 12;
            face_set_rgb(&s, 20, 232, 255);
            break;
        case BUNO_EXPR_BASE_SUSPICIOUS:
            s.w_q8 = 250; s.h_q8 = 164; s.r_q8 = 240;
            s.tilt_q8 = 34; s.right_tilt_q8 = -34;
            s.gaze_bias_x = 3;
            s.idle_amp_q8 = 320;
            face_style_blink_rates(&s, 2700, 5200, 300);
            face_set_rgb(&s, 110, 225, 255);
            break;
        case BUNO_EXPR_BASE_DISAPPOINTED:
            s.w_q8 = 240; s.h_q8 = 170; s.r_q8 = 290;
            s.tilt_q8 = 26; s.right_tilt_q8 = -26;
            s.gaze_bias_y = 3;
            face_style_blink_rates(&s, 3000, 5500, 340);
            face_set_rgb(&s, 70, 210, 250);
            break;
        case BUNO_EXPR_BASE_WORRIED:
            s.w_q8 = 242; s.h_q8 = 248; s.r_q8 = 290;
            s.tilt_q8 = 38; s.right_tilt_q8 = -38;
            s.gaze_bias_y = 1;
            face_style_blink_rates(&s, 2700, 5200, 300);
            face_set_rgb(&s, 80, 210, 250);
            break;
        case BUNO_EXPR_BASE_SCARED:
            s.w_q8 = 270; s.h_q8 = 312; s.r_q8 = 322;
            s.pop_q8 = 32; s.shiver_q8 = 140;
            face_set_rgb(&s, 70, 230, 255);
            break;
        case BUNO_EXPR_BASE_ANNOYED:
            s.w_q8 = 252; s.h_q8 = 172; s.r_q8 = 236;
            s.tilt_q8 = 60; s.right_tilt_q8 = -60;
            face_style_blink_rates(&s, 2500, 5000, 280);
            face_set_rgb(&s, 255, 175, 150);
            break;
        case BUNO_EXPR_BASE_BORED:
            s.w_q8 = 246; s.h_q8 = 148; s.r_q8 = 320;
            s.gaze_bias_x = 2; s.gaze_bias_y = 1;
            face_style_blink_rates(&s, 3000, 5600, 360);
            face_set_rgb(&s, 70, 195, 225);
            break;
        case BUNO_EXPR_BASE_YAWN:
            s.w_q8 = 246; s.h_q8 = 142; s.r_q8 = 320;
            s.sleepy_full_close = 1;
            s.gaze_bias_y = 1;
            face_style_blink_rates(&s, 3000, 5600, 460);
            face_set_rgb(&s, 80, 200, 240);
            break;
        case BUNO_EXPR_BASE_ASLEEP:
            s.w_q8 = 250; s.h_q8 = 64; s.r_q8 = 320;
            face_style_blink_rates(&s, 3200, 6000, 420);
            face_set_rgb(&s, 75, 195, 235);
            break;
        case BUNO_EXPR_BASE_WAKING:
            s.w_q8 = 252; s.h_q8 = 168; s.r_q8 = 320;
            s.gaze_bias_y = 1;
            face_style_blink_rates(&s, 3000, 5500, 380);
            face_set_rgb(&s, 75, 210, 245);
            break;
        case BUNO_EXPR_BASE_DIZZY:
            s.shape = BUNO_FACE_SHAPE_SPIRAL;
            s.w_q8 = 266; s.h_q8 = 266;
            s.bounce_q8 = 320; s.bounce_period_ms = 780;
            face_style_blink_rates(&s, 2800, 5400, 320);
            face_set_rgb(&s, 150, 205, 255);
            break;
        case BUNO_EXPR_BASE_LOW_BATTERY:
            s.w_q8 = 216; s.h_q8 = 152; s.r_q8 = 330;
            s.gaze_bias_y = 2;
            face_style_blink_rates(&s, 3200, 6000, 420);
            face_set_rgb(&s, 110, 210, 245);
            break;
        case BUNO_EXPR_BASE_CHARGING:
            s.shape = BUNO_FACE_SHAPE_HAPPY_ARC;
            s.w_q8 = 252; s.h_q8 = 228;
            s.bounce_q8 = 512; s.bounce_period_ms = 1400;
            face_set_rgb(&s, 20, 234, 255);
            break;
        case BUNO_EXPR_BASE_NEUTRAL:
        default:
            face_set_rgb(&s, 0, 240, 255);
            break;
    }

    /* Intensity subtly scales eye size (same contract as legacy presets). */
    int32_t imul = (intensity == 1u) ? 238 : ((intensity == 3u) ? 268 : 256);
    s.w_q8 = (int16_t)face_scale_q8(s.w_q8, imul);
    s.h_q8 = (int16_t)face_scale_q8(s.h_q8, imul);

    switch (modifier) {
        case BUNO_EXPR_MODIFIER_TIRED:
            s.h_q8 = (int16_t)face_scale_q8(s.h_q8, 218);
            s.blink_slow_q8 = (uint16_t)face_scale_q8(s.blink_slow_q8, 320);
            s.blink_min_ms = (uint16_t)face_scale_q8(s.blink_min_ms, 270);
            s.blink_max_ms = (uint16_t)face_scale_q8(s.blink_max_ms, 270);
            s.gaze_bias_y = (int8_t)face_clamp(s.gaze_bias_y + 1, -8, 8);
            break;
        case BUNO_EXPR_MODIFIER_BOUNCY:
            s.w_q8 = (int16_t)face_scale_q8(s.w_q8, 268);
            s.h_q8 = (int16_t)face_scale_q8(s.h_q8, 268);
            s.bounce_q8 = (int16_t)(s.bounce_q8 > 0 ? face_scale_q8(s.bounce_q8, 330) : 600);
            if (s.bounce_period_ms == 0) {
                s.bounce_period_ms = 650;
            } else if (s.bounce_period_ms > 500) {
                s.bounce_period_ms = (uint16_t)face_scale_q8(s.bounce_period_ms, 200);
            }
            break;
        case BUNO_EXPR_MODIFIER_BASHFUL:
            s.h_q8 = (int16_t)face_scale_q8(s.h_q8, 230);
            s.blink_slow_q8 = (uint16_t)face_scale_q8(s.blink_slow_q8, 280);
            s.gaze_bias_y = (int8_t)face_clamp(s.gaze_bias_y + 1, -8, 8);
            break;
        case BUNO_EXPR_MODIFIER_NONE:
        case BUNO_EXPR_MODIFIER_TALKING:
        default:
            break;
    }

    face_style_clamp(&s);
    *out = s;
}

static uint8_t face_resolve_shape(const buno_face_style_t *s, bool right) {
    if (!right) {
        return s->shape;
    }
    return (s->right_shape == BUNO_FACE_SHAPE_SAME) ? s->shape : s->right_shape;
}

#define BLEND_I16(field, lo, hi) \
    out->field = (int16_t)face_clamp(a->field + ((int32_t)(b->field - a->field) * spring) / 256, lo, hi)
#define BLEND_U16(field, lo, hi) \
    out->field = (uint16_t)face_clamp(a->field + ((int32_t)(b->field - a->field) * spring) / 256, lo, hi)
#define BLEND_I8(field, lo, hi) \
    out->field = (int8_t)face_clamp(a->field + ((int32_t)(b->field - a->field) * spring) / 256, lo, hi)

static void face_style_blend(const buno_face_style_t *a, const buno_face_style_t *b,
                             int32_t spring, buno_face_style_t *out) {
    *out = *b; /* shapes/symbols/flags target the new expression */
    BLEND_I16(w_q8, STYLE_W_MIN, STYLE_W_MAX);
    BLEND_I16(h_q8, STYLE_H_MIN, STYLE_H_MAX);
    BLEND_I16(r_q8, STYLE_R_MIN, STYLE_R_MAX);
    BLEND_I16(tilt_q8, -200, 200);
    BLEND_I16(right_w_q8, 20, 500);
    BLEND_I16(right_h_q8, 12, 500);
    BLEND_I16(right_tilt_q8, -200, 200);
    BLEND_I16(dy_q8, -4096, 4096);
    BLEND_I16(bounce_q8, 0, 3000);
    if (a->bounce_period_ms == 0u) {
        out->bounce_period_ms = b->bounce_period_ms;
    } else if (b->bounce_period_ms == 0u) {
        out->bounce_period_ms = a->bounce_period_ms;
    } else {
        BLEND_U16(bounce_period_ms, 120, 6000);
    }
    BLEND_I16(shiver_q8, 0, 1024);
    BLEND_I16(pop_q8, 0, 128);
    BLEND_I16(pulse_q8, 0, 96);
    BLEND_I16(idle_amp_q8, 64, 512);
    BLEND_U16(blink_min_ms, 1000, 12000);
    BLEND_U16(blink_max_ms, 1000, 14000);
    BLEND_U16(blink_slow_q8, 160, 700);
    BLEND_I8(gaze_bias_x, -8, 8);
    BLEND_I8(gaze_bias_y, -8, 8);

    int32_t cs = face_clamp(spring, 0, 256);
    out->r = (uint8_t)face_clamp(a->r + ((int32_t)(b->r - a->r) * cs) / 256, 0, 255);
    out->g = (uint8_t)face_clamp(a->g + ((int32_t)(b->g - a->g) * cs) / 256, 0, 255);
    out->b = (uint8_t)face_clamp(a->b + ((int32_t)(b->b - a->b) * cs) / 256, 0, 255);
}

#undef BLEND_I16
#undef BLEND_U16
#undef BLEND_I8

/* ---- Pixel rasterization -------------------------------------------------- */

typedef struct {
    uint16_t *fb;
    int32_t w;
    int32_t h;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint16_t rgb; /* pre-packed RGB565 for the current solid colour */
    int32_t glow;
    int32_t weight; /* Q8 0..256 shape crossfade weight */
    int32_t roundness_q8; /* style r_q8: 256 = reference squircle, >256 rounder */
} face_draw_ctx_t;

static inline int32_t face_floor_px(int32_t q4) {
    if (q4 >= 0) {
        return q4 >> FACE_FIX_SHIFT;
    }
    return -(((-q4) + FACE_FIX - 1) >> FACE_FIX_SHIFT);
}

static inline int32_t face_pixel_center_q4(int32_t pixel) {
    return pixel * FACE_FIX + FACE_FIX / 2;
}

static inline uint16_t face_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((uint16_t)(r & 0xF8u) << 8) |
                      ((uint16_t)(g & 0xFCu) << 3) |
                      ((uint16_t)b >> 3));
}

static inline void face_blend_rgb_pixel(face_draw_ctx_t *ctx, int32_t x, int32_t y,
                                        uint8_t fr, uint8_t fg, uint8_t fb,
                                        int32_t alpha) {
    if (alpha <= 0 || x < 0 || y < 0 || x >= ctx->w || y >= ctx->h) {
        return;
    }
    if (alpha > 255) alpha = 255;
    int32_t a = (alpha * ctx->weight) / 256;
    /* Drop sub-3% coverage: RGB565's 5-bit blue channel quantizes those to
     * stray green-only pixels when faint glow layers overlap. */
    if (a < 8) return;
    if (a > 255) a = 255;

    uint16_t *p = &ctx->fb[y * ctx->w + x];
    if (a >= 255) {
        *p = face_rgb565(fr, fg, fb);
        return;
    }

    uint32_t sr = ((uint32_t)fr * (uint32_t)a) / 255u;
    uint32_t sg = ((uint32_t)fg * (uint32_t)a) / 255u;
    uint32_t sb = ((uint32_t)fb * (uint32_t)a) / 255u;
    uint16_t dst = *p;
    if (dst == 0u) {
        /* Over pure black the blend is simply the scaled foreground colour. */
        *p = face_rgb565((uint8_t)sr, (uint8_t)sg, (uint8_t)sb);
        return;
    }

    /* Standard source-over compositing: overlapping strokes (X arms, spiral
     * coils, tears over eyes) stay at the expression colour instead of
     * accumulating additively toward white. */
    uint32_t inv = 255u - (uint32_t)a;
    uint32_t dr = (uint32_t)((dst >> 11) & 0x1Fu);
    uint32_t dg = (uint32_t)((dst >> 5) & 0x3Fu);
    uint32_t db = (uint32_t)(dst & 0x1Fu);
    dr = (dr << 3) | (dr >> 2);
    dg = (dg << 2) | (dg >> 4);
    db = (db << 3) | (db >> 2);
    uint32_t nr = (dr * inv) / 255u + sr;
    uint32_t ng = (dg * inv) / 255u + sg;
    uint32_t nb = (db * inv) / 255u + sb;
    if (nr > 255u) nr = 255u;
    if (ng > 255u) ng = 255u;
    if (nb > 255u) nb = 255u;
    *p = face_rgb565((uint8_t)nr, (uint8_t)ng, (uint8_t)nb);
}

static inline void face_blend_pixel(face_draw_ctx_t *ctx, int32_t x, int32_t y,
                                    int32_t alpha) {
    face_blend_rgb_pixel(ctx, x, y, ctx->r, ctx->g, ctx->b, alpha);
}

/* Signed distance (Q4) to alpha: solid inside, 1px anti-aliased edge, then a
 * soft glow falloff outside. */
static inline int32_t face_shade_alpha(int32_t d_q4, int32_t glow_q4) {
    const int32_t edge = FACE_FIX / 2; /* 0.5 px */
    int32_t alpha = 0;
    if (d_q4 <= -edge) {
        alpha = 255;
    } else if (d_q4 < edge) {
        alpha = ((edge - d_q4) * 255) / (2 * edge);
    }
    if (d_q4 > 0 && glow_q4 > 0 && d_q4 < glow_q4) {
        int32_t t = 256 - (int32_t)(((int64_t)d_q4 * 256) / glow_q4);
        if (t > 0) {
            int32_t g = (int32_t)(((int64_t)t * t * 96) / (256 * 256));
            alpha += g;
            if (alpha > 255) alpha = 255;
        }
    }
    return alpha;
}

/* Reference-matched squircle eye: superellipse |x/a|^4 + |y/b|^4 = 1
 * (the fitted reference contour is n~=3.72; n=4 is visually identical),
 * with the reference's soft inner rim: full cyan interior until ~80% of
 * the radius, smoothly dimming to a dark teal rim at ~95%, then a crisp
 * anti-aliased edge against pure black. No broad outer halo is drawn for
 * the main eyes, matching the reference image's clean black surround.
 * `r_q8` above 256 blends the contour smoothly toward an ellipse (rounder
 * expressions such as surprised/sleepy), keeping expression variety. */
static void face_draw_round_rect(face_draw_ctx_t *ctx,
                                 int32_t cx, int32_t cy,
                                 int32_t hw, int32_t hh,
                                 int32_t rad, int32_t tilt_q8) {
    if (hw < 1 || hh < 1) return;
    (void)rad; /* corner-radius hint is superseded by squircle roundness */
    int32_t shear_v = (int32_t)(((int64_t)face_abs(tilt_q8) * hw) / 256);

    int32_t xmin = face_floor_px(cx - hw) - 1;
    int32_t xmax = face_floor_px(cx + hw) + 1;
    int32_t ymin = face_floor_px(cy - hh - shear_v) - 1;
    int32_t ymax = face_floor_px(cy + hh + shear_v) + 1;
    if (xmin < 0) xmin = 0;
    if (ymin < 0) ymin = 0;
    if (xmax >= ctx->w) xmax = ctx->w - 1;
    if (ymax >= ctx->h) ymax = ctx->h - 1;
    if (xmin > xmax || ymin > ymax) return;

    /* Q16 reciprocals of the half-sizes in Q4 pixels: u_q16 = ax * inv >> 16. */
    uint32_t inv_hw_q16 = (uint32_t)(((uint64_t)1u << 32) / (uint32_t)hw);
    uint32_t inv_hh_q16 = (uint32_t)(((uint64_t)1u << 32) / (uint32_t)hh);

    /* 256 (default) = reference squircle; larger r_q8 blends toward a circle. */
    int32_t round_q8 = ctx->roundness_q8;
    int32_t mix_q8 = 0;
    if (round_q8 > 256) {
        mix_q8 = (round_q8 - 256) * 2;
        if (mix_q8 > 256) mix_q8 = 256;
    }

    /* Radial shading thresholds in Q16 implicit-field units. For n=4:
     * rho=0.80 -> 0.4096, rho=0.95 -> 0.8145; for a circle: 0.64 / 0.9025. */
    int32_t full_f_q16 = 26844 + ((41943 - 26844) * mix_q8) / 256;
    int32_t rim_f_q16 = 53379 + ((59146 - 53379) * mix_q8) / 256;
    const int32_t rim_shade_q8 = 188; /* 0.734 x brightness, like reference rim */

    for (int32_t y = ymin; y <= ymax; ++y) {
        int32_t py = face_pixel_center_q4(y);
        int32_t dy = py - cy;
        for (int32_t x = xmin; x <= xmax; ++x) {
            int32_t px = face_pixel_center_q4(x);
            int32_t dx = px - cx;
            int32_t ly = dy;
            if (tilt_q8 != 0) {
                ly -= (int32_t)(((int64_t)dx * tilt_q8) / 256);
            }
            uint32_t ax = (uint32_t)face_abs(dx);
            uint32_t ay = (uint32_t)face_abs(ly);
            uint32_t u = (uint32_t)(((uint64_t)ax * inv_hw_q16) >> 16);
            uint32_t v = (uint32_t)(((uint64_t)ay * inv_hh_q16) >> 16);
            if (u > 0x20000u) u = 0x20000u;
            if (v > 0x20000u) v = 0x20000u;

            uint32_t u2 = (uint32_t)(((uint64_t)u * u) >> 16); /* u^2 Q16 */
            uint32_t v2 = (uint32_t)(((uint64_t)v * v) >> 16);
            uint32_t f2 = u2 + v2; /* ellipse field, Q16 */
            uint32_t f4 = (uint32_t)((((uint64_t)u2 * u2) +
                                      ((uint64_t)v2 * v2)) >> 16);
            int64_t fdiff = (int64_t)f2 - (int64_t)f4;
            int32_t f_q16 = (int32_t)((int64_t)f4 + ((fdiff * mix_q8) >> 8));

            /* Analytic anti-aliasing via implicit-field gradient. */
            uint32_t u3 = (uint32_t)(((uint64_t)u2 * u) >> 16);
            uint32_t v3 = (uint32_t)(((uint64_t)v2 * v) >> 16);
            int32_t fu4 = (int32_t)(u3 << 2);
            int32_t fv4 = (int32_t)(v3 << 2);
            int32_t fu2 = (int32_t)(u << 1);
            int32_t fv2 = (int32_t)(v << 1);
            int32_t fu = fu4 + (int32_t)(((int64_t)(fu2 - fu4) * mix_q8) >> 8);
            int32_t fv = fv4 + (int32_t)(((int64_t)(fv2 - fv4) * mix_q8) >> 8);
            int32_t gx = (int32_t)(((int64_t)fu * (int64_t)inv_hw_q16) >> 28);
            int32_t gy = (int32_t)(((int64_t)fv * (int64_t)inv_hh_q16) >> 28);
            int32_t grad = face_dist_approx(gx, gy);

            int32_t alpha = 255;
            if (grad >= 16) {
                int32_t num = (f_q16 - 65536) * 256;
                int32_t d_q8 = num / grad;
                if (d_q8 >= 128) continue;
                alpha = ((128 - d_q8) * 255) / 256;
                if (alpha <= 0) continue;
                if (alpha > 255) alpha = 255;
            } else if (f_q16 > 65536) {
                continue;
            }

            int32_t shade_q8 = 256;
            if (f_q16 > full_f_q16) {
                if (f_q16 >= rim_f_q16) {
                    shade_q8 = rim_shade_q8;
                } else {
                    int32_t t = ((f_q16 - full_f_q16) * 256) /
                                (rim_f_q16 - full_f_q16);
                    int32_t t2 = (t * t) >> 8;
                    int32_t sm = (int32_t)(((int64_t)t2 * (768 - 2 * t)) >> 8);
                    shade_q8 = 256 - (((256 - rim_shade_q8) * sm) >> 8);
                }
            }
            uint8_t sr = (uint8_t)(((int32_t)ctx->r * shade_q8 + 128) >> 8);
            uint8_t sg = (uint8_t)(((int32_t)ctx->g * shade_q8 + 128) >> 8);
            uint8_t sb = (uint8_t)(((int32_t)ctx->b * shade_q8 + 128) >> 8);
            face_blend_rgb_pixel(ctx, x, y, sr, sg, sb, alpha);
        }
    }
}

static void face_draw_happy_arc(face_draw_ctx_t *ctx,
                                int32_t cx, int32_t cy,
                                int32_t hw, int32_t hh, int32_t tilt_q8) {
    if (hw < 1 || hh < 1) return;
    int32_t glow = ctx->glow;
    int32_t aw = (hw * 15) / 16;
    if (aw < 4) aw = 4;
    int32_t y_peak = -(hh * 60) / 100;
    int32_t dy_span = (hh * 90) / 100;
    int32_t y_end = y_peak + dy_span;
    int32_t th = face_min((hw * 15) / 100, (hh * 85) / 100);
    if (th < 2) th = 2;
    int32_t shear_v = (int32_t)(((int64_t)face_abs(tilt_q8) * aw) / 256);

    int32_t xmin = face_floor_px(cx - aw - th - glow) - 1;
    int32_t xmax = face_floor_px(cx + aw + th + glow) + 1;
    int32_t top = face_min(y_peak, y_end) - th - glow - shear_v;
    int32_t bot = face_max(y_peak, y_end) + th + glow + shear_v;
    int32_t ymin = face_floor_px(cy + top) - 1;
    int32_t ymax = face_floor_px(cy + bot) + 1;
    if (xmin < 0) xmin = 0;
    if (ymin < 0) ymin = 0;
    if (xmax >= ctx->w) xmax = ctx->w - 1;
    if (ymax >= ctx->h) ymax = ctx->h - 1;

    int64_t aw2 = (int64_t)aw * aw;
    for (int32_t y = ymin; y <= ymax; ++y) {
        int32_t py = face_pixel_center_q4(y);
        int32_t dy = py - cy;
        for (int32_t x = xmin; x <= xmax; ++x) {
            int32_t px = face_pixel_center_q4(x);
            int32_t dx = px - cx;
            int32_t ly = dy - (int32_t)(((int64_t)dx * tilt_q8) / 256);
            int32_t adx = face_abs(dx);
            int32_t d;
            if (adx <= aw) {
                int32_t yc = y_peak + (int32_t)(((int64_t)dy_span * dx * dx) / aw2);
                d = face_abs(ly - yc) - th;
            } else {
                int32_t ex = adx - aw;
                int32_t ey = ly - y_end;
                d = face_dist_approx(ex, ey) - th;
            }
            if (d < glow) {
                face_blend_pixel(ctx, x, y, face_shade_alpha(d, glow));
            }
        }
    }
}

static void face_draw_heart(face_draw_ctx_t *ctx,
                            int32_t cx, int32_t cy,
                            int32_t hw, int32_t hh, int32_t tilt_q8) {
    if (hw < 2 || hh < 2) return;
    int32_t glow = ctx->glow;
    int32_t lr = face_min((hw * 55) / 100, (hh * 40) / 100);
    if (lr < 2) lr = 2;
    int32_t lcx = (hw * 43) / 100;
    int32_t lcy = -(hh * 35) / 100;
    int32_t rx = (hw * 84) / 100;
    int32_t ry = (hh * 52) / 100;
    int32_t cy_d = (hh * 40) / 100;
    int32_t denom = face_dist_approx(rx, ry);
    if (denom < 1) denom = 1;
    int32_t rxy = rx * ry;
    int32_t shear_v = (int32_t)(((int64_t)face_abs(tilt_q8) * hw) / 256);

    int32_t xmin = face_floor_px(cx - hw - glow - FACE_FIX) - 1;
    int32_t xmax = face_floor_px(cx + hw + glow + FACE_FIX) + 1;
    int32_t ymin = face_floor_px(cy - hh - glow - shear_v - FACE_FIX) - 1;
    int32_t ymax = face_floor_px(cy + hh + glow + shear_v + FACE_FIX) + 1;
    if (xmin < 0) xmin = 0;
    if (ymin < 0) ymin = 0;
    if (xmax >= ctx->w) xmax = ctx->w - 1;
    if (ymax >= ctx->h) ymax = ctx->h - 1;

    for (int32_t y = ymin; y <= ymax; ++y) {
        int32_t py = face_pixel_center_q4(y);
        int32_t dy = py - cy;
        for (int32_t x = xmin; x <= xmax; ++x) {
            int32_t px = face_pixel_center_q4(x);
            int32_t dx = px - cx;
            int32_t ly = dy - (int32_t)(((int64_t)dx * tilt_q8) / 256);
            int32_t adx = face_abs(dx);
            /* Bottom diamond/V of the heart */
            int32_t v = adx * ry + face_abs(ly - cy_d) * rx - rxy;
            int32_t d = v / denom;
            /* Two rounded lobes */
            int32_t ex = adx - lcx;
            int32_t ey = ly - lcy;
            int32_t dl = face_dist_approx(ex, ey) - lr;
            if (dl < d) d = dl;
            if (d < glow) {
                face_blend_pixel(ctx, x, y, face_shade_alpha(d, glow));
            }
        }
    }
}

static void face_draw_x(face_draw_ctx_t *ctx,
                        int32_t cx, int32_t cy,
                        int32_t hw, int32_t hh, int32_t tilt_q8) {
    if (hw < 2 || hh < 2) return;
    int32_t glow = ctx->glow;
    int32_t ex = (hw * 62) / 100;
    int32_t ey = (hh * 62) / 100;
    int32_t th = face_min(hw, hh) * 22 / 100;
    if (th < 2) th = 2;
    int32_t shear_v = (int32_t)(((int64_t)face_abs(tilt_q8) * ex) / 256);

    int32_t xmin = face_floor_px(cx - ex - th - glow) - 1;
    int32_t xmax = face_floor_px(cx + ex + th + glow) + 1;
    int32_t ymin = face_floor_px(cy - ey - th - glow - shear_v) - 1;
    int32_t ymax = face_floor_px(cy + ey + th + glow + shear_v) + 1;
    if (xmin < 0) xmin = 0;
    if (ymin < 0) ymin = 0;
    if (xmax >= ctx->w) xmax = ctx->w - 1;
    if (ymax >= ctx->h) ymax = ctx->h - 1;

    for (int32_t y = ymin; y <= ymax; ++y) {
        int32_t py = face_pixel_center_q4(y);
        int32_t dy = py - cy;
        for (int32_t x = xmin; x <= xmax; ++x) {
            int32_t px = face_pixel_center_q4(x);
            int32_t dx = px - cx;
            int32_t ly = dy - (int32_t)(((int64_t)dx * tilt_q8) / 256);
            int32_t d1 = face_seg_dist(dx, ly, -ex, -ey, ex, ey) - th;
            int32_t d2 = face_seg_dist(dx, ly, -ex, ey, ex, -ey) - th;
            int32_t d = face_min(d1, d2);
            if (d < glow) {
                face_blend_pixel(ctx, x, y, face_shade_alpha(d, glow));
            }
        }
    }
}

static void face_draw_local_capsule(face_draw_ctx_t *ctx,
                                    int32_t cx, int32_t cy,
                                    int32_t ax, int32_t ay,
                                    int32_t bx, int32_t by, int32_t th) {
    int32_t glow = ctx->glow;
    int32_t lx0 = face_min(ax, bx) - th - glow;
    int32_t lx1 = face_max(ax, bx) + th + glow;
    int32_t ly0 = face_min(ay, by) - th - glow;
    int32_t ly1 = face_max(ay, by) + th + glow;
    int32_t xmin = face_floor_px(cx + lx0) - 1;
    int32_t xmax = face_floor_px(cx + lx1) + 1;
    int32_t ymin = face_floor_px(cy + ly0) - 1;
    int32_t ymax = face_floor_px(cy + ly1) + 1;
    if (xmin < 0) xmin = 0;
    if (ymin < 0) ymin = 0;
    if (xmax >= ctx->w) xmax = ctx->w - 1;
    if (ymax >= ctx->h) ymax = ctx->h - 1;
    for (int32_t y = ymin; y <= ymax; ++y) {
        int32_t py = face_pixel_center_q4(y) - cy;
        for (int32_t x = xmin; x <= xmax; ++x) {
            int32_t px = face_pixel_center_q4(x) - cx;
            int32_t d = face_seg_dist(px, py, ax, ay, bx, by) - th;
            if (d < glow) {
                face_blend_pixel(ctx, x, y, face_shade_alpha(d, glow));
            }
        }
    }
}

static void face_draw_spiral(face_draw_ctx_t *ctx,
                             int32_t cx, int32_t cy,
                             int32_t hw, int32_t hh, uint32_t now_ms) {
    if (hw < 2 || hh < 2) return;
    int32_t th = face_min(hw, hh) * 11 / 100;
    if (th < 2) th = 2;
    enum { SPIRAL_SEGS = 18 };
    uint32_t rot = (now_ms * 1024u) / 1700u;
    int32_t rxn = (hw * 92) / 100;
    int32_t ryn = (hh * 92) / 100;
    int32_t prev_x = 0;
    int32_t prev_y = 0;
    for (int32_t i = 0; i <= SPIRAL_SEGS; ++i) {
        int32_t num = i + 2;
        int32_t rx = (rxn * num) / (SPIRAL_SEGS + 2);
        int32_t ry = (ryn * num) / (SPIRAL_SEGS + 2);
        uint32_t phase = rot + (uint32_t)((i * 2048) / SPIRAL_SEGS); /* 2 turns */
        int32_t cp = face_cos_q8(phase);
        int32_t sp = face_sin_q8(phase);
        int32_t lx = face_scale_q8(rx, cp);
        int32_t ly = face_scale_q8(ry, sp);
        if (i > 0) {
            face_draw_local_capsule(ctx, cx, cy, prev_x, prev_y, lx, ly, th);
        }
        prev_x = lx;
        prev_y = ly;
    }
}

/* ---- Symbols / accents ---------------------------------------------------- */

static void face_draw_abs_capsule(face_draw_ctx_t *ctx,
                                  int32_t x0, int32_t y0,
                                  int32_t x1, int32_t y1,
                                  int32_t th, int32_t alpha_q8) {
    if (alpha_q8 <= 0) return;
    face_draw_ctx_t c = *ctx;
    c.weight = (ctx->weight * alpha_q8) / 256;
    if (c.weight <= 0) return;
    int32_t glow = c.glow;
    int32_t xmin = face_floor_px(face_min(x0, x1) - th - glow) - 1;
    int32_t xmax = face_floor_px(face_max(x0, x1) + th + glow) + 1;
    int32_t ymin = face_floor_px(face_min(y0, y1) - th - glow) - 1;
    int32_t ymax = face_floor_px(face_max(y0, y1) + th + glow) + 1;
    if (xmin < 0) xmin = 0;
    if (ymin < 0) ymin = 0;
    if (xmax >= c.w) xmax = c.w - 1;
    if (ymax >= c.h) ymax = c.h - 1;
    for (int32_t y = ymin; y <= ymax; ++y) {
        int32_t py = face_pixel_center_q4(y);
        for (int32_t x = xmin; x <= xmax; ++x) {
            int32_t px = face_pixel_center_q4(x);
            int32_t d = face_seg_dist(px, py, x0, y0, x1, y1) - th;
            if (d < glow) {
                face_blend_pixel(&c, x, y, face_shade_alpha(d, glow));
            }
        }
    }
}

static void face_draw_tears(const face_draw_ctx_t *base_ctx, const buno_face_t *f,
                            uint32_t now_ms, int32_t size_ref) {
    int32_t cx[2] = { f->left_cx_q4, f->right_cx_q4 };
    int32_t cy = f->eye_cy_q4;
    int32_t hw[2] = { f->left_w_q4 / 2, f->right_w_q4 / 2 };
    int32_t hh[2] = { f->left_h_q4 / 2, f->right_h_q4 / 2 };
    int32_t th = (int32_t)(((int64_t)4 * FACE_FIX * size_ref) / 240);
    if (th < 24) th = 24;
    int32_t fall_q4 = (int32_t)(((int64_t)68 * FACE_FIX * size_ref) / 240);
    int32_t seg_q4 = (int32_t)(((int64_t)7 * FACE_FIX * size_ref) / 240);
    const uint32_t period = 1150u;

    face_draw_ctx_t c = *base_ctx;
    c.r = 145;
    c.g = 226;
    c.b = 255;
    c.rgb = face_rgb565(c.r, c.g, c.b);
    c.weight = 256;

    for (int side = 0; side < 2; ++side) {
        uint32_t t = now_ms + (side ? 520u : 0u);
        int32_t p = (int32_t)(((t % period) * 256u) / period);
        int32_t grav = (p * p) / 256;
        int32_t yoff = (int32_t)(((int64_t)fall_q4 * grav) / 256);
        int32_t alpha = 256;
        if (p < 28) {
            alpha = (p * 256) / 28;
        } else if (p > 196) {
            alpha = ((256 - p) * 256) / 60;
        }
        int32_t outer_x = (side == 0)
            ? (cx[0] - hw[0] + (hw[0] * 18) / 100)
            : (cx[1] + hw[1] - (hw[1] * 18) / 100);
        int32_t y = cy + (hh[side] * 72) / 100 + yoff;
        face_draw_abs_capsule(&c, outer_x, y - seg_q4, outer_x, y + seg_q4, th, alpha);
    }
}

static void face_draw_think_dots(const face_draw_ctx_t *base_ctx,
                                 const buno_face_t *f, uint32_t now_ms) {
    face_draw_ctx_t c = *base_ctx;
    c.weight = 256;
    int32_t radius = (int32_t)(((int64_t)3 * FACE_FIX * face_min(f->width, f->height)) / 240);
    if (radius < 16) radius = 16;
    /* Floating thought bubbles up and to the right of the eyes. */
    int32_t start_x = (int32_t)(((int64_t)f->width * 78 / 100) * FACE_FIX);
    int32_t start_y = (int32_t)(((int64_t)f->height * 17 / 100) * FACE_FIX);
    int32_t step_x = (int32_t)(((int64_t)f->width * 7 / 100) * FACE_FIX);
    int32_t step_y = (int32_t)(((int64_t)f->height * 5 / 100) * FACE_FIX);
    for (int i = 0; i < 3; ++i) {
        int32_t x = start_x + i * step_x;
        int32_t y = start_y - i * step_y;
        uint32_t phase = (((now_ms % 1000u) * 1024u) / 1000u +
                          (uint32_t)i * 300u) % 1024u;
        int32_t s = face_sin_q8(phase);
        int32_t alpha = 70 + ((s + 256) * 165) / 512;
        int32_t r = radius - i * (radius / 5);
        face_draw_abs_capsule(&c, x, y, x, y, r, alpha);
    }
}

/* ---- Blink / gaze / idle animation state ---------------------------------- */

static void face_trigger_blink(buno_face_t *f, uint32_t now_ms,
                               const buno_face_style_t *style,
                               bool forced, bool second_cycle) {
    f->blink_active = true;
    f->blink_t0 = now_ms;
    f->blink_forced = forced;
    f->blink_second_cycle = second_cycle;
    f->blink_q8 = 0;

    int32_t slow = face_clamp(style->blink_slow_q8, 160, 700);
    bool long_blink = false;
    if (!second_cycle && style->sleepy_full_close &&
        (face_rand(f) % 100u) < 30u) {
        long_blink = true;
    }

    int32_t close_ms;
    int32_t hold_ms;
    int32_t open_ms;
    if (second_cycle) {
        close_ms = face_scale_q8(70, slow);
        hold_ms = 35;
        open_ms = face_scale_q8(92, slow);
    } else {
        uint32_t close_jitter = face_rand_range(f, 0, 35);
        uint32_t open_jitter = face_rand_range(f, 0, 40);
        close_ms = face_scale_q8(80 + (int32_t)close_jitter, slow);
        hold_ms = long_blink ? (450 + (int32_t)face_rand_range(f, 0, 400)) : 40;
        open_ms = face_scale_q8(100 + (int32_t)open_jitter, slow);
    }
    if (close_ms < 24) close_ms = 24;
    if (open_ms < 30) open_ms = 30;
    if (close_ms > 1000) close_ms = 1000;
    if (hold_ms > 2500) hold_ms = 2500;
    if (open_ms > 1200) open_ms = 1200;
    f->blink_close_ms = (uint16_t)close_ms;
    f->blink_hold_ms = (uint16_t)hold_ms;
    f->blink_open_ms = (uint16_t)open_ms;

    if (!second_cycle) {
        uint32_t lo = style->blink_min_ms;
        uint32_t hi = style->blink_max_ms;
        f->next_blink_ms = now_ms + face_rand_range(f, lo, hi);
        f->double_pending = (!long_blink) && ((face_rand(f) % 100u) < 20u);
        f->double_waiting = false;
    } else {
        f->double_pending = false;
    }
}

static void face_update_blink(buno_face_t *f, uint32_t now_ms, bool blink_pulse,
                              const buno_face_style_t *style) {
    bool pulse_edge = blink_pulse && !f->prev_blink_pulse;
    f->prev_blink_pulse = blink_pulse;

    if (!f->blink_active) {
        if (pulse_edge) {
            f->double_waiting = false;
            f->double_pending = false;
            face_trigger_blink(f, now_ms, style, true, false);
        } else if (f->double_waiting && (int32_t)(now_ms - f->double_at_ms) >= 0) {
            f->double_waiting = false;
            face_trigger_blink(f, now_ms, style, true, true);
        } else if ((int32_t)(now_ms - f->next_blink_ms) >= 0) {
            face_trigger_blink(f, now_ms, style, false, false);
        }
    }

    int32_t q = 0;
    if (f->blink_active) {
        uint32_t t = now_ms - f->blink_t0;
        uint32_t close_ms = f->blink_close_ms;
        uint32_t hold_ms = f->blink_hold_ms;
        uint32_t open_ms = f->blink_open_ms;
        uint32_t total = close_ms + hold_ms + open_ms;
        if (t < close_ms) {
            int32_t p = (int32_t)((t * 256u) / close_ms);
            q = face_ease_in_out_cubic_q8(p);
        } else if (t < close_ms + hold_ms) {
            q = 256;
        } else if (t < total) {
            int32_t p = (int32_t)(((t - close_ms - hold_ms) * 256u) / open_ms);
            q = 256 - face_blink_open_curve_q8(p);
        } else {
            q = 0;
            f->blink_active = false;
            if (!f->blink_second_cycle && f->double_pending) {
                f->double_pending = false;
                f->double_waiting = true;
                f->double_at_ms = f->blink_t0 + total + 110u;
            }
        }
    }
    f->blink_q8 = (int16_t)q;
}

static void face_update_saccade(buno_face_t *f, uint32_t now_ms,
                                int32_t idle_amp_q8) {
    int32_t amp = face_clamp(idle_amp_q8, 64, 512);
    switch (f->saccade_phase) {
        case 0:
            f->sacc_cur_x = 0;
            f->sacc_cur_y = 0;
            f->sacc_activity_q8 = 0;
            if ((int32_t)(now_ms - f->next_saccade_ms) >= 0) {
                int32_t ax = (int32_t)face_rand_range(f, 4, 9);
                int32_t ay = (int32_t)face_rand_range(f, 0, 4) - 2;
                ax = face_scale_q8(ax, amp);
                ay = face_scale_q8(ay, amp);
                if (ax == 0) ax = 1;
                if (face_rand(f) & 1u) ax = -ax;
                if (ay != 0 && (face_rand(f) & 1u)) ay = -ay;
                f->sacc_from_x = 0;
                f->sacc_from_y = 0;
                f->sacc_to_x = ax * FACE_FIX;
                f->sacc_to_y = ay * FACE_FIX;
                f->sacc_move_start_ms = now_ms;
                f->sacc_move_dur_ms = (uint16_t)face_rand_range(f, 140, 230);
                f->saccade_phase = 1;
            }
            break;
        case 1: {
            uint32_t el = now_ms - f->sacc_move_start_ms;
            if (el >= f->sacc_move_dur_ms) {
                f->sacc_cur_x = f->sacc_to_x;
                f->sacc_cur_y = f->sacc_to_y;
                f->sacc_activity_q8 = 0;
                f->saccade_phase = 2;
                f->sacc_hold_until_ms = now_ms + face_rand_range(f, 350, 900);
            } else {
                int32_t p = (int32_t)((el * 256u) / f->sacc_move_dur_ms);
                int32_t q = face_ease_out_back_q8(p);
                f->sacc_cur_x = f->sacc_from_x +
                    ((f->sacc_to_x - f->sacc_from_x) * q) / 256;
                f->sacc_cur_y = f->sacc_from_y +
                    ((f->sacc_to_y - f->sacc_from_y) * q) / 256;
                f->sacc_activity_q8 = (int16_t)face_clamp((p * (256 - p)) / 64, 0, 256);
            }
            break;
        }
        case 2:
            f->sacc_cur_x = f->sacc_to_x;
            f->sacc_cur_y = f->sacc_to_y;
            f->sacc_activity_q8 = 0;
            if ((int32_t)(now_ms - f->sacc_hold_until_ms) >= 0) {
                f->sacc_from_x = f->sacc_cur_x;
                f->sacc_from_y = f->sacc_cur_y;
                f->sacc_to_x = 0;
                f->sacc_to_y = 0;
                f->sacc_move_start_ms = now_ms;
                f->sacc_move_dur_ms = (uint16_t)face_rand_range(f, 180, 260);
                f->saccade_phase = 3;
            }
            break;
        case 3:
        default: {
            uint32_t el = now_ms - f->sacc_move_start_ms;
            if (el >= f->sacc_move_dur_ms) {
                f->sacc_cur_x = 0;
                f->sacc_cur_y = 0;
                f->sacc_activity_q8 = 0;
                f->saccade_phase = 0;
                /* Combined idle+move+hold+return cadence stays ~1.5-4 s. */
                f->next_saccade_ms = now_ms + face_rand_range(f, 1100, 2900);
            } else {
                int32_t p = (int32_t)((el * 256u) / f->sacc_move_dur_ms);
                int32_t q = face_ease_in_out_cubic_q8(p);
                f->sacc_cur_x = f->sacc_from_x -
                    ((f->sacc_from_x - f->sacc_to_x) * q) / 256;
                f->sacc_cur_y = f->sacc_from_y -
                    ((f->sacc_from_y - f->sacc_to_y) * q) / 256;
                f->sacc_activity_q8 = (int16_t)((p * (256 - p)) / 128);
            }
            break;
        }
    }
}

/* ---- Public API ----------------------------------------------------------- */

void buno_face_init(buno_face_t *face, uint16_t width, uint16_t height,
                    uint32_t now_ms, uint32_t seed) {
    if (face == NULL) return;
    memset(face, 0, sizeof(*face));
    if (width == 0u) width = BUNO_FACE_DEFAULT_W;
    if (height == 0u) height = BUNO_FACE_DEFAULT_H;
    face->width = width;
    face->height = height;
    face->rng = face_hash_seed(seed ? seed : 0x42554E4Fu, 0xA5u);
    face->start_ms = now_ms;
    face->last_ms = now_ms;
    face->trans_start_ms = now_ms - 2000u;
    face->next_blink_ms = now_ms + face_rand_range(face, 2500, 5000);
    face->next_saccade_ms = now_ms + face_rand_range(face, 1100, 2900);
    face->initialized = true;
}

static void face_draw_one_shape(face_draw_ctx_t *ctx, uint8_t shape,
                                int32_t cx, int32_t cy,
                                int32_t hw, int32_t hh,
                                int32_t rad, int32_t tilt_q8,
                                int32_t weight_q8, uint32_t now_ms) {
    if (weight_q8 <= 0) return;
    face_draw_ctx_t c = *ctx;
    c.weight = (ctx->weight * weight_q8) / 256;
    if (c.weight <= 0) return;
    switch (shape) {
        case BUNO_FACE_SHAPE_HAPPY_ARC:
            face_draw_happy_arc(&c, cx, cy, hw, hh, tilt_q8);
            break;
        case BUNO_FACE_SHAPE_HEART:
            face_draw_heart(&c, cx, cy, hw, hh, tilt_q8);
            break;
        case BUNO_FACE_SHAPE_X:
            face_draw_x(&c, cx, cy, hw, hh, tilt_q8);
            break;
        case BUNO_FACE_SHAPE_SPIRAL:
            face_draw_spiral(&c, cx, cy, hw, hh, now_ms);
            break;
        case BUNO_FACE_SHAPE_ROUND_RECT:
        default:
            face_draw_round_rect(&c, cx, cy, hw, hh, rad, tilt_q8);
            break;
    }
}

void buno_face_render(buno_face_t *face,
                      uint8_t expr_base,
                      uint8_t intensity,
                      uint8_t modifier,
                      int8_t gaze_x,
                      int8_t gaze_y,
                      bool blink_pulse,
                      uint8_t mouth_level,
                      uint32_t now_ms,
                      uint16_t *fb) {
    if (face == NULL || fb == NULL) return;
    if (!face->initialized) {
        buno_face_init(face, BUNO_FACE_DEFAULT_W, BUNO_FACE_DEFAULT_H,
                       now_ms, 0x42554E4Fu);
    }
    if (face->width == 0u || face->height == 0u) return;

    size_t pixel_count = (size_t)face->width * (size_t)face->height;
    memset(fb, 0, pixel_count * sizeof(uint16_t));

    uint32_t dt_u = now_ms - face->last_ms;
    int32_t dt = (dt_u > 200u) ? 200 : (int32_t)dt_u;
    face->last_ms = now_ms;
    face->frame_count++;

    if (expr_base >= BUNO_EXPR_BASE_COUNT) expr_base = BUNO_EXPR_BASE_NEUTRAL;
    if (intensity < 1u) intensity = 1u;
    if (intensity > 3u) intensity = 3u;
    if (modifier >= BUNO_EXPR_MODIFIER_COUNT) modifier = BUNO_EXPR_MODIFIER_NONE;

    uint8_t eff_mod = (modifier == BUNO_EXPR_MODIFIER_TALKING)
        ? BUNO_EXPR_MODIFIER_NONE : modifier;
    uint8_t active_eff = (face->active_modifier == BUNO_EXPR_MODIFIER_TALKING)
        ? BUNO_EXPR_MODIFIER_NONE : face->active_modifier;

    if (!face->style_valid || expr_base != face->active_base ||
        intensity != face->active_intensity || eff_mod != active_eff) {
        buno_face_style_t next;
        buno_face_build_style(expr_base, intensity, modifier, &next);
        if (!face->style_valid) {
            face->cur = next;
            face->prev = next;
            face->has_prev = false;
            face->trans_start_ms = now_ms - 2000u;
            face->style_valid = true;
        } else {
            buno_face_style_t snap = face->cur;
            if (face->has_prev) {
                int32_t el = (int32_t)(now_ms - face->trans_start_ms);
                if (el < 0) el = 0;
                if (el < face->trans_dur_ms) {
                    int32_t p = (el * 256) / face->trans_dur_ms;
                    int32_t spring = face_spring_curve_q8(p);
                    face_style_blend(&face->prev, &face->cur, spring, &snap);
                    snap.shape = face->cur.shape;
                    snap.right_shape = face->cur.right_shape;
                }
            }
            face->prev = snap;
            face->cur = next;
            face->has_prev = true;
            face->trans_start_ms = now_ms;
            face->trans_dur_ms = 220;
        }
        face->active_base = expr_base;
        face->active_intensity = intensity;
        face->active_modifier = modifier;
    }

    /* Resolve current visual style (crossfade / spring transition). */
    buno_face_style_t vis;
    uint8_t cur_left_shape = face_resolve_shape(&face->cur, false);
    uint8_t cur_right_shape = face_resolve_shape(&face->cur, true);
    uint8_t prev_left_shape = cur_left_shape;
    uint8_t prev_right_shape = cur_right_shape;
    int32_t left_shape_w = 256;
    int32_t right_shape_w = 256;
    bool left_shape_morph = false;
    bool right_shape_morph = false;

    if (face->has_prev) {
        int32_t el = (int32_t)(now_ms - face->trans_start_ms);
        if (el < 0) el = 0;
        if (el >= (int32_t)face->trans_dur_ms) {
            face->prev = face->cur;
            face->has_prev = false;
            vis = face->cur;
        } else {
            int32_t p = (el * 256) / (int32_t)face->trans_dur_ms;
            int32_t spring = face_spring_curve_q8(p);
            int32_t smooth = face_ease_in_out_cubic_q8(p);
            face_style_blend(&face->prev, &face->cur, spring, &vis);
            vis.shape = cur_left_shape;
            vis.right_shape = cur_right_shape;
            prev_left_shape = face_resolve_shape(&face->prev, false);
            prev_right_shape = face_resolve_shape(&face->prev, true);
            left_shape_morph = (prev_left_shape != cur_left_shape);
            right_shape_morph = (prev_right_shape != cur_right_shape);
            left_shape_w = left_shape_morph ? smooth : 256;
            right_shape_w = right_shape_morph ? smooth : 256;
        }
    } else {
        vis = face->cur;
    }

    /* Blink scheduling/state uses the active expression style. */
    face_update_blink(face, now_ms, blink_pulse, &face->cur);

    /* Protocol gaze smoothing (eased, both eyes together). */
    int32_t gx_in = face_clamp((int32_t)gaze_x, -10, 10);
    int32_t gy_in = face_clamp((int32_t)gaze_y, -10, 10);
    int32_t size_ref = face_min((int32_t)face->width, (int32_t)face->height);
    int32_t gaze_target_x = (int32_t)(((int64_t)gx_in * 12 * FACE_FIX * size_ref) / (10 * 240));
    int32_t gaze_target_y = (int32_t)(((int64_t)gy_in * 12 * FACE_FIX * size_ref) / (10 * 240));
    if (!face->gaze_valid) {
        face->proto_gaze_x = gaze_target_x;
        face->proto_gaze_y = gaze_target_y;
        face->gaze_valid = true;
    } else if (dt > 0) {
        int32_t k = (int32_t)(((int64_t)dt * 256) / (dt + 110));
        face->proto_gaze_x += ((gaze_target_x - face->proto_gaze_x) * k) / 256;
        face->proto_gaze_y += ((gaze_target_y - face->proto_gaze_y) * k) / 256;
    }

    face_update_saccade(face, now_ms, vis.idle_amp_q8);

    /* Speaking: subtle eye-height pulse from live voice level, no mouth. */
    int32_t mouth = face_clamp((int32_t)mouth_level, 0, 100);
    int32_t speak_target = (mouth * 256) / 100;
    if (dt > 0) {
        int32_t tau = (speak_target > face->speak_q8) ? 45 : 110;
        int32_t k = (int32_t)(((int64_t)dt * 256) / (dt + tau));
        face->speak_q8 += ((speak_target - face->speak_q8) * k) / 256;
    }
    face->speak_q8 = face_clamp(face->speak_q8, 0, 256);

    /* Dynamic animation envelopes. */
    int32_t rel = (int32_t)(now_ms - face->trans_start_ms);
    int32_t pop_env = 0;
    if (rel >= 0 && rel < 300) {
        if (rel < 50) {
            pop_env = face_ease_out_cubic_q8((rel * 256) / 50);
        } else {
            pop_env = face_ease_out_cubic_q8(((300 - rel) * 256) / 250);
        }
    }
    int32_t pop_factor = 256 + face_scale_q8(vis.pop_q8, pop_env);
    if (pop_factor < 190) pop_factor = 190;

    int32_t pulse_sin = face_sin_q8((now_ms * 1024u) / 700u);
    int32_t pulse_factor = 256 + face_scale_q8(vis.pulse_q8, pulse_sin);

    int32_t breath_sin = face_sin_q8((now_ms * 1024u) / 3200u);
    int32_t breath_factor = 256 + face_scale_q8(4, breath_sin);

    int32_t bounce_y_q4 = 0;
    if (vis.bounce_q8 > 0) {
        uint16_t period = vis.bounce_period_ms ? vis.bounce_period_ms : 1000u;
        int32_t s = face_sin_q8((now_ms * 1024u) / period);
        int32_t up = (s + 256) / 2;
        int32_t bounce_y_q8 = -face_scale_q8(vis.bounce_q8, up);
        bounce_y_q4 = bounce_y_q8 / FACE_FIX;
    }

    int32_t shiver_x_q4 = 0;
    if (vis.shiver_q8 > 0) {
        int32_t s = face_sin_q8((now_ms * 1024u) / 66u);
        shiver_x_q4 = face_scale_q8(vis.shiver_q8, s) / FACE_FIX;
    }

    int32_t blink_v_q8 = 256 - face_scale_q8((int32_t)face->blink_q8, 240);
    blink_v_q8 = face_clamp(blink_v_q8, 14, 340);

    int32_t ss_act = face_clamp((int32_t)face->sacc_activity_q8, 0, 256);
    int32_t ss_w_q8 = 256 + face_scale_q8(ss_act, 12);
    int32_t ss_h_q8 = 256 - face_scale_q8(ss_act, 9);

    int32_t speak_h_q8 = 256 + face_scale_q8(face->speak_q8, 18);
    int32_t speak_w_q8 = 256 - face_scale_q8(face->speak_q8, 4);

    /* Parametric canvas geometry matching the 1280x720 reference image:
     * eye aspect width/height = 400/342 (~6/7), centre spacing = 1.475 x
     * eye width, and eye width ~31.25% of canvas width (with a 34% of the
     * short side floor for square panels, capped at 42% of height). This
     * gives 240x240 bench eyes ~81.6x69.9 px at x~59.9/180.1, y=108, and
     * 296x240 landscape eyes ~92.5x79.3 px at x~79.8/216.2, y=108. */
    int32_t min_w_q4 = (int32_t)(((int64_t)face->width * 3125 * FACE_FIX) / 10000);
    int32_t max_w_q4 = (int32_t)(((int64_t)face->height * 42 * FACE_FIX) / 100);
    int32_t base_w_q4 = (int32_t)(((int64_t)34 * size_ref * FACE_FIX) / 100);
    if (base_w_q4 < min_w_q4) base_w_q4 = min_w_q4;
    if (base_w_q4 > max_w_q4) base_w_q4 = max_w_q4;
    int32_t base_h_q4 = (base_w_q4 * 6) / 7;
    int32_t base_r_q4 = base_w_q4 / 3; /* nominal radius snapshot (unused by squircle) */
    int32_t eye_dx_q4 = (base_w_q4 * 59) / 80; /* half of 1.475 x eye width */
    int32_t cy_base_q4 = (int32_t)(((int64_t)face->height * 108 * FACE_FIX) / 240);
    int32_t glow_q4 = (int32_t)(((int64_t)10 * size_ref * FACE_FIX) / 240);

    int32_t gaze_x_q4 = face->proto_gaze_x + face->sacc_cur_x +
                        (int32_t)vis.gaze_bias_x * FACE_FIX + shiver_x_q4;
    int32_t gaze_y_q4 = face->proto_gaze_y + face->sacc_cur_y +
                        (int32_t)vis.gaze_bias_y * FACE_FIX;
    int32_t eye_cy_q4 = cy_base_q4 + vis.dy_q8 / FACE_FIX + bounce_y_q4;
    int32_t mid_x_q4 = ((int32_t)face->width * FACE_FIX) / 2;
    int32_t left_cx_q4 = mid_x_q4 - eye_dx_q4 + gaze_x_q4;
    int32_t right_cx_q4 = mid_x_q4 + eye_dx_q4 + gaze_x_q4;

    int32_t left_w_q4 = base_w_q4;
    left_w_q4 = face_scale_q8(left_w_q4, vis.w_q8);
    left_w_q4 = face_scale_q8(left_w_q4, pop_factor);
    left_w_q4 = face_scale_q8(left_w_q4, pulse_factor);
    left_w_q4 = face_scale_q8(left_w_q4, speak_w_q8);
    left_w_q4 = face_scale_q8(left_w_q4, ss_w_q8);
    if (left_w_q4 < 8 * FACE_FIX) left_w_q4 = 8 * FACE_FIX;

    int32_t right_w_q4 = base_w_q4;
    right_w_q4 = face_scale_q8(right_w_q4, vis.w_q8);
    right_w_q4 = face_scale_q8(right_w_q4, vis.right_w_q8);
    right_w_q4 = face_scale_q8(right_w_q4, pop_factor);
    right_w_q4 = face_scale_q8(right_w_q4, pulse_factor);
    right_w_q4 = face_scale_q8(right_w_q4, speak_w_q8);
    right_w_q4 = face_scale_q8(right_w_q4, ss_w_q8);
    if (right_w_q4 < 8 * FACE_FIX) right_w_q4 = 8 * FACE_FIX;

    int32_t left_h_q4 = base_h_q4;
    left_h_q4 = face_scale_q8(left_h_q4, vis.h_q8);
    left_h_q4 = face_scale_q8(left_h_q4, pop_factor);
    left_h_q4 = face_scale_q8(left_h_q4, pulse_factor);
    left_h_q4 = face_scale_q8(left_h_q4, speak_h_q8);
    left_h_q4 = face_scale_q8(left_h_q4, blink_v_q8);
    left_h_q4 = face_scale_q8(left_h_q4, ss_h_q8);
    left_h_q4 = face_scale_q8(left_h_q4, breath_factor);
    if (left_h_q4 < 4 * FACE_FIX) left_h_q4 = 4 * FACE_FIX;

    int32_t right_h_q4 = base_h_q4;
    right_h_q4 = face_scale_q8(right_h_q4, vis.h_q8);
    right_h_q4 = face_scale_q8(right_h_q4, vis.right_h_q8);
    right_h_q4 = face_scale_q8(right_h_q4, pop_factor);
    right_h_q4 = face_scale_q8(right_h_q4, pulse_factor);
    right_h_q4 = face_scale_q8(right_h_q4, speak_h_q8);
    right_h_q4 = face_scale_q8(right_h_q4, blink_v_q8);
    right_h_q4 = face_scale_q8(right_h_q4, ss_h_q8);
    right_h_q4 = face_scale_q8(right_h_q4, breath_factor);
    if (right_h_q4 < 4 * FACE_FIX) right_h_q4 = 4 * FACE_FIX;

    int32_t left_r_q4 = face_scale_q8(base_r_q4, vis.r_q8);
    left_r_q4 = face_scale_q8(left_r_q4, vis.w_q8);
    left_r_q4 = face_scale_q8(left_r_q4, pop_factor);
    left_r_q4 = face_scale_q8(left_r_q4, pulse_factor);
    left_r_q4 = face_clamp(left_r_q4, 0, face_min(left_w_q4 / 2, left_h_q4 / 2));

    int32_t right_r_q4 = face_scale_q8(base_r_q4, vis.r_q8);
    right_r_q4 = face_scale_q8(right_r_q4, vis.w_q8);
    right_r_q4 = face_scale_q8(right_r_q4, vis.right_w_q8);
    right_r_q4 = face_scale_q8(right_r_q4, pop_factor);
    right_r_q4 = face_scale_q8(right_r_q4, pulse_factor);
    right_r_q4 = face_clamp(right_r_q4, 0, face_min(right_w_q4 / 2, right_h_q4 / 2));

    /* Store debug / symbol geometry snapshot. */
    face->gaze_x_q4 = gaze_x_q4;
    face->gaze_y_q4 = gaze_y_q4;
    face->eye_cy_q4 = eye_cy_q4;
    face->left_cx_q4 = left_cx_q4;
    face->right_cx_q4 = right_cx_q4;
    face->left_w_q4 = left_w_q4;
    face->left_h_q4 = left_h_q4;
    face->right_w_q4 = right_w_q4;
    face->right_h_q4 = right_h_q4;
    face->left_radius_q4 = left_r_q4;
    face->right_radius_q4 = right_r_q4;
    face->left_shape = cur_left_shape;
    face->right_shape = cur_right_shape;
    face->left_tilt_q8 = vis.tilt_q8;
    face->right_tilt_q8 = vis.right_tilt_q8;
    face->color_r = vis.r;
    face->color_g = vis.g;
    face->color_b = vis.b;
    face->shape_weight_q8 = (uint16_t)left_shape_w;

    face_draw_ctx_t ctx;
    ctx.fb = fb;
    ctx.w = (int32_t)face->width;
    ctx.h = (int32_t)face->height;
    ctx.r = vis.r;
    ctx.g = vis.g;
    ctx.b = vis.b;
    ctx.rgb = face_rgb565(vis.r, vis.g, vis.b);
    ctx.glow = glow_q4;
    ctx.weight = 256;
    ctx.roundness_q8 = vis.r_q8;

    /* Left eye */
    if (left_shape_morph) {
        face_draw_one_shape(&ctx, prev_left_shape, left_cx_q4, eye_cy_q4,
                            left_w_q4 / 2, left_h_q4 / 2, left_r_q4,
                            vis.tilt_q8, 256 - left_shape_w, now_ms);
        face_draw_one_shape(&ctx, cur_left_shape, left_cx_q4, eye_cy_q4,
                            left_w_q4 / 2, left_h_q4 / 2, left_r_q4,
                            vis.tilt_q8, left_shape_w, now_ms);
    } else {
        face_draw_one_shape(&ctx, cur_left_shape, left_cx_q4, eye_cy_q4,
                            left_w_q4 / 2, left_h_q4 / 2, left_r_q4,
                            vis.tilt_q8, 256, now_ms);
    }

    /* Right eye */
    if (right_shape_morph) {
        face_draw_one_shape(&ctx, prev_right_shape, right_cx_q4, eye_cy_q4,
                            right_w_q4 / 2, right_h_q4 / 2, right_r_q4,
                            vis.right_tilt_q8, 256 - right_shape_w, now_ms);
        face_draw_one_shape(&ctx, cur_right_shape, right_cx_q4, eye_cy_q4,
                            right_w_q4 / 2, right_h_q4 / 2, right_r_q4,
                            vis.right_tilt_q8, right_shape_w, now_ms);
    } else {
        face_draw_one_shape(&ctx, cur_right_shape, right_cx_q4, eye_cy_q4,
                            right_w_q4 / 2, right_h_q4 / 2, right_r_q4,
                            vis.right_tilt_q8, 256, now_ms);
    }

    /* Rare symbols (no mouth, no status text). */
    if ((vis.symbols & BUNO_FACE_SYM_TEARS) != 0u) {
        face_draw_tears(&ctx, face, now_ms, size_ref);
    }
    if ((vis.symbols & BUNO_FACE_SYM_THINK_DOTS) != 0u) {
        face_draw_think_dots(&ctx, face, now_ms);
    }
}


