#include "clips.h"

#include <string.h>

#include "expression.h"
#include "protocol_gen.h"

/* Schema-specific zero-allocation JSON reader. Only integers, strings, and
 * arbitrary skipped values are needed for the Buno clip catalog. */
typedef struct {
    const char *p;
    const char *end;
} jcur_t;

static bool jskip_ws(jcur_t *c) {
    while (c->p < c->end) {
        char ch = *c->p;
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            c->p++;
        } else {
            break;
        }
    }
    return c->p < c->end;
}

static bool jexpect(jcur_t *c, char expected) {
    if (!jskip_ws(c) || *c->p != expected) {
        return false;
    }
    c->p++;
    return true;
}

static bool jparse_string(jcur_t *c, char *out, size_t out_size) {
    if (!jskip_ws(c) || *c->p != '"') {
        return false;
    }
    c->p++;
    size_t n = 0;
    while (c->p < c->end) {
        char ch = *c->p++;
        if (ch == '"') {
            if (out != NULL && out_size > 0) {
                out[n < out_size ? n : out_size - 1u] = '\0';
            }
            return true;
        }
        if ((unsigned char)ch < 0x20u) {
            return false;
        }
        if (ch == '\\') {
            if (c->p >= c->end) {
                return false;
            }
            char esc = *c->p++;
            switch (esc) {
                case '"': ch = '"'; break;
                case '\\': ch = '\\'; break;
                case '/': ch = '/'; break;
                case 'b': ch = '\b'; break;
                case 'f': ch = '\f'; break;
                case 'n': ch = '\n'; break;
                case 'r': ch = '\r'; break;
                case 't': ch = '\t'; break;
                default: return false;
            }
        }
        if (out != NULL && out_size > 0 && n + 1u < out_size) {
            out[n] = ch;
        }
        n++;
    }
    return false;
}

static bool jparse_int(jcur_t *c, int32_t *out) {
    if (!jskip_ws(c)) {
        return false;
    }
    bool neg = false;
    if (*c->p == '-') {
        neg = true;
        c->p++;
    }
    if (c->p >= c->end || *c->p < '0' || *c->p > '9') {
        return false;
    }
    int64_t value = 0;
    while (c->p < c->end && *c->p >= '0' && *c->p <= '9') {
        value = value * 10 + (*c->p - '0');
        if (value > 2147483647LL) {
            return false;
        }
        c->p++;
    }
    if (neg) {
        value = -value;
    }
    if (out != NULL) {
        *out = (int32_t)value;
    }
    return true;
}

static bool jskip_value(jcur_t *c, int depth);

static bool jskip_array(jcur_t *c, int depth) {
    if (depth > 12 || !jexpect(c, '[')) {
        return false;
    }
    if (jskip_ws(c) && *c->p == ']') {
        c->p++;
        return true;
    }
    while (true) {
        if (!jskip_value(c, depth + 1)) {
            return false;
        }
        if (!jskip_ws(c)) {
            return false;
        }
        if (*c->p == ',') {
            c->p++;
            continue;
        }
        if (*c->p == ']') {
            c->p++;
            return true;
        }
        return false;
    }
}

static bool jskip_object(jcur_t *c, int depth) {
    if (depth > 12 || !jexpect(c, '{')) {
        return false;
    }
    if (jskip_ws(c) && *c->p == '}') {
        c->p++;
        return true;
    }
    while (true) {
        if (!jparse_string(c, NULL, 0) || !jexpect(c, ':') ||
            !jskip_value(c, depth + 1) || !jskip_ws(c)) {
            return false;
        }
        if (*c->p == ',') {
            c->p++;
            continue;
        }
        if (*c->p == '}') {
            c->p++;
            return true;
        }
        return false;
    }
}

static bool jskip_literal(jcur_t *c, const char *lit) {
    size_t n = strlen(lit);
    if ((size_t)(c->end - c->p) < n || memcmp(c->p, lit, n) != 0) {
        return false;
    }
    c->p += n;
    return true;
}

