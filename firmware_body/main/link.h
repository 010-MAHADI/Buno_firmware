#pragma once

#include <stdbool.h>
#include <stdint.h>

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
void buno_link_get_stats(uint32_t *rx_frames, uint32_t *tx_frames, uint32_t *crc_errors);
void buno_link_pulse_a_reset(void);

#ifdef __cplusplus
}
#endif
