#include "reflex_logic.h"

#include <string.h>

static void set_override(buno_reflex_fsm_t *fsm, uint8_t base, uint8_t intensity,
                         uint8_t modifier, uint32_t now_ms, uint32_t hold_ms) {
    fsm->override_active = true;
    fsm->override_base = base;
    fsm->override_intensity = intensity;
    fsm->override_modifier = modifier;
    fsm->override_until_ms = now_ms + hold_ms;
}

static void emit_motion(buno_reflex_outputs_t *out, uint8_t kind, uint8_t param) {
    out->emit_motion = true;
    out->motion_kind = kind;
    out->motion_param = param;
}

static void emit_sound(buno_reflex_outputs_t *out, uint16_t sound_id) {
    out->sound_req = true;
    out->sound_id = sound_id;
    out->sound_volume = BUNO_REFLEX_SOUND_VOLUME;
}

static int64_t accel_mag2(int32_t x, int32_t y, int32_t z) {
    int64_t x64 = x;
    int64_t y64 = y;
    int64_t z64 = z;
    return x64 * x64 + y64 * y64 + z64 * z64;
}

void buno_reflex_logic_init(buno_reflex_fsm_t *fsm) {
    if (fsm != NULL) {
        memset(fsm, 0, sizeof(*fsm));
        fsm->initialized = true;
    }
}