static bool jskip_value(jcur_t *c, int depth) {
    if (!jskip_ws(c)) {
        return false;
    }
    switch (*c->p) {
        case '"':
            return jparse_string(c, NULL, 0);
        case '{':
            return jskip_object(c, depth);
        case '[':
            return jskip_array(c, depth);
        case 't':
            return jskip_literal(c, "true");
        case 'f':
            return jskip_literal(c, "false");
        case 'n':
            return jskip_literal(c, "null");
        default:
            return jparse_int(c, NULL);
    }
}

static bool jkey(jcur_t *c, char *key, size_t key_size) {
    return jparse_string(c, key, key_size) && jexpect(c, ':');
}

static bool parse_keyframe(jcur_t *c, buno_clip_keyframe_t *kf) {
    memset(kf, 0, sizeof(*kf));
    bool has_t = false, has_base = false, has_intensity = false, has_modifier = false;
    if (!jexpect(c, '{')) {
        return false;
    }
    if (jskip_ws(c) && *c->p == '}') {
        return false;
    }
    while (true) {
        char key[24];
        if (!jkey(c, key, sizeof(key))) {
            return false;
        }
        int32_t v = 0;
        if (strcmp(key, "t") == 0) {
            if (!jparse_int(c, &v) || v < 0 || v > 60000) return false;
            kf->t_ms = (uint16_t)v;
            has_t = true;
        } else if (strcmp(key, "base") == 0) {
            if (!jparse_int(c, &v) || v < 0) return false;
            kf->base = (uint8_t)v;
            has_base = true;
        } else if (strcmp(key, "intensity") == 0) {
            if (!jparse_int(c, &v) || v < 0) return false;
            kf->intensity = (uint8_t)v;
            has_intensity = true;
        } else if (strcmp(key, "modifier") == 0) {
            if (!jparse_int(c, &v) || v < 0) return false;
            kf->modifier = (uint8_t)v;
            has_modifier = true;
        } else if (strcmp(key, "gaze_x") == 0) {
            if (!jparse_int(c, &v) || v < -127 || v > 127) return false;
            kf->gaze_x = (int8_t)v;
        } else if (strcmp(key, "gaze_y") == 0) {
            if (!jparse_int(c, &v) || v < -127 || v > 127) return false;
            kf->gaze_y = (int8_t)v;
        } else if (strcmp(key, "blink") == 0) {
            if (!jparse_int(c, &v) || (v != 0 && v != 1)) return false;
            kf->blink = (uint8_t)v;
        } else if (!jskip_value(c, 2)) {
            return false;
        }
        if (!jskip_ws(c)) {
            return false;
        }
        if (*c->p == ',') {
            c->p++;
            continue;
        }
        if (*c->p == '}') {
            c->p++;
            break;
        }
        return false;
    }
    return has_t && has_base && has_intensity && has_modifier &&
           buno_expr_valid_base(kf->base) &&
           buno_expr_valid_intensity(kf->intensity) &&
           buno_expr_valid_modifier(kf->modifier) &&
           kf->gaze_x >= -10 && kf->gaze_x <= 10 &&
           kf->gaze_y >= -10 && kf->gaze_y <= 10;
}

static bool parse_keyframes(jcur_t *c, buno_clip_t *clip) {
    if (!jexpect(c, '[')) {
        return false;
    }
    if (jskip_ws(c) && *c->p == ']') {
        return false;
    }
    while (true) {
        if (clip->keyframe_count >= BUNO_CLIP_MAX_KEYFRAMES) {
            return false;
        }
        if (!parse_keyframe(c, &clip->keyframes[clip->keyframe_count])) {
            return false;
        }
        clip->keyframe_count++;
        if (!jskip_ws(c)) {
            return false;
        }
        if (*c->p == ',') {
            c->p++;
            continue;
        }
        if (*c->p == ']') {
            c->p++;
            return true;
        }
        return false;
    }
}

