#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "protocol_gen.h"
#include "sensors.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pure 10 ms reflex FSM (no IDF dependencies; host-testable). */

#define BUNO_REFLEX_TICK_MS 10u
#define BUNO_REFLEX_TOUCH_DEBOUNCE_MS 10u
#define BUNO_REFLEX_TOUCH_LONG_MS 500u
#define BUNO_REFLEX_STROKE_TAPS 3u
#define BUNO_REFLEX_STROKE_WINDOW_MS 1200u
#define BUNO_REFLEX_EDGE_DEBOUNCE_SAMPLES 2u
#define BUNO_REFLEX_OBSTACLE_TRIGGER_MM 150u
#define BUNO_REFLEX_OBSTACLE_CLEAR_MM 180u
#define BUNO_REFLEX_OBSTACLE_CLEAR_SAMPLES 4u
#define BUNO_REFLEX_UPRIGHT_CAL_SAMPLES 10u
#define BUNO_REFLEX_UPSIDE_DOWN_SAMPLES 2u
#define BUNO_REFLEX_FREEFALL_MAG2 90000LL
#define BUNO_REFLEX_SHAKE_MAG2 1500000LL
#define BUNO_REFLEX_SHAKE_COOLDOWN_MS 120u
#define BUNO_REFLEX_SHAKE_WINDOW_MS 1000u
#define BUNO_REFLEX_NEAR_ONE_G_MIN_MAG2 490000LL
#define BUNO_REFLEX_NEAR_ONE_G_MAX_MAG2 1690000LL
#define BUNO_REFLEX_UPSIDE_DOWN_DOT -500000LL
#define BUNO_REFLEX_SOUND_VOLUME 70u

typedef struct {
    uint32_t now_ms;
    bool touch_pressed;
    /* BUNO_DROP_* bits: 1 = surface reflection present. */
    uint8_t drop_reflect_mask;
    bool imu_valid;
    int32_t accel_x_mg;
    int32_t accel_y_mg;
    int32_t accel_z_mg;
    bool tof_valid;
    uint16_t tof_distance_mm;
} buno_reflex_input_t;

typedef struct {
    bool emit_touch;
    uint8_t touch_kind; /* BUNO_TOUCH_KIND_* */

    bool emit_motion;
    uint8_t motion_kind; /* BUNO_MOTION_EVENT_* */
    uint8_t motion_param;

    bool emit_edge;
    uint8_t edge_sensor_mask; /* lost-reflection bits (BUNO_DROP_*) */

    bool emit_obstacle;
    uint16_t obstacle_mm;

    bool sound_req;
    uint16_t sound_id; /* BUNO_SOUND_ID_* */
    uint8_t sound_volume;

    bool force_servo_off;

    bool has_override;
    uint8_t expr_base;      /* BUNO_EXPR_BASE_* */
    uint8_t expr_intensity; /* 1..3 */
    uint8_t expr_modifier;  /* BUNO_EXPR_MODIFIER_* */
    uint32_t override_until_ms;
} buno_reflex_outputs_t;

typedef struct {
    bool initialized;

    /* Touch debounce + tap/stroke/long classification. */
    bool touch_raw_last;
    bool touch_stable_pressed;
    uint32_t touch_raw_since_ms;
    uint32_t touch_press_start_ms;
    bool touch_long_sent;
    bool tap_window_active;
    uint32_t tap_window_start_ms;
    uint8_t tap_count;

    /* Upright gravity auto-calibration while resting on all four drop sensors. */
    bool upright_calibrated;
    int32_t up_x_mg;
    int32_t up_y_mg;
    int32_t up_z_mg;
    uint8_t calib_samples;
    int32_t calib_sum_x_mg;
    int32_t calib_sum_y_mg;
    int32_t calib_sum_z_mg;

    /* Surface/lift/set-down/freefall state. */
    uint8_t surface_all_ticks;
    bool surface_latched;
    uint8_t lift_ticks;
    bool airborne;
    uint8_t freefall_ticks;
    bool freefall_active;
    uint8_t freefall_recover_ticks;
    uint8_t set_down_ticks;

    /* Orientation state. */
    uint8_t upside_candidate_ticks;
    bool upside_down_active;
    uint8_t upside_clear_ticks;

    /* Shake impulse counting. */
    bool shake_impulse_seen;
    uint32_t shake_window_start_ms;
    uint32_t last_shake_impulse_ms;
    uint8_t shake_count;

    /* Edge state. */
    uint8_t edge_candidate_ticks;
    bool edge_active;

    /* Obstacle state. */
    bool obstacle_active;
    uint8_t obstacle_clear_ticks;

    /* Local expression override. */
    bool override_active;
    uint8_t override_base;
    uint8_t override_intensity;
    uint8_t override_modifier;
    uint32_t override_until_ms;
} buno_reflex_fsm_t;

void buno_reflex_logic_init(buno_reflex_fsm_t *fsm);
void buno_reflex_logic_step(buno_reflex_fsm_t *fsm,
                            const buno_reflex_input_t *in,
                            buno_reflex_outputs_t *out);

/* BH1750 lux -> panel brightness percentage when brightness_mode=auto. */
uint8_t buno_reflex_auto_brightness(uint32_t lux);

#ifdef __cplusplus
}
#endif
