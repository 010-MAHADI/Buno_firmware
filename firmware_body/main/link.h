#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "clips.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t expr_base;
    uint8_t expr_intensity;
    uint8_t expr_modifier;
    int8_t gaze_x;
    int8_t gaze_y;
    uint8_t brightness_mode;
    uint8_t brightness_val;
    uint8_t speaking;
    uint8_t servo_power;
} buno_body_state_t;

void buno_link_init(uint8_t fw_major, uint8_t fw_minor, uint8_t fw_patch);
bool buno_link_is_connected(void);
bool buno_link_ever_connected(void);
bool buno_link_has_proto_mismatch(void);
void buno_link_get_state(buno_body_state_t *out_state);
/* Returns the current lip-sync mouth level (0..100), or 0 when not speaking
 * or when the last MOUTH_LEVEL frame is older than 100 ms. */
uint8_t buno_link_get_mouth_level(uint32_t now_ms);
/* Evaluate the currently requested CLIP_PLAY timeline. Returns false when no
 * clip is active, catalog lookup fails, or a non-looping clip has expired. */
bool buno_link_get_clip_frame(uint32_t now_ms, buno_clip_frame_t *out);
void buno_link_get_stats(uint32_t *rx_frames, uint32_t *tx_frames, uint32_t *crc_errors);
void buno_link_pulse_a_reset(void);

/* M3 reliable ESP-B -> ESP-A reflex events (ACK_REQ + outbox retries). */
void buno_link_send_evt_touch(uint8_t kind);
void buno_link_send_evt_motion(uint8_t kind, uint8_t param);
void buno_link_send_evt_edge(uint8_t sensor_mask);
void buno_link_send_evt_obstacle(uint16_t distance_mm);
/* Fire-and-forget sound request; ESP-A synthesizes and plays it locally. */
void buno_link_send_sound_req(uint16_t sound_id, uint8_t volume);

#ifdef __cplusplus
}
#endif
