#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "board_guard.h"
#include "board_pins.h"
#include "protocol_gen.h"

static const char *TAG = "buno_body";

static void init_safe_boot_pins(void) {
    /* Keep servo power rail disabled at boot before any gait/servo logic exists. */
    gpio_config_t servo_en_cfg = {
        .pin_bit_mask = (1ULL << SERVO_EN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&servo_en_cfg));
    ESP_ERROR_CHECK(gpio_set_level(SERVO_EN, 0));

    /* Keep partner reset line released (input / high-Z) until link FSM is active (M1). */
    gpio_config_t a_reset_cfg = {
        .pin_bit_mask = (1ULL << A_RESET),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&a_reset_cfg));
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
            vTaskDelay(pdMS_TO_TICKS(5000));
        }
    }

    init_safe_boot_pins();
    ESP_LOGI(TAG, "M0 board self-test ready. Report MAC=%s to docs/BOARDS.md", mac_str);

    uint32_t tick = 0;
    while (true) {
        ESP_LOGI(TAG, "ALIVE role=buno-body fw=%s mac=%s uptime_s=%lu",
                 app->version, mac_str, (unsigned long)(tick * 5));
        tick++;
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
