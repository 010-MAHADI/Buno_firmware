#include "light_monitor.h"

#include <cstring>

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "boards/buno-mind/config.h"
#include "link.h"

namespace buno {

namespace {
constexpr const char* kTag = "buno_light";
constexpr adc_channel_t kLdrAdcChannel = ADC_CHANNEL_9;
constexpr uint16_t kLdrMaxRaw = 4095u;

uint32_t UptimeMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000LL);
}

void MergeActions(LightActions* dst, const LightActions& src) {
    dst->startle = dst->startle || src.startle;
    dst->yawn = dst->yawn || src.yawn;
    dst->sleepy = dst->sleepy || src.sleepy;
    dst->fall_asleep = dst->fall_asleep || src.fall_asleep;
    dst->enter_soft_sleep = dst->enter_soft_sleep || src.enter_soft_sleep;
    dst->wake = dst->wake || src.wake;
    if (src.sleep_reason != SoftSleepReason::kNone) {
        dst->sleep_reason = src.sleep_reason;
    }
}

const char* LevelName(LightLevel level) {
    switch (level) {
        case LightLevel::kDark:
            return "DARK";
        case LightLevel::kBright:
            return "BRIGHT";
        default:
            return "UNKNOWN";
    }
}
}  // namespace

void LightMonitor::Start() {
    if (started_.exchange(true)) {
        return;
    }
    ESP_LOGI(kTag,
             "LDR monitor starting on GPIO%d (ADC1_CH9): dark<=%u bright>=%u filter=%u x %ums, "
             "startle cooldown=%lums, dark yawn=%lums sleep=%lums, idle sleep=%lums",
             BUNO_LDR_GPIO, static_cast<unsigned>(kLdrDarkThresholdRaw),
             static_cast<unsigned>(kLdrBrightThresholdRaw),
             static_cast<unsigned>(kLdrFilterSamples),
             static_cast<unsigned>(kLdrSampleIntervalMs),
             static_cast<unsigned long>(kLightStartleCooldownMs),
             static_cast<unsigned long>(kDarkYawnMs),
             static_cast<unsigned long>(kDarkSleepMs),
             static_cast<unsigned long>(kIdleSleepTimeoutMs));
    xTaskCreatePinnedToCore(
        [](void* arg) { static_cast<LightMonitor*>(arg)->RunTask(); },
        "buno_light", 4096, this, 4, nullptr, 0);
}

void LightMonitor::NotifyActivity() {
    activity_pending_.store(true);
}

LightMonitor::Status LightMonitor::GetStatus() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    return status_;
}

uint16_t LightMonitor::ReadRaw() const {
    if (adc_ == nullptr || !adc_ready_) {
        return kLdrMaxRaw;
    }
    uint32_t sum = 0;
    uint8_t ok = 0;
    for (uint8_t i = 0; i < kLdrOversampleCount; ++i) {
        int value = 0;
        if (adc_oneshot_read(adc_, kLdrAdcChannel, &value) == ESP_OK) {
            if (value < 0) {
                value = 0;
            } else if (value > kLdrMaxRaw) {
                value = kLdrMaxRaw;
            }
            sum += static_cast<uint32_t>(value);
            ok++;
        }
    }
    if (ok == 0) {
        return kLdrMaxRaw;
    }
    return static_cast<uint16_t>((sum + (ok / 2u)) / ok);
}

void LightMonitor::RememberAutoExpression(uint8_t base, uint32_t now_ms, uint32_t restore_ms) {
    has_auto_expr_ = true;
    auto_expr_base_ = base;
    restore_pending_ = restore_ms > 0u;
    restore_at_ms_ = now_ms + restore_ms;
}

void LightMonitor::RestoreAutoExpressionIfCurrent() {
    restore_pending_ = false;
    if (has_auto_expr_ && !Link::GetInstance().IsSpeaking() &&
        Link::GetInstance().GetExpressionBase() == auto_expr_base_) {
        Link::GetInstance().SetExpressionQuiet(BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE);
    }
    has_auto_expr_ = false;
}

