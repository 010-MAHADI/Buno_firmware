#include "wifi_board.h"
#include "led/led.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "buno/board_guard.h"
#include "buno/buno_audio_codec.h"
#include "buno/link.h"
#include "buno/link_display.h"
#include "buno/protocol_gen.h"

#include <driver/gpio.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define TAG "BunoMindBoard"

class BunoMindBoard : public WifiBoard {
private:
    Button boot_button_;
    Display* display_ = nullptr;
    bool board_ok_ = false;

    void InitializeSafePins() {
        /* Enable MAX98357A speaker amp (active high on SD). */
        gpio_config_t amp_sd_cfg = {
            .pin_bit_mask = (1ULL << BUNO_AMP_SD_GPIO),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&amp_sd_cfg));
        ESP_ERROR_CHECK(gpio_set_level(BUNO_AMP_SD_GPIO, 1));

        /* Keep partner reset line high-Z (input) until UART1 link supervisor (M1). */
        gpio_config_t b_reset_cfg = {
            .pin_bit_mask = (1ULL << BUNO_B_RESET_GPIO),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&b_reset_cfg));

        /* Hardware DPDT mic-mute switch sense (active low when muted). */
        gpio_config_t mute_cfg = {
            .pin_bit_mask = (1ULL << BUNO_MIC_MUTE_SENSE),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&mute_cfg));
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
    }

public:
    BunoMindBoard() : boot_button_(BOOT_BUTTON_GPIO) {
        char mac_str[18] = {0};
        board_ok_ = buno::CheckBoardGuard("buno-mind", mac_str, sizeof(mac_str));
        if (!board_ok_) {
            ESP_LOGE(TAG, "WRONG BOARD detected on ESP-A. Halting safely before driving pins.");
            while (true) {
                vTaskDelay(pdMS_TO_TICKS(5000));
            }
        }

        ESP_LOGI(TAG, "buno-mind initialized (proto=%d.%d, MAC=%s)",
                 BUNO_PROTO_VERSION_MAJOR, BUNO_PROTO_VERSION_MINOR, mac_str);

        display_ = new buno::LinkDisplay();
        InitializeSafePins();
        InitializeButtons();
        buno::Link::GetInstance().Start(0, 3, 0);
        buno::Link::GetInstance().RegisterMcpTools();
    }

    virtual Led* GetLed() override {
        static NoLed led;
        return &led;
    }

    virtual AudioCodec* GetAudioCodec() override {
        static buno::BunoAudioCodec audio_codec(
            AUDIO_INPUT_SAMPLE_RATE,
            AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_BCLK,
            AUDIO_I2S_GPIO_WS,
            AUDIO_I2S_GPIO_DOUT,
            AUDIO_I2S_GPIO_DIN);
        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }
};

DECLARE_BOARD(BunoMindBoard);
