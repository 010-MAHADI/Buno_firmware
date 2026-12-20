#include "expression.h"

#include <string.h>

#include "protocol_gen.h"

/* 36 mapped expressions: 18 from the XiaoZhi table + 18 Buno mood/status
 * bases. Colors are RGB888; sizes are nominal mid-intensity pixels on the
 * 240x240 ST7789 panel. Everything is parametric/vector -- no image assets.
 * Base IDs 0..20 are locked append-only from M2; 21..35 were added in M4.
 */
#define C_CYAN   70, 220, 255
#define C_GREEN  80, 235, 200
#define C_WARM   255, 215, 100
#define C_PINK   255, 105, 155
#define C_PURPLE 180, 135, 255
#define C_RED    255, 85, 80
#define C_BLUE   120, 170, 255
#define C_AMBER  255, 190, 60
#define C_GRAY   130, 140, 160
#define C_WHITE  240, 245, 255

static const buno_expr_params_t kPresets[BUNO_EXPR_BASE_COUNT] = {
    /* NEUTRAL */ {
        BUNO_EYE_OVAL, 46, 64, 0, C_CYAN,
        BUNO_MOUTH_TINY_SMILE, 2, 42, 10, 0, 0, 0,
    },
    /* HAPPY */ {
        BUNO_EYE_OVAL, 48, 60, 0, C_GREEN,
        BUNO_MOUTH_OPEN_SMILE, 8, 56, 20, 0, 0, 0,
    },
    /* JOY */ {
        BUNO_EYE_HAPPY_ARC, 48, 26, 0, C_WARM,
        BUNO_MOUTH_OPEN_SMILE, 9, 58, 24, BUNO_ACCENT_SPARKLE, 0, 0,
    },
    /* LAUGHING */ {
        BUNO_EYE_HAPPY_ARC, 52, 28, 0, C_WARM,
        BUNO_MOUTH_WIDE_OPEN, 10, 60, 34, BUNO_ACCENT_SPARKLE, 0, 0,
    },
    /* LOVE */ {
        BUNO_EYE_HEART, 44, 40, 0, C_PINK,
        BUNO_MOUTH_OPEN_SMILE, 8, 48, 16, BUNO_ACCENT_HEART, 0, 0,
    },
    /* MISCHIEVOUS */ {
        BUNO_EYE_OVAL, 46, 52, 8, C_PURPLE,
        BUNO_MOUTH_SMIRK, 6, 52, 12, BUNO_ACCENT_TONGUE, 2, 35,
    },
    /* EMBARRASSED */ {
        BUNO_EYE_SQUINT, 46, 24, 0, C_PINK,
        BUNO_MOUTH_WAVY, 0, 40, 10, BUNO_ACCENT_BLUSH | BUNO_ACCENT_SWEAT, 0, 0,
    },
    /* SURPRISED */ {
        BUNO_EYE_ROUND, 54, 58, 0, C_CYAN,
        BUNO_MOUTH_O_SHAPE, 0, 30, 32, 0, 1, 0,
    },
    /* SHOCKED */ {
        BUNO_EYE_WIDE, 62, 68, 0, C_WHITE,
        BUNO_MOUTH_WIDE_OPEN, 0, 48, 46, BUNO_ACCENT_SWEAT | BUNO_ACCENT_ALERT, 1, 0,
    },
    /* THINKING */ {
        BUNO_EYE_OVAL, 44, 54, -6, C_BLUE,
        BUNO_MOUTH_SMIRK, 2, 34, 8, BUNO_ACCENT_QUESTION, 2, -25,
    },
    /* WINK */ {
        BUNO_EYE_WINK, 46, 60, 0, C_CYAN,
        BUNO_MOUTH_SMILE, 7, 54, 16, BUNO_ACCENT_SPARKLE, 0, 0,
    },
    /* SMUG */ {
        BUNO_EYE_HALF_LID, 50, 48, 6, C_GREEN,
        BUNO_MOUTH_SMIRK, 5, 50, 10, 0, 2, 30,
    },
    /* PROUD */ {
        BUNO_EYE_OVAL, 46, 58, 0, C_WARM,
        BUNO_MOUTH_SMILE, 7, 50, 14, BUNO_ACCENT_SPARKLE, 1, 0,
    },
    /* CONFUSED */ {
        BUNO_EYE_OVAL, 42, 56, 4, C_PURPLE,
        BUNO_MOUTH_WAVY, -1, 46, 10, BUNO_ACCENT_QUESTION | BUNO_ACCENT_SWEAT, 2, 20,
    },
    /* LISTENING */ {
        BUNO_EYE_OVAL, 48, 66, 0, C_CYAN,
        BUNO_MOUTH_LINE, 2, 34, 8, BUNO_ACCENT_SPARKLE, 1, 0,
    },
    /* SAD */ {
        BUNO_EYE_SAD, 44, 52, 0, C_BLUE,
        BUNO_MOUTH_FROWN, -8, 46, 14, BUNO_ACCENT_TEAR, 2, 40,
    },
    /* CRYING */ {
        BUNO_EYE_SAD, 46, 42, 0, C_BLUE,
        BUNO_MOUTH_OPEN_FROWN, -9, 44, 26, BUNO_ACCENT_TEAR | BUNO_ACCENT_BLUSH, 2, 45,
    },
    /* SLEEPY */ {
        BUNO_EYE_HALF_LID, 46, 30, 0, C_BLUE,
        BUNO_MOUTH_O_SHAPE, 0, 24, 18, BUNO_ACCENT_ZZZ, 0, 0,
    },
    /* ANGRY */ {
        BUNO_EYE_ANGRY, 50, 54, 100, C_RED,
        BUNO_MOUTH_FROWN, -9, 52, 14, BUNO_ACCENT_ANGER, 2, 70,
    },
    /* ALERT */ {
        BUNO_EYE_WIDE, 50, 60, 0, C_AMBER,
        BUNO_MOUTH_FLAT, 0, 38, 8, BUNO_ACCENT_ALERT, 2, 20,
    },
    /* OFFLINE */ {
        BUNO_EYE_DOT, 18, 18, 0, C_GRAY,
        BUNO_MOUTH_FLAT, 0, 32, 6, 0, 0, 0,
    },
    /* EXCITED */ {
        BUNO_EYE_WIDE, 54, 64, 0, C_WARM,
        BUNO_MOUTH_WIDE_OPEN, 9, 56, 28, BUNO_ACCENT_SPARKLE, 1, 0,
    },
    /* SHY */ {
        BUNO_EYE_ROUND, 44, 42, 0, C_PINK,
        BUNO_MOUTH_TINY_SMILE, 4, 34, 8, BUNO_ACCENT_BLUSH, 0, 0,
    },
    /* CURIOUS */ {
        BUNO_EYE_OVAL, 50, 62, -5, C_CYAN,
        BUNO_MOUTH_O_SHAPE, 0, 26, 26, BUNO_ACCENT_QUESTION, 1, 0,
    },
    /* SUSPICIOUS */ {
        BUNO_EYE_HALF_LID, 50, 34, 8, C_PURPLE,
        BUNO_MOUTH_SMIRK, 2, 44, 10, 0, 2, 25,
    },
    /* DISAPPOINTED */ {
        BUNO_EYE_HALF_LID, 44, 28, 0, C_BLUE,
        BUNO_MOUTH_FROWN, -7, 46, 12, BUNO_ACCENT_SWEAT, 0, 0,
    },
    /* WORRIED */ {
        BUNO_EYE_SAD, 46, 50, 0, C_BLUE,
        BUNO_MOUTH_WAVY, -3, 46, 12, BUNO_ACCENT_SWEAT, 1, 0,
    },
    /* SCARED */ {
        BUNO_EYE_WIDE, 58, 66, 0, C_WHITE,
        BUNO_MOUTH_O_SHAPE, -2, 30, 30, BUNO_ACCENT_SWEAT | BUNO_ACCENT_ALERT, 1, 0,
    },
    /* ANNOYED */ {
        BUNO_EYE_SQUINT, 48, 28, 12, C_AMBER,
        BUNO_MOUTH_FROWN, -6, 44, 12, BUNO_ACCENT_ANGER, 2, 40,
    },
    /* BORED */ {
        BUNO_EYE_HALF_LID, 44, 24, -4, C_GRAY,
        BUNO_MOUTH_FLAT, -1, 36, 7, 0, 0, 0,
    },
    /* YAWN */ {
        BUNO_EYE_SLEEP_ARC, 46, 26, 0, C_BLUE,
        BUNO_MOUTH_YAWN, -2, 38, 34, BUNO_ACCENT_ZZZ, 0, 0,
    },
    /* ASLEEP */ {
        BUNO_EYE_SLEEP_ARC, 46, 22, 0, C_BLUE,
        BUNO_MOUTH_LINE, 0, 30, 6, BUNO_ACCENT_ZZZ, 0, 0,
    },
    /* WAKING */ {
        BUNO_EYE_HALF_LID, 46, 38, 0, C_CYAN,
        BUNO_MOUTH_O_SHAPE, 0, 24, 20, BUNO_ACCENT_ZZZ, 1, 0,
    },
    /* DIZZY */ {
        BUNO_EYE_SPIRAL, 50, 50, 0, C_PURPLE,
        BUNO_MOUTH_WAVY, 0, 42, 14, BUNO_ACCENT_SPIRAL, 0, 0,
    },
    /* LOW_BATTERY */ {
        BUNO_EYE_DOT, 26, 24, 0, C_AMBER,
        BUNO_MOUTH_FLAT, -1, 32, 7, BUNO_ACCENT_BATTERY_LOW, 1, 0,
    },
    /* CHARGING */ {
        BUNO_EYE_HAPPY_ARC, 46, 26, 0, C_GREEN,
        BUNO_MOUTH_SMILE, 6, 46, 12, BUNO_ACCENT_BATTERY_CHARGE | BUNO_ACCENT_SPARKLE, 1, 0,
    },
};

