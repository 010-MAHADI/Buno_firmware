#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Clean-room JSON timeline clip catalog for ESP-B "Body".
 * ~150 clips = 36 expression bases x 4 variants + 6 ambient clips.
 * The parser is schema-specific, allocation-free and validates every field.
 */
#define BUNO_CLIP_MAX_CLIPS      160u
#define BUNO_CLIP_MAX_KEYFRAMES  8u
#define BUNO_CLIP_NAME_LEN       32u

typedef struct {
    uint16_t t_ms;
    uint8_t base;
    uint8_t intensity;
    uint8_t modifier;
    int8_t gaze_x;
    int8_t gaze_y;
    uint8_t blink;
    uint8_t reserved;
} buno_clip_keyframe_t;

typedef struct {
    uint16_t id;
    uint16_t sound_id;
    uint16_t duration_ms;
    uint8_t loop;
    uint8_t default_intensity;
    uint8_t keyframe_count;
    char name[BUNO_CLIP_NAME_LEN];
    buno_clip_keyframe_t keyframes[BUNO_CLIP_MAX_KEYFRAMES];
} buno_clip_t;

typedef struct {
    uint16_t count;
    buno_clip_t clips[BUNO_CLIP_MAX_CLIPS];
} buno_clip_catalog_t;

typedef struct {
    uint8_t base;
    uint8_t intensity;
    uint8_t modifier;
    int8_t gaze_x;
    int8_t gaze_y;
    bool blink;
} buno_clip_frame_t;

typedef struct {
    bool active;
    uint16_t clip_id;
    uint8_t loop;
    uint8_t intensity;
    uint32_t start_ms;
} buno_clip_play_state_t;

/* Parse a clip catalog JSON document into caller-owned storage. */
bool buno_clips_parse_json(const char *json, uint32_t len, buno_clip_catalog_t *out);

/* Firmware singleton helpers (parse ONCE at boot; immutable afterward). */
bool buno_clips_init(const char *json, uint32_t len);
uint16_t buno_clips_count(void);
const buno_clip_t *buno_clips_find(uint16_t clip_id);

/* Evaluate a timeline at now_ms. Returns false when inactive/unknown/expired. */
bool buno_clip_eval(
    const buno_clip_catalog_t *cat,
    const buno_clip_play_state_t *play,
    uint32_t now_ms,
    buno_clip_frame_t *out
);
bool buno_clips_eval_current(
    const buno_clip_play_state_t *play,
    uint32_t now_ms,
    buno_clip_frame_t *out
);

#ifdef __cplusplus
}
#endif
