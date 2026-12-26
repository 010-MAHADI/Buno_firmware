#include "reflex.h"

#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "board_pins.h"
#include "link.h"
#include "reflex_logic.h"
#include "sensors.h"
#include "tick_utils.h"

static const char *TAG = "buno_reflex";

static buno_reflex_fsm_t s_fsm;
static volatile bool s_initialized = false;

static portMUX_TYPE s_override_mux = portMUX_INITIALIZER_UNLOCKED;
static bool s_ov_active = false;
static uint8_t s_ov_base = 0;
static uint8_t s_ov_intensity = 0;
static uint8_t s_ov_modifier = 0;
static uint32_t s_ov_until_ms = 0;

static uint32_t uptime_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000LL);
}

static void handle_outputs(const buno_reflex_outputs_t *out) {
    if (out->emit_touch) {
        buno_link_send_evt_touch(out->touch_kind);
        ESP_LOGI(TAG, "EVT_TOUCH kind=%u", (unsigned)out->touch_kind);
    }
    if (out->emit_motion) {
        buno_link_send_evt_motion(out->motion_kind, out->motion_param);
        ESP_LOGI(TAG, "EVT_MOTION kind=%u param=%u",
                 (unsigned)out->motion_kind, (unsigned)out->motion_param);
    }
    if (out->emit_edge) {
        buno_link_send_evt_edge(out->edge_sensor_mask);
        ESP_LOGI(TAG, "EVT_EDGE lost_mask=0x%02X", (unsigned)out->edge_sensor_mask);
    }
    if (out->emit_obstacle) {
        buno_link_send_evt_obstacle(out->obstacle_mm);
        ESP_LOGI(TAG, "EVT_OBSTACLE distance_mm=%u", (unsigned)out->obstacle_mm);
    }
    if (out->sound_req) {
        buno_link_send_sound_req(out->sound_id, out->sound_volume);
    }
    if (out->force_servo_off) {
        gpio_set_level(SERVO_EN, 0);
    }

    portENTER_CRITICAL(&s_override_mux);
    s_ov_active = out->has_override;
    s_ov_base = out->expr_base;
    s_ov_intensity = out->expr_intensity;
    s_ov_modifier = out->expr_modifier;
    s_ov_until_ms = out->override_until_ms;
    portEXIT_CRITICAL(&s_override_mux);
}

static void reflex_task(void *arg) {
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();

    while (true) {
        uint32_t now = uptime_ms();
        buno_sensors_snapshot_t snap;
        buno_sensors_get_snapshot(&snap);

        buno_reflex_input_t in = {0};
        in.now_ms = now;
        in.touch_pressed = buno_sensors_touch_pressed();
        in.drop_reflect_mask = buno_sensors_drop_reflect_mask();
        in.imu_valid = snap.imu.valid &&
                       (uint32_t)(now - snap.imu.updated_ms) < 250u;
        in.accel_x_mg = snap.imu.x_mg;
        in.accel_y_mg = snap.imu.y_mg;
        in.accel_z_mg = snap.imu.z_mg;
        in.tof_valid = snap.tof.valid &&
                       (uint32_t)(now - snap.tof.updated_ms) < 250u;
        in.tof_distance_mm = snap.tof.distance_mm;

        buno_reflex_outputs_t out;
        buno_reflex_logic_step(&s_fsm, &in, &out);
        handle_outputs(&out);

        vTaskDelayUntil(&last_wake,
                        (TickType_t)buno_ms_to_ticks(BUNO_REFLEX_TICK_MS,
                                                      configTICK_RATE_HZ));
    }
}

void buno_reflex_init(void) {
    if (s_initialized) {
        return;
    }
    s_initialized = true;
    buno_reflex_logic_init(&s_fsm);
    portENTER_CRITICAL(&s_override_mux);
    s_ov_active = false;
    s_ov_base = 0;
    s_ov_intensity = 0;
    s_ov_modifier = 0;
    s_ov_until_ms = 0;
    portEXIT_CRITICAL(&s_override_mux);

    xTaskCreatePinnedToCore(reflex_task, "buno_reflex", 4096, NULL, 5, NULL, 0);
}

bool buno_reflex_get_override(uint32_t now_ms,
                              uint8_t *expr_base,
                              uint8_t *expr_intensity,
                              uint8_t *expr_modifier) {
    bool active = false;
    portENTER_CRITICAL(&s_override_mux);
    active = s_ov_active && (int32_t)(now_ms - s_ov_until_ms) < 0;
    if (active) {
        if (expr_base != NULL) {
            *expr_base = s_ov_base;
        }
        if (expr_intensity != NULL) {
            *expr_intensity = s_ov_intensity;
        }
        if (expr_modifier != NULL) {
            *expr_modifier = s_ov_modifier;
        }
    }
    portEXIT_CRITICAL(&s_override_mux);
    return active;
}