typedef char buno_expression_table_size_check[
    (sizeof(kPresets) / sizeof(kPresets[0]) == BUNO_EXPR_BASE_COUNT) ? 1 : -1];

bool buno_expr_valid_base(uint8_t base) {
    return base < BUNO_EXPR_BASE_COUNT;
}

bool buno_expr_valid_intensity(uint8_t intensity) {
    return intensity >= 1u && intensity <= 3u;
}

bool buno_expr_valid_modifier(uint8_t modifier) {
    return modifier < BUNO_EXPR_MODIFIER_COUNT;
}

const buno_expr_params_t *buno_expr_get_params(uint8_t base) {
    if (!buno_expr_valid_base(base)) {
        return NULL;
    }
    return &kPresets[base];
}

static uint8_t scale_dim(uint8_t value, uint32_t percent) {
    uint32_t out = ((uint32_t)value * percent + 50u) / 100u;
    if (out == 0u) {
        out = 1u;
    }
    if (out > 255u) {
        out = 255u;
    }
    return (uint8_t)out;
}

bool buno_expr_resolve_mod(
    uint8_t base, uint8_t intensity, uint8_t modifier, buno_expr_params_t *out
) {
    if (out == NULL || !buno_expr_valid_base(base) ||
        !buno_expr_valid_intensity(intensity) ||
        !buno_expr_valid_modifier(modifier)) {
        return false;
    }
    *out = kPresets[base];
    const uint32_t dim_pct = (intensity == 1u) ? 88u : ((intensity == 3u) ? 114u : 100u);
    const uint32_t curve_pct = (intensity == 1u) ? 80u : ((intensity == 3u) ? 118u : 100u);
    out->eye_w = scale_dim(out->eye_w, dim_pct);
    out->eye_h = scale_dim(out->eye_h, dim_pct);
    out->mouth_w = scale_dim(out->mouth_w, dim_pct);
    out->mouth_h = scale_dim(out->mouth_h, dim_pct);
    int32_t curve = ((int32_t)out->mouth_curve * (int32_t)curve_pct) / 100;
    if (curve > 10) curve = 10;
    if (curve < -10) curve = -10;
    out->mouth_curve = (int8_t)curve;

    switch (modifier) {
        case BUNO_EXPR_MODIFIER_TIRED:
            out->eye_h = scale_dim(out->eye_h, 82u);
            curve = ((int32_t)out->mouth_curve * 80) / 100 - 1;
            if (curve < -10) curve = -10;
            out->mouth_curve = (int8_t)curve;
            break;
        case BUNO_EXPR_MODIFIER_BOUNCY:
            out->eye_w = scale_dim(out->eye_w, 108u);
            out->eye_h = scale_dim(out->eye_h, 110u);
            out->mouth_h = scale_dim(out->mouth_h, 108u);
            curve += 2;
            if (curve > 10) curve = 10;
            out->mouth_curve = (int8_t)curve;
            break;
        case BUNO_EXPR_MODIFIER_BASHFUL:
            out->eye_h = scale_dim(out->eye_h, 88u);
            out->mouth_w = scale_dim(out->mouth_w, 92u);
            curve -= 1;
            if (curve < -10) curve = -10;
            out->mouth_curve = (int8_t)curve;
            out->accent_flags |= BUNO_ACCENT_BLUSH;
            break;
        case BUNO_EXPR_MODIFIER_NONE:
        case BUNO_EXPR_MODIFIER_TALKING:
        default:
            /* TALKING is applied by the runtime mouth/lip-sync layer. */
            break;
    }
    return true;
}