void buno_reflex_logic_step(buno_reflex_fsm_t *fsm,
                            const buno_reflex_input_t *in,
                            buno_reflex_outputs_t *out) {
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    if (fsm == NULL || in == NULL) {
        return;
    }
    if (!fsm->initialized) {
        buno_reflex_logic_init(fsm);
    }

    const uint32_t now = in->now_ms;
    const uint8_t mask = in->drop_reflect_mask;
    const bool imu_valid = in->imu_valid;
    const int64_t mag2 = imu_valid
        ? accel_mag2(in->accel_x_mg, in->accel_y_mg, in->accel_z_mg)
        : 0;
    const bool near_1g = imu_valid &&
        mag2 >= BUNO_REFLEX_NEAR_ONE_G_MIN_MAG2 &&
        mag2 <= BUNO_REFLEX_NEAR_ONE_G_MAX_MAG2;
    const bool freefall_now = imu_valid && mag2 < BUNO_REFLEX_FREEFALL_MAG2;

    /* ---------------- Touch: debounce, TAP/LONG/STROKE ---------------- */
    if (in->touch_pressed != fsm->touch_raw_last) {
        fsm->touch_raw_last = in->touch_pressed;
        fsm->touch_raw_since_ms = now;
    }
    if (fsm->touch_raw_last != fsm->touch_stable_pressed &&
        (uint32_t)(now - fsm->touch_raw_since_ms) >= BUNO_REFLEX_TOUCH_DEBOUNCE_MS) {
        fsm->touch_stable_pressed = fsm->touch_raw_last;
        if (fsm->touch_stable_pressed) {
            fsm->touch_press_start_ms = now;
            fsm->touch_long_sent = false;
        } else {
            uint32_t held_ms = now - fsm->touch_press_start_ms;
            if (!fsm->touch_long_sent && held_ms < BUNO_REFLEX_TOUCH_LONG_MS) {
                if (!fsm->tap_window_active ||
                    (uint32_t)(now - fsm->tap_window_start_ms) > BUNO_REFLEX_STROKE_WINDOW_MS) {
                    fsm->tap_window_active = true;
                    fsm->tap_window_start_ms = now;
                    fsm->tap_count = 0;
                }
                if (fsm->tap_count < 255u) {
                    fsm->tap_count++;
                }
                if (fsm->tap_count >= BUNO_REFLEX_STROKE_TAPS) {
                    fsm->tap_count = 0;
                    fsm->tap_window_active = false;
                    out->emit_touch = true;
                    out->touch_kind = BUNO_TOUCH_KIND_STROKE;
                    set_override(fsm, BUNO_EXPR_BASE_LOVE, 2,
                                 BUNO_EXPR_MODIFIER_NONE, now, 1500u);
                    emit_sound(out, BUNO_SOUND_ID_PURR_LOVE);
                } else {
                    out->emit_touch = true;
                    out->touch_kind = BUNO_TOUCH_KIND_TAP;
                    set_override(fsm, BUNO_EXPR_BASE_HAPPY, 2,
                                 BUNO_EXPR_MODIFIER_NONE, now, 800u);
                    emit_sound(out, BUNO_SOUND_ID_HAPPY_CHIRP);
                }
            }
        }
    }
    if (fsm->touch_stable_pressed) {
        uint32_t held_ms = now - fsm->touch_press_start_ms;
        if (!fsm->touch_long_sent && held_ms >= BUNO_REFLEX_TOUCH_LONG_MS) {
            fsm->touch_long_sent = true;
            fsm->tap_count = 0;
            fsm->tap_window_active = false;
            out->emit_touch = true;
            out->touch_kind = BUNO_TOUCH_KIND_LONG;
            set_override(fsm, BUNO_EXPR_BASE_LOVE, 2,
                         BUNO_EXPR_MODIFIER_NONE, now, 2000u);
            emit_sound(out, BUNO_SOUND_ID_PURR_LOVE);
        } else if (fsm->touch_long_sent) {
            /* Keep the Love face for as long as the touch is held. */
            set_override(fsm, BUNO_EXPR_BASE_LOVE, 2,
                         BUNO_EXPR_MODIFIER_NONE, now, 400u);
        }
    }

    /* ---------------- Surface latch + upright gravity calibration ------- */
    if (mask == BUNO_DROP_ALL_MASK) {
        if (fsm->surface_all_ticks < 255u) {
            fsm->surface_all_ticks++;
        }
        if (fsm->surface_all_ticks >= 2u) {
            fsm->surface_latched = true;
        }
    } else {
        fsm->surface_all_ticks = 0;
    }

    if (!fsm->upright_calibrated) {
        if (mask == BUNO_DROP_ALL_MASK && near_1g) {
            fsm->calib_sum_x_mg += in->accel_x_mg;
            fsm->calib_sum_y_mg += in->accel_y_mg;
            fsm->calib_sum_z_mg += in->accel_z_mg;
            if (fsm->calib_samples < 255u) {
                fsm->calib_samples++;
            }
            if (fsm->calib_samples >= BUNO_REFLEX_UPRIGHT_CAL_SAMPLES) {
                fsm->up_x_mg = fsm->calib_sum_x_mg / (int32_t)fsm->calib_samples;
                fsm->up_y_mg = fsm->calib_sum_y_mg / (int32_t)fsm->calib_samples;
                fsm->up_z_mg = fsm->calib_sum_z_mg / (int32_t)fsm->calib_samples;
                fsm->upright_calibrated = true;
            }
        } else {
            fsm->calib_samples = 0;
            fsm->calib_sum_x_mg = 0;
            fsm->calib_sum_y_mg = 0;
            fsm->calib_sum_z_mg = 0;
        }
    }

    /* ---------------- Free fall (2 consecutive samples < 0.3 g) --------- */
    if (freefall_now) {
        fsm->freefall_recover_ticks = 0;
        if (fsm->freefall_ticks < 255u) {
            fsm->freefall_ticks++;
        }
        if (!fsm->freefall_active && fsm->freefall_ticks >= 2u) {
            fsm->freefall_active = true;
            fsm->airborne = true;
            fsm->surface_latched = false;
            fsm->lift_ticks = 0;
            emit_motion(out, BUNO_MOTION_EVENT_FREE_FALL, 0);
            set_override(fsm, BUNO_EXPR_BASE_SHOCKED, 3,
                         BUNO_EXPR_MODIFIER_NONE, now, 1500u);
            emit_sound(out, BUNO_SOUND_ID_STARTLED);
        }
    } else {
        fsm->freefall_ticks = 0;
        if (fsm->freefall_active) {
            if (imu_valid && mag2 > 250000LL) {
                if (fsm->freefall_recover_ticks < 255u) {
                    fsm->freefall_recover_ticks++;
                }
                if (fsm->freefall_recover_ticks >= 2u) {
                    fsm->freefall_active = false;
                    fsm->freefall_recover_ticks = 0;
                }
            } else if (!imu_valid) {
                /* Keep state until IMU data is available again. */
            } else {
                fsm->freefall_recover_ticks = 0;
            }
        }
    }

    /* ---------------- Lifted (all drop reflections lost) ---------------- */
    if (!fsm->airborne && !fsm->freefall_active && !freefall_now &&
        fsm->surface_latched && mask == 0u) {
        if (fsm->lift_ticks < 255u) {
            fsm->lift_ticks++;
        }
        if (fsm->lift_ticks >= 2u) {
            fsm->lift_ticks = 0;
            fsm->airborne = true;
            fsm->surface_latched = false;
            emit_motion(out, BUNO_MOTION_EVENT_LIFTED, 0);
            set_override(fsm, BUNO_EXPR_BASE_THINKING, 2,
                         BUNO_EXPR_MODIFIER_NONE, now, 1500u);
            out->force_servo_off = true;
        }
    } else {
        fsm->lift_ticks = 0;
    }

    /* ---------------- Set down (reflections back + ~1 g) ---------------- */
    if (fsm->airborne && !fsm->freefall_active && !freefall_now &&
        near_1g && mask == BUNO_DROP_ALL_MASK) {
        if (fsm->set_down_ticks < 255u) {
            fsm->set_down_ticks++;
        }
        if (fsm->set_down_ticks >= 2u) {
            fsm->set_down_ticks = 0;
            fsm->airborne = false;
            fsm->surface_latched = true;
            fsm->surface_all_ticks = 2u;
            emit_motion(out, BUNO_MOTION_EVENT_SET_DOWN, 0);
            set_override(fsm, BUNO_EXPR_BASE_JOY, 1,
                         BUNO_EXPR_MODIFIER_NONE, now, 1200u);
        }
    } else {
        fsm->set_down_ticks = 0;
    }

    /* ---------------- Upside-down orientation (calibrated gravity) ------ */
    if (fsm->upright_calibrated && imu_valid) {
        int64_t dot = (int64_t)in->accel_x_mg * (int64_t)fsm->up_x_mg +
                      (int64_t)in->accel_y_mg * (int64_t)fsm->up_y_mg +
                      (int64_t)in->accel_z_mg * (int64_t)fsm->up_z_mg;
        bool upside_now = dot < BUNO_REFLEX_UPSIDE_DOWN_DOT;
        if (upside_now) {
            fsm->upside_clear_ticks = 0;
            if (!fsm->upside_down_active) {
                if (fsm->upside_candidate_ticks < 255u) {
                    fsm->upside_candidate_ticks++;
                }
                if (fsm->upside_candidate_ticks >= BUNO_REFLEX_UPSIDE_DOWN_SAMPLES) {
                    fsm->upside_down_active = true;
                    fsm->upside_candidate_ticks = 0;
                    emit_motion(out, BUNO_MOTION_EVENT_UPSIDE_DOWN, 0);
                    set_override(fsm, BUNO_EXPR_BASE_CONFUSED, 3,
                                 BUNO_EXPR_MODIFIER_NONE, now, 700u);
                    emit_sound(out, BUNO_SOUND_ID_PUT_ME_DOWN);
                }
            } else {
                set_override(fsm, BUNO_EXPR_BASE_CONFUSED, 3,
                             BUNO_EXPR_MODIFIER_NONE, now, 400u);
            }
        } else {
            fsm->upside_candidate_ticks = 0;
            if (fsm->upside_down_active) {
                if (fsm->upside_clear_ticks < 255u) {
                    fsm->upside_clear_ticks++;
                }
                if (fsm->upside_clear_ticks >= 2u) {
                    fsm->upside_down_active = false;
                    fsm->upside_clear_ticks = 0;
                }
            }
        }
    } else {
        fsm->upside_candidate_ticks = 0;
        fsm->upside_clear_ticks = 0;
    }

    /* ---------------- Shake impulses -> Annoyed / Angry ------------------ */
    if (imu_valid && !fsm->freefall_active && !freefall_now && fsm->lift_ticks == 0u &&
        mag2 > BUNO_REFLEX_SHAKE_MAG2 && !out->emit_motion) {
        bool cooldown_ok = !fsm->shake_impulse_seen ||
            (uint32_t)(now - fsm->last_shake_impulse_ms) >= BUNO_REFLEX_SHAKE_COOLDOWN_MS;
        if (cooldown_ok) {
            if (!fsm->shake_impulse_seen || fsm->shake_count == 0u ||
                (uint32_t)(now - fsm->shake_window_start_ms) > BUNO_REFLEX_SHAKE_WINDOW_MS) {
                fsm->shake_window_start_ms = now;
                fsm->shake_count = 0;
            }
            if (fsm->shake_count < 255u) {
                fsm->shake_count++;
            }
            fsm->shake_impulse_seen = true;
            fsm->last_shake_impulse_ms = now;
            emit_motion(out, BUNO_MOTION_EVENT_SHAKE, fsm->shake_count);
            if (fsm->shake_count >= 3u) {
                set_override(fsm, BUNO_EXPR_BASE_ANGRY, 3,
                             BUNO_EXPR_MODIFIER_NONE, now, 1800u);
            } else {
                set_override(fsm, BUNO_EXPR_BASE_ANGRY, 1,
                             BUNO_EXPR_MODIFIER_NONE, now, 1000u);
            }
        }
    }

    /* ---------------- Obstacle (ToF <= 150 mm, clear > 180 mm) ----------- */
    bool obstacle_now = in->tof_valid && in->tof_distance_mm > 0u &&
                        in->tof_distance_mm <= BUNO_REFLEX_OBSTACLE_TRIGGER_MM;
    if (obstacle_now) {
        fsm->obstacle_clear_ticks = 0;
        if (!fsm->obstacle_active) {
            fsm->obstacle_active = true;
            out->emit_obstacle = true;
            out->obstacle_mm = in->tof_distance_mm;
            set_override(fsm, BUNO_EXPR_BASE_THINKING, 2,
                         BUNO_EXPR_MODIFIER_NONE, now, 1500u);
            out->force_servo_off = true;
        }
    } else if (fsm->obstacle_active) {
        bool clear_now = in->tof_valid &&
                         in->tof_distance_mm > BUNO_REFLEX_OBSTACLE_CLEAR_MM;
        if (!in->tof_valid || clear_now) {
            if (fsm->obstacle_clear_ticks < 255u) {
                fsm->obstacle_clear_ticks++;
            }
            if (fsm->obstacle_clear_ticks >= BUNO_REFLEX_OBSTACLE_CLEAR_SAMPLES) {
                fsm->obstacle_active = false;
                fsm->obstacle_clear_ticks = 0;
            }
        } else {
            /* 151..180 mm hysteresis band: keep active, no clear counting. */
            fsm->obstacle_clear_ticks = 0;
        }
    } else {
        fsm->obstacle_clear_ticks = 0;
    }
    if (fsm->obstacle_active &&
        (!fsm->override_active || fsm->override_base == BUNO_EXPR_BASE_THINKING)) {
        /* Keep curious while blocked, but let touch reactions play out. */
        set_override(fsm, BUNO_EXPR_BASE_THINKING, 2,
                     BUNO_EXPR_MODIFIER_NONE, now, 400u);
    }

    /* ---------------- Edge (partial drop reflection loss, 2 samples) ---- */
    bool partial = (mask != 0u && mask != BUNO_DROP_ALL_MASK);
    bool edge_imu_ok = !imu_valid || near_1g;
    if (!fsm->airborne && !fsm->freefall_active && !freefall_now &&
        partial && edge_imu_ok) {
        if (!fsm->edge_active) {
            if (fsm->edge_candidate_ticks < 255u) {
                fsm->edge_candidate_ticks++;
            }
            if (fsm->edge_candidate_ticks >= BUNO_REFLEX_EDGE_DEBOUNCE_SAMPLES) {
                fsm->edge_active = true;
                out->emit_edge = true;
                out->edge_sensor_mask = (uint8_t)(BUNO_DROP_ALL_MASK & (uint8_t)~mask);
                out->force_servo_off = true;
                set_override(fsm, BUNO_EXPR_BASE_SURPRISED, 3,
                             BUNO_EXPR_MODIFIER_NONE, now, 1500u);
            }
        }
    } else {
        fsm->edge_candidate_ticks = 0;
        if (mask == BUNO_DROP_ALL_MASK || mask == 0u || fsm->airborne) {
            fsm->edge_active = false;
        }
    }
    if (fsm->edge_active) {
        /* Stay surprised and stopped while the edge condition persists. */
        set_override(fsm, BUNO_EXPR_BASE_SURPRISED, 3,
                     BUNO_EXPR_MODIFIER_NONE, now, 400u);
    }

    /* ---------------- Servo safety + override output -------------------- */
    if (fsm->airborne || fsm->freefall_active || fsm->edge_active ||
        fsm->obstacle_active) {
        out->force_servo_off = true;
    }

    if (fsm->override_active &&
        (int32_t)(now - fsm->override_until_ms) >= 0) {
        fsm->override_active = false;
    }
    out->has_override = fsm->override_active;
    out->expr_base = fsm->override_base;
    out->expr_intensity = fsm->override_intensity;
    out->expr_modifier = fsm->override_modifier;
    out->override_until_ms = fsm->override_until_ms;
}

uint8_t buno_reflex_auto_brightness(uint32_t lux) {
    if (lux < 20u) {
        return 25u;
    }
    if (lux < 100u) {
        return 40u;
    }
    if (lux < 300u) {
        return 60u;
    }
    if (lux < 800u) {
        return 80u;
    }
    return 100u;
}
