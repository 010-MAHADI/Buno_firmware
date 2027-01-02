#include "servo.h"

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "board_pins.h"
#include "tick_utils.h"

static const char *TAG = "buno_servo";

#define SERVO_MODE          LEDC_LOW_SPEED_MODE
#define SERVO_TIMER         LEDC_TIMER_1
#define SERVO_RES           LEDC_TIMER_14_BIT
#define SERVO_DUTY_MAX      16383u
#define SERVO_PWM_HZ        50u
#define SERVO_PERIOD_US     20000u
#define SERVO_NEUTRAL_US    1500
#define SERVO_MAX_US        2500
#define SERVO_MIN_US        500
#define SERVO_TWITCH_MS     320u
#define SERVO_TWITCH_AMP_US 160

static const gpio_num_t s_servo_gpio[4] = {SERVO_1, SERVO_2, SERVO_3, SERVO_4};
static const ledc_channel_t s_servo_chan[4] = {
    LEDC_CHANNEL_1, LEDC_CHANNEL_2, LEDC_CHANNEL_3, LEDC_CHANNEL_4
};
static const int s_servo_sign[4] = {1, -1, 1, -1};

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t s_request = 0;
static volatile bool s_cancel = false;
static volatile bool s_initialized = false;

static uint32_t uptime_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000LL);
}

static void servo_write_us(uint8_t idx, int pulse_us) {
    if (pulse_us < SERVO_MIN_US) {
        pulse_us = SERVO_MIN_US;
    } else if (pulse_us > SERVO_MAX_US) {
        pulse_us = SERVO_MAX_US;
    }
    uint32_t duty = ((uint32_t)pulse_us * SERVO_DUTY_MAX) / SERVO_PERIOD_US;
    (void)ledc_set_duty(SERVO_MODE, s_servo_chan[idx], duty);
    (void)ledc_update_duty(SERVO_MODE, s_servo_chan[idx]);
}

static void servo_write_all_neutral(void) {
    for (uint8_t i = 0; i < 4; ++i) {
        servo_write_us(i, SERVO_NEUTRAL_US);
    }
}

static int twitch_offset_us(uint32_t elapsed_ms) {
    if (elapsed_ms < 80u) {
        return (SERVO_TWITCH_AMP_US * (int)elapsed_ms) / 80;
    }
    if (elapsed_ms < 200u) {
        int t = (int)(elapsed_ms - 80u);
        return SERVO_TWITCH_AMP_US - (2 * SERVO_TWITCH_AMP_US * t) / 120;
    }
    if (elapsed_ms < SERVO_TWITCH_MS) {
        int t = (int)(elapsed_ms - 200u);
        return -SERVO_TWITCH_AMP_US +
               (SERVO_TWITCH_AMP_US * t) / (int)(SERVO_TWITCH_MS - 200u);
    }
    return 0;
}

static void servo_task(void *arg) {
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t seen_request = 0;
    bool active = false;
    uint32_t start_ms = 0;

    while (true) {
        uint32_t now = uptime_ms();
        uint32_t req = s_request;
        if (req != seen_request) {
            seen_request = req;
            active = true;
            start_ms = now;
            s_cancel = false;
            gpio_set_level(SERVO_EN, 1);
        }

        if (active) {
            uint32_t elapsed = (uint32_t)(now - start_ms);
            if (s_cancel || elapsed >= SERVO_TWITCH_MS) {
                servo_write_all_neutral();
                gpio_set_level(SERVO_EN, 0);
                active = false;
                s_cancel = false;
            } else {
                int offset = twitch_offset_us(elapsed);
                for (uint8_t i = 0; i < 4; ++i) {
                    servo_write_us(i, SERVO_NEUTRAL_US + offset * s_servo_sign[i]);
                }
            }
        }
        vTaskDelayUntil(&last_wake, (TickType_t)buno_ms_to_ticks(5u, configTICK_RATE_HZ));
    }
}

void buno_servo_init(void) {
    if (s_initialized) {
        return;
    }
    s_initialized = true;

    const ledc_timer_config_t timer_cfg = {
        .speed_mode = SERVO_MODE,
        .duty_resolution = SERVO_RES,
        .timer_num = SERVO_TIMER,
        .freq_hz = SERVO_PWM_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
        .deconfigure = false,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    for (uint8_t i = 0; i < 4; ++i) {
        const ledc_channel_config_t ch_cfg = {
            .gpio_num = s_servo_gpio[i],
            .speed_mode = SERVO_MODE,
            .channel = s_servo_chan[i],
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = SERVO_TIMER,
            .duty = (SERVO_DUTY_MAX * SERVO_NEUTRAL_US) / SERVO_PERIOD_US,
            .hpoint = 0,
            .flags = {
                .output_invert = 0,
            },
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
    }
    gpio_set_level(SERVO_EN, 0);
    ESP_LOGI(TAG, "4x servo LEDC PWM ready (50 Hz, neutral 1500 us, SERVO_EN=GPIO%d)", SERVO_EN);
    xTaskCreatePinnedToCore(servo_task, "buno_servo", 3072, NULL, 3, NULL, 1);
}

void buno_servo_startle_twitch(void) {
    portENTER_CRITICAL(&s_mux);
    s_request++;
    s_cancel = false;
    portEXIT_CRITICAL(&s_mux);
}

void buno_servo_stop(void) {
    portENTER_CRITICAL(&s_mux);
    s_cancel = true;
    portEXIT_CRITICAL(&s_mux);
}
