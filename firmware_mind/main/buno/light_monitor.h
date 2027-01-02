#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>

#include <esp_adc/adc_oneshot.h>

#include "light_logic.h"

namespace buno {

/* ESP-A runtime owner of the bare LDR on GPIO10 (ADC1_CH9), light reactions,
 * prolonged-dark sleep, idle soft sleep, and wake reset hooks. */
class LightMonitor {
public:
    struct Status {
        bool valid = false;
        uint16_t raw = 0;
        uint16_t filtered = 0;
        bool dark = false;
        bool soft_sleep = false;
        uint8_t sleep_reason = 0;
    };

    static LightMonitor& GetInstance() {
        static LightMonitor instance;
        return instance;
    }

    LightMonitor(const LightMonitor&) = delete;
    LightMonitor& operator=(const LightMonitor&) = delete;

    void Start();
    /* Thread-safe, non-blocking: call from touch/wake/speech/event hooks. */
    void NotifyActivity();
    Status GetStatus() const;

private:
    LightMonitor() = default;

    void RunTask();
    uint16_t ReadRaw() const;
    void ApplyActions(const LightActions& actions, uint32_t now_ms);
    void RestoreAutoExpressionIfCurrent();
    void RememberAutoExpression(uint8_t base, uint32_t now_ms, uint32_t restore_ms);

    std::atomic<bool> started_{false};
    std::atomic<bool> activity_pending_{false};
    mutable std::mutex status_mutex_;
    Status status_{};

    LightLogic logic_;
    adc_oneshot_unit_handle_t adc_ = nullptr;
    bool adc_ready_ = false;

    bool has_auto_expr_ = false;
    uint8_t auto_expr_base_ = 0;
    bool restore_pending_ = false;
    uint32_t restore_at_ms_ = 0;
};

}  // namespace buno
