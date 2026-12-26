#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"

#include "board_guard.h"
#include "board_pins.h"
#include "buno_clips_data.h"
#include "clips.h"
#include "display.h"
#include "expression.h"
#include "link.h"
#include "protocol_gen.h"
#include "reflex.h"
#include "reflex_logic.h"
#include "sensors.h"
#include "tick_utils.h"

static const char *TAG = "buno_body";

static void init_safe_boot_pins(void) {
    gpio_config_t servo_en_cfg = {
        .pin_bit_mask = (1ULL << SERVO_EN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&servo_en_cfg));
    ESP_ERROR_CHECK(gpio_set_level(SERVO_EN, 0));

    gpio_config_t a_reset_cfg = {
        .pin_bit_mask = (1ULL << A_RESET),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&a_reset_cfg));
}

static buno_disp_link_state_t current_disp_link_state(void) {
    if (buno_link_has_proto_mismatch()) {
        return BUNO_DISP_LINK_PROTO_MISMATCH;
    }
    if (buno_link_is_connected()) {
        return BUNO_DISP_LINK_OK;
    }
    if (buno_link_ever_connected()) {
        return BUNO_DISP_LINK_LOST;
    }
    return BUNO_DISP_LINK_WAITING;
}

static void display_task(void *arg) {
    (void)arg;
    buno_display_show_color_bars();
    vTaskDelay((TickType_t)buno_ms_to_ticks(1200u, configTICK_RATE_HZ));

    TickType_t last_wake = xTaskGetTickCount();
    buno_idle_t idle;
    uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000LL);
    buno_idle_init(&idle, now_ms, 0x42554E4Fu); /* "BUNO" */
    uint8_t last_brightness = 255u;

    while (true) {
        buno_body_state_t st;
        buno_link_get_state(&st);
        now_ms = (uint32_t)(esp_timer_get_time() / 1000LL);

        uint8_t expr_base = st.expr_base;
        uint8_t expr_intensity = st.expr_intensity;
        uint8_t expr_modifier = st.expr_modifier;
        int8_t expr_gaze_x = st.gaze_x;
        int8_t expr_gaze_y = st.gaze_y;
        bool clip_blink = false;
        uint8_t ov_base = 0, ov_intensity = 0, ov_modifier = 0;
        if (buno_reflex_get_override(now_ms, &ov_base, &ov_intensity, &ov_modifier)) {
            expr_base = ov_base;
            expr_intensity = ov_intensity;
            expr_modifier = ov_modifier;
        } else if (buno_link_ever_connected() && !buno_link_is_connected()) {
            /* Link-lost safe face. */
            expr_base = BUNO_EXPR_BASE_CONFUSED;
            expr_intensity = 2;
            expr_modifier = BUNO_EXPR_MODIFIER_NONE;
        } else {
            buno_clip_frame_t clip;
            if (buno_link_get_clip_frame(now_ms, &clip)) {
                expr_base = clip.base;
                expr_intensity = clip.intensity;
                expr_modifier = clip.modifier;
                expr_gaze_x = clip.gaze_x;
                expr_gaze_y = clip.gaze_y;
                clip_blink = clip.blink;
            }
        }

        buno_sensors_snapshot_t snap;
        buno_sensors_get_snapshot(&snap);
        uint8_t brightness = st.brightness_val;
        if (st.brightness_mode && snap.light.valid) {
            brightness = buno_reflex_auto_brightness(snap.light.lux);
        }
        if (brightness != last_brightness) {
            buno_display_set_brightness(brightness);
            last_brightness = brightness;
        }

        bool blink_closed = false;
        int8_t idle_dx = 0;
        int8_t idle_dy = 0;
        buno_idle_update(&idle, now_ms, &blink_closed, &idle_dx, &idle_dy);
        blink_closed = blink_closed || clip_blink;
        idle_dy = (int8_t)(idle_dy + buno_idle_breathing(now_ms));
        uint8_t mouth = buno_link_get_mouth_level(now_ms);

        buno_display_render_expression(
            expr_base,
            expr_intensity,
            expr_modifier,
            expr_gaze_x,
            expr_gaze_y,
            blink_closed,
            mouth,
            idle_dx,
            idle_dy,
            current_disp_link_state()
        );
        vTaskDelayUntil(&last_wake, (TickType_t)buno_ms_to_ticks(33u, configTICK_RATE_HZ));
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    const esp_app_desc_t *app = esp_app_get_description();
    char mac_str[18] = {0};

    ESP_LOGI(TAG, "Booting buno-body fw=%s proto=%d.%d",
             app->version, BUNO_PROTO_VERSION_MAJOR, BUNO_PROTO_VERSION_MINOR);

    if (!buno_board_guard_check("buno-body", mac_str, sizeof(mac_str))) {
        ESP_LOGE(TAG, "Halting safely without driving peripheral pins.");
        while (true) {
            vTaskDelay((TickType_t)buno_ms_to_ticks(5000u, configTICK_RATE_HZ));
        }
    }

    init_safe_boot_pins();
    buno_display_init();
    buno_sensors_init();
    if (buno_clips_init(buno_clips_json, buno_clips_json_len)) {
        ESP_LOGI(TAG, "Clip catalog ready (%u clips)", (unsigned)buno_clips_count());
    } else {
        ESP_LOGE(TAG, "Clip catalog parse failed; CLIP_PLAY disabled");
    }
    buno_link_init(0, 6, 0);
    buno_reflex_init();

    xTaskCreatePinnedToCore(display_task, "buno_display", 4096, NULL, 4, NULL, 1);

    uint32_t tick = 0;
    while (true) {
        uint32_t rx = 0, tx = 0, crc_err = 0;
        buno_link_get_stats(&rx, &tx, &crc_err);
        ESP_LOGI(TAG, "ALIVE role=buno-body fw=%s mac=%s link=%s rx=%lu tx=%lu crc_err=%lu up_s=%lu",
                 app->version,
                 mac_str,
                 buno_link_is_connected() ? "OK" : (buno_link_ever_connected() ? "LOST" : "WAIT"),
                 (unsigned long)rx,
                 (unsigned long)tx,
                 (unsigned long)crc_err,
                 (unsigned long)(tick * 5));
        buno_sensors_snapshot_t snap;
        buno_sensors_get_snapshot(&snap);
        ESP_LOGI(TAG, "SENS present=0x%02lX env=%d temp_x100=%ld press_pa=%lu lux=%lu tof_mm=%u imu=%d accel_mg=(%ld,%ld,%ld) touch=%d drop=0x%X",
                 (unsigned long)snap.present_mask,
                 snap.env.valid ? 1 : 0,
                 (long)snap.env.temp_c_x100,
                 (unsigned long)snap.env.pressure_pa,
                 (unsigned long)snap.light.lux,
                 (unsigned)snap.tof.distance_mm,
                 snap.imu.valid ? 1 : 0,
                 (long)snap.imu.x_mg,
                 (long)snap.imu.y_mg,
                 (long)snap.imu.z_mg,
                 buno_sensors_touch_pressed() ? 1 : 0,
                 (unsigned)buno_sensors_drop_reflect_mask());
        tick++;
        vTaskDelay((TickType_t)buno_ms_to_ticks(5000u, configTICK_RATE_HZ));
    }
}
