#pragma once

#include "display/display.h"

#include <cstdint>

namespace buno {

/**
 * @brief XiaoZhi Display subclass with no local panel.
 *
 * Maps XiaoZhi emotion/status changes to Buno EXPR_SET/SPEAKING_STATE
 * commands on the UART1 link to ESP-B "Body".
 */
class LinkDisplay : public Display {
public:
    LinkDisplay() = default;
    ~LinkDisplay() override = default;

    void SetStatus(const char* status) override;
    void ShowNotification(const char* notification, int duration_ms = 3000) override;
    bool SetEmotion(const char* emotion) override;
    void SetChatMessage(const char* role, const char* content) override;
    void ClearChatMessages() override;
    void SetPowerSaveMode(bool on) override;

protected:
    bool Lock(int timeout_ms = 0) override;
    void Unlock() override;

private:
    enum class UiMode : uint8_t {
        kIdle,
        kConnecting,
        kListening,
        kSpeaking,
    };

    void ApplyExpression();

    UiMode mode_ = UiMode::kIdle;
    uint8_t base_ = 0;       // BUNO_EXPR_BASE_NEUTRAL
    uint8_t intensity_ = 2;  // 1..3
    bool has_emotion_ = false;
};

}  // namespace buno