bool buno_expr_resolve(uint8_t base, uint8_t intensity, buno_expr_params_t *out) {
    return buno_expr_resolve_mod(base, intensity, BUNO_EXPR_MODIFIER_NONE, out);
}

static uint32_t next_rand(buno_idle_t *st) {
    st->rng = st->rng * 1664525u + 1013904223u;
    return st->rng;
}

void buno_idle_init(buno_idle_t *st, uint32_t now_ms, uint32_t seed) {
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
    st->rng = seed ? seed : 0x12345678u;
    st->next_blink_ms = now_ms + 2000u + (next_rand(st) % 4000u);
    st->next_saccade_ms = now_ms + 1500u + (next_rand(st) % 2500u);
}

void buno_idle_update(
    buno_idle_t *st,
    uint32_t now_ms,
    bool *out_blink_closed,
    int8_t *out_dx,
    int8_t *out_dy
) {
    if (st == NULL) {
        return;
    }
    if (!st->blinking && (int32_t)(now_ms - st->next_blink_ms) >= 0) {
        st->blinking = true;
        st->blink_start_ms = now_ms;
        st->next_blink_ms = now_ms + 2000u + (next_rand(st) % 4000u);
    } else if (st->blinking && (int32_t)(now_ms - st->blink_start_ms) >= 140) {
        st->blinking = false;
    }

    if ((int32_t)(now_ms - st->next_saccade_ms) >= 0) {
        st->next_saccade_ms = now_ms + 1500u + (next_rand(st) % 2500u);
        st->saccade_dx = (int8_t)((int)(next_rand(st) % 7u) - 3);
        st->saccade_dy = (int8_t)((int)(next_rand(st) % 5u) - 2);
    }

    if (out_blink_closed != NULL) {
        *out_blink_closed = st->blinking;
    }
    if (out_dx != NULL) {
        *out_dx = st->saccade_dx;
    }
    if (out_dy != NULL) {
        *out_dy = st->saccade_dy;
    }
}