static bool parse_clip(jcur_t *c, buno_clip_t *clip) {
    memset(clip, 0, sizeof(*clip));
    clip->default_intensity = 2;
    bool has_id = false, has_sound = false, has_name = false;
    bool has_duration = false, has_kf = false;
    if (!jexpect(c, '{')) {
        return false;
    }
    if (jskip_ws(c) && *c->p == '}') {
        return false;
    }
    while (true) {
        char key[24];
        if (!jkey(c, key, sizeof(key))) {
            return false;
        }
        int32_t v = 0;
        if (strcmp(key, "id") == 0) {
            if (!jparse_int(c, &v) || v <= 0 || v > 65535) return false;
            clip->id = (uint16_t)v;
            has_id = true;
        } else if (strcmp(key, "sound_id") == 0) {
            if (!jparse_int(c, &v) || v <= 0 || v > BUNO_SOUND_ID_COUNT) return false;
            clip->sound_id = (uint16_t)v;
            has_sound = true;
        } else if (strcmp(key, "name") == 0) {
            if (!jparse_string(c, clip->name, sizeof(clip->name)) || clip->name[0] == '\0') {
                return false;
            }
            has_name = true;
        } else if (strcmp(key, "duration_ms") == 0) {
            if (!jparse_int(c, &v) || v < 1 || v > 60000) return false;
            clip->duration_ms = (uint16_t)v;
            has_duration = true;
        } else if (strcmp(key, "loop") == 0) {
            if (!jparse_int(c, &v) || (v != 0 && v != 1)) return false;
            clip->loop = (uint8_t)v;
        } else if (strcmp(key, "intensity") == 0) {
            if (!jparse_int(c, &v) || v < 1 || v > 3) return false;
            clip->default_intensity = (uint8_t)v;
        } else if (strcmp(key, "keyframes") == 0) {
            if (!parse_keyframes(c, clip)) return false;
            has_kf = true;
        } else if (!jskip_value(c, 2)) {
            return false;
        }
        if (!jskip_ws(c)) {
            return false;
        }
        if (*c->p == ',') {
            c->p++;
            continue;
        }
        if (*c->p == '}') {
            c->p++;
            break;
        }
        return false;
    }
    if (!has_id || !has_sound || !has_name || !has_duration ||
        !has_kf || clip->keyframe_count == 0) {
        return false;
    }
    for (uint8_t i = 0; i < clip->keyframe_count; ++i) {
        if (clip->keyframes[i].t_ms > clip->duration_ms) {
            return false;
        }
        if (i > 0 && clip->keyframes[i].t_ms < clip->keyframes[i - 1].t_ms) {
            return false;
        }
    }
    return true;
}

static bool parse_clips(jcur_t *c, buno_clip_catalog_t *out) {
    if (!jexpect(c, '[')) {
        return false;
    }
    if (jskip_ws(c) && *c->p == ']') {
        c->p++;
        return out->count > 0;
    }
    while (true) {
        if (out->count >= BUNO_CLIP_MAX_CLIPS) {
            return false;
        }
        buno_clip_t clip;
        if (!parse_clip(c, &clip)) {
            return false;
        }
        for (uint16_t i = 0; i < out->count; ++i) {
            if (out->clips[i].id == clip.id) {
                return false;
            }
        }
        out->clips[out->count++] = clip;
        if (!jskip_ws(c)) {
            return false;
        }
        if (*c->p == ',') {
            c->p++;
            continue;
        }
        if (*c->p == ']') {
            c->p++;
            return true;
        }
        return false;
    }
}

bool buno_clips_parse_json(const char *json, uint32_t len, buno_clip_catalog_t *out) {
    if (json == NULL || out == NULL || len == 0u) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    jcur_t c = {.p = json, .end = json + len};
    if (!jexpect(&c, '{')) {
        return false;
    }
    bool saw_clips = false;
    if (jskip_ws(&c) && *c.p == '}') {
        return false;
    }
    while (true) {
        char key[24];
        if (!jkey(&c, key, sizeof(key))) {
            return false;
        }
        if (strcmp(key, "clips") == 0) {
            if (saw_clips || !parse_clips(&c, out)) {
                return false;
            }
            saw_clips = true;
        } else if (!jskip_value(&c, 1)) {
            return false;
        }
        if (!jskip_ws(&c)) {
            return false;
        }
        if (*c.p == ',') {
            c.p++;
            continue;
        }
        if (*c.p == '}') {
            c.p++;
            break;
        }
        return false;
    }
    if (!jskip_ws(&c) && c.p != c.end) {
        return false;
    }
    return saw_clips && c.p == c.end && out->count > 0;
}