void LightMonitor::ApplyActions(const LightActions& actions, uint32_t now_ms) {
    auto& link = Link::GetInstance();

    if (actions.wake) {
        link.SetSleepMode(BUNO_SLEEP_MODE_AWAKE);
        RestoreAutoExpressionIfCurrent();
        ESP_LOGI(kTag, "Wake from soft sleep (activity or light change)");
    }
    if (actions.startle) {
        link.SetExpression(BUNO_EXPR_BASE_SCARED, 3, BUNO_EXPR_MODIFIER_NONE, kStartleRestoreMs);
        link.StartleTwitch();
        RememberAutoExpression(BUNO_EXPR_BASE_SCARED, now_ms, kStartleRestoreMs);
        ESP_LOGI(kTag, "Light/dark change -> startled face + sound + limb twitch");
    }
    if (actions.yawn) {
        link.SetExpression(BUNO_EXPR_BASE_YAWN, 2, BUNO_EXPR_MODIFIER_NONE, 0);
        RememberAutoExpression(BUNO_EXPR_BASE_YAWN, now_ms, 0);
        ESP_LOGI(kTag, "Prolonged dark -> yawn");
    }
    if (actions.sleepy) {
        link.SetExpression(BUNO_EXPR_BASE_SLEEPY, 2, BUNO_EXPR_MODIFIER_NONE, 0);
        RememberAutoExpression(BUNO_EXPR_BASE_SLEEPY, now_ms, 0);
        ESP_LOGI(kTag, "Prolonged dark -> sleepy slow blink");
    }
    if (actions.fall_asleep) {
        link.SetExpression(BUNO_EXPR_BASE_ASLEEP, 2, BUNO_EXPR_MODIFIER_NONE, 0);
        RememberAutoExpression(BUNO_EXPR_BASE_ASLEEP, now_ms, 0);
        ESP_LOGI(kTag, "Prolonged dark -> gradual sleep");
    }
    if (actions.enter_soft_sleep) {
        link.SetSleepMode(BUNO_SLEEP_MODE_SOFT_SLEEP);
        ESP_LOGI(kTag, "Entering soft sleep reason=%u",
                 static_cast<unsigned>(actions.sleep_reason));
    }
}

void LightMonitor::RunTask() {
    adc_oneshot_unit_init_cfg_t unit_cfg = {};
    unit_cfg.unit_id = ADC_UNIT_1;
    unit_cfg.ulp_mode = ADC_ULP_MODE_DISABLE;
    esp_err_t err = adc_oneshot_new_unit(&unit_cfg, &adc_);
    if (err == ESP_OK) {
        adc_oneshot_chan_cfg_t chan_cfg = {};
        chan_cfg.atten = ADC_ATTEN_DB_12;
        chan_cfg.bitwidth = ADC_BITWIDTH_12;
        err = adc_oneshot_config_channel(adc_, kLdrAdcChannel, &chan_cfg);
        if (err == ESP_OK) {
            adc_ready_ = true;
        } else {
            ESP_LOGE(kTag, "LDR ADC channel config failed: %s", esp_err_to_name(err));
            adc_oneshot_del_unit(adc_);
            adc_ = nullptr;
        }
    } else {
        ESP_LOGE(kTag, "LDR ADC unit init failed: %s", esp_err_to_name(err));
        adc_ = nullptr;
    }

    uint32_t last_log_ms = 0;
    bool has_logged = false;
    LightLevel last_logged_level = LightLevel::kUnknown;
    TickType_t last_wake = xTaskGetTickCount();

    while (true) {
        uint32_t now_ms = UptimeMs();
        uint16_t raw = ReadRaw();

        LightActions actions{};
        if (activity_pending_.exchange(false)) {
            LightActions activity_actions{};
            logic_.NotifyActivity(now_ms, &activity_actions);
            MergeActions(&actions, activity_actions);
        }
        {
            LightActions sample_actions{};
            logic_.FeedSample(now_ms, raw, &sample_actions);
            MergeActions(&actions, sample_actions);
        }

        if (restore_pending_ &&
            static_cast<int32_t>(now_ms - restore_at_ms_) >= 0) {
            RestoreAutoExpressionIfCurrent();
        }

        Status status;
        status.valid = logic_.LevelKnown();
        status.raw = logic_.last_raw();
        status.filtered = logic_.filtered_raw();
        status.dark = logic_.IsDark();
        status.soft_sleep = logic_.IsSoftSleep();
        status.sleep_reason = static_cast<uint8_t>(logic_.sleep_reason());
        {
            std::lock_guard<std::mutex> lock(status_mutex_);
            status_ = status;
        }

        const bool any_action = actions.startle || actions.yawn || actions.sleepy ||
                                actions.fall_asleep || actions.enter_soft_sleep || actions.wake;
        const bool level_changed = status.valid && logic_.level() != last_logged_level;
        const bool log_due = !has_logged ||
                             static_cast<uint32_t>(now_ms - last_log_ms) >= kLdrLogIntervalMs;
        if (log_due || any_action || level_changed) {
            ESP_LOGI(kTag,
                     "LDR raw=%u filtered=%u state=%s soft_sleep=%d actions(startle=%d yawn=%d "
                     "sleepy=%d asleep=%d sleep=%d wake=%d)",
                     static_cast<unsigned>(status.raw),
                     static_cast<unsigned>(status.filtered),
                     LevelName(logic_.level()),
                     status.soft_sleep ? 1 : 0,
                     actions.startle ? 1 : 0,
                     actions.yawn ? 1 : 0,
                     actions.sleepy ? 1 : 0,
                     actions.fall_asleep ? 1 : 0,
                     actions.enter_soft_sleep ? 1 : 0,
                     actions.wake ? 1 : 0);
            last_log_ms = now_ms;
            has_logged = true;
            last_logged_level = logic_.level();
        }

        if (any_action) {
            ApplyActions(actions, now_ms);
        }

        vTaskDelayUntil(&last_wake,
                        static_cast<TickType_t>(pdMS_TO_TICKS(kLdrSampleIntervalMs)));
    }
}

}  // namespace buno