int8_t buno_idle_breathing(uint32_t now_ms) {
    /* 4 phases x 700 ms: relaxed in/out without a visible jump. */
    static const int8_t kBreath[4] = {0, 1, 0, -1};
    return kBreath[(now_ms / 700u) & 3u];
}

void buno_lipsync_init(buno_lipsync_t *ls) {
    if (ls != NULL) {
        memset(ls, 0, sizeof(*ls));
    }
}

void buno_lipsync_reset(buno_lipsync_t *ls) {
    if (ls != NULL) {
        memset(ls, 0, sizeof(*ls));
    }
}

bool buno_lipsync_on_frame(buno_lipsync_t *ls, uint8_t level, uint16_t ts_ms, uint32_t now_ms) {
    if (ls == NULL) {
        return false;
    }
    if (level > 100u) {
        level = 100u;
    }
    if (ls->has_frame) {
        int16_t dts = (int16_t)(ts_ms - ls->last_ts_ms);
        if (dts <= 0) {
            /* Duplicate or out-of-order sender timestamp. */
            return false;
        }
        int32_t drx = (int32_t)(now_ms - ls->last_rx_ms);
        if (drx < 0) {
            drx = 0;
        }
        /* A frame whose sender timestamp advanced much less than local receipt
         * time is a delayed/stale frame (>100 ms behind the live stream). */
        if (drx - (int32_t)dts > BUNO_MOUTH_STALE_MS) {
            return false;
        }
    }
    ls->level = level;
    ls->last_ts_ms = ts_ms;
    ls->last_rx_ms = now_ms;
    ls->has_frame = true;
    return true;
}

uint8_t buno_lipsync_current_level(const buno_lipsync_t *ls, uint32_t now_ms) {
    if (ls == NULL || !ls->has_frame) {
        return 0;
    }
    uint32_t age_ms = now_ms - ls->last_rx_ms;
    if (age_ms > BUNO_MOUTH_STALE_MS) {
        return 0;
    }
    return ls->level;
}