static buno_clip_catalog_t s_catalog;
static bool s_ready = false;

bool buno_clips_init(const char *json, uint32_t len) {
    s_ready = false;
    if (!buno_clips_parse_json(json, len, &s_catalog)) {
        return false;
    }
    s_ready = true;
    return true;
}

uint16_t buno_clips_count(void) {
    return s_ready ? s_catalog.count : 0u;
}

const buno_clip_t *buno_clips_find(uint16_t clip_id) {
    if (!s_ready || clip_id == 0u) {
        return NULL;
    }
    for (uint16_t i = 0; i < s_catalog.count; ++i) {
        if (s_catalog.clips[i].id == clip_id) {
            return &s_catalog.clips[i];
        }
    }
    return NULL;
}

static const buno_clip_t *catalog_find(const buno_clip_catalog_t *cat, uint16_t id) {
    if (cat == NULL || id == 0u) {
        return NULL;
    }
    for (uint16_t i = 0; i < cat->count && i < BUNO_CLIP_MAX_CLIPS; ++i) {
        if (cat->clips[i].id == id) {
            return &cat->clips[i];
        }
    }
    return NULL;
}

static int8_t clamp_int8(int v, int lo, int hi) {
    if (v < lo) return (int8_t)lo;
    if (v > hi) return (int8_t)hi;
    return (int8_t)v;
}

bool buno_clip_eval(
    const buno_clip_catalog_t *cat,
    const buno_clip_play_state_t *play,
    uint32_t now_ms,
    buno_clip_frame_t *out
) {
    if (cat == NULL || play == NULL || out == NULL || !play->active) {
        return false;
    }
    const buno_clip_t *clip = catalog_find(cat, play->clip_id);
    if (clip == NULL || clip->duration_ms == 0u || clip->keyframe_count == 0u) {
        return false;
    }
    uint32_t elapsed = now_ms - play->start_ms;
    if (elapsed >= (uint32_t)clip->duration_ms) {
        if (!play->loop) {
            return false;
        }
        elapsed %= (uint32_t)clip->duration_ms;
    }

    uint8_t idx = 0;
    for (uint8_t i = 1; i < clip->keyframe_count; ++i) {
        if ((uint32_t)clip->keyframes[i].t_ms <= elapsed) {
            idx = i;
        } else {
            break;
        }
    }
    const buno_clip_keyframe_t *cur = &clip->keyframes[idx];
    int intensity = (int)cur->intensity + (int)play->intensity - 2;
    if (intensity < 1) intensity = 1;
    if (intensity > 3) intensity = 3;

    int gx = cur->gaze_x;
    int gy = cur->gaze_y;
    if ((uint8_t)(idx + 1u) < clip->keyframe_count) {
        const buno_clip_keyframe_t *nxt = &clip->keyframes[idx + 1u];
        uint32_t span = (uint32_t)nxt->t_ms - (uint32_t)cur->t_ms;
        if (span > 0u && elapsed >= cur->t_ms) {
            uint32_t pos = elapsed - cur->t_ms;
            gx = (int)cur->gaze_x + (int)(((int32_t)(nxt->gaze_x - cur->gaze_x) * (int32_t)pos) /
                                          (int32_t)span);
            gy = (int)cur->gaze_y + (int)(((int32_t)(nxt->gaze_y - cur->gaze_y) * (int32_t)pos) /
                                          (int32_t)span);
        }
    }

    out->base = cur->base;
    out->intensity = (uint8_t)intensity;
    out->modifier = cur->modifier;
    out->blink = cur->blink != 0u;
    out->gaze_x = clamp_int8(gx, -10, 10);
    out->gaze_y = clamp_int8(gy, -10, 10);
    return true;
}

bool buno_clips_eval_current(
    const buno_clip_play_state_t *play,
    uint32_t now_ms,
    buno_clip_frame_t *out
) {
    return s_ready && buno_clip_eval(&s_catalog, play, now_ms, out);
}
