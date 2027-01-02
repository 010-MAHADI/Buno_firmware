#include "link_display.h"

#include <cstring>

#include <esp_log.h>
#include <esp_timer.h>

#include "assets/lang_config.h"
#include "emotion_map.h"
#include "light_monitor.h"
#include "link.h"
#include "mood.h"
#include "protocol_gen.h"

namespace buno {

namespace {
constexpr const char* kTag = "buno_link_display";

uint32_t UptimeMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000LL);
}
}  // namespace

bool LinkDisplay::Lock(int timeout_ms) {
    (void)timeout_ms;
    return true;
}

void LinkDisplay::Unlock() {}

void LinkDisplay::ApplyExpression() {
    uint8_t modifier = (mode_ == UiMode::kSpeaking) ? BUNO_EXPR_MODIFIER_TALKING
                                                    : BUNO_EXPR_MODIFIER_NONE;
    Link::GetInstance().SetExpression(base_, intensity_, modifier, 0);
}

void LinkDisplay::SetStatus(const char* status) {
    if (status == nullptr) {
        return;
    }
    LightMonitor::GetInstance().NotifyActivity();

    if (std::strcmp(status, Lang::Strings::SPEAKING) == 0) {
        bool was_speaking = (mode_ == UiMode::kSpeaking);
        mode_ = UiMode::kSpeaking;
        if (base_ == BUNO_EXPR_BASE_LISTENING) {
            base_ = BUNO_EXPR_BASE_NEUTRAL;
            intensity_ = 2;
        }
        if (!was_speaking) {
            Link::GetInstance().SetSpeaking(true);
            MoodEngine::GetInstance().ObserveSpeech(true, UptimeMs());
        }
        ApplyExpression();
        return;
    }

    // Any non-speaking status ends the talking state.
    if (mode_ == UiMode::kSpeaking) {
        Link::GetInstance().SetSpeaking(false);
        MoodEngine::GetInstance().ObserveSpeech(false, UptimeMs());
    }

    if (std::strcmp(status, Lang::Strings::LISTENING) == 0) {
        mode_ = UiMode::kListening;
        base_ = BUNO_EXPR_BASE_LISTENING;
        intensity_ = 2;
        has_emotion_ = false;
        ApplyExpression();
    } else if (std::strcmp(status, Lang::Strings::CONNECTING) == 0) {
        mode_ = UiMode::kConnecting;
        base_ = BUNO_EXPR_BASE_THINKING;
        intensity_ = 2;
        has_emotion_ = false;
        ApplyExpression();
    } else if (std::strcmp(status, Lang::Strings::STANDBY) == 0) {
        mode_ = UiMode::kIdle;
        base_ = BUNO_EXPR_BASE_NEUTRAL;
        intensity_ = 2;
        has_emotion_ = false;
        ApplyExpression();
    } else {
        ESP_LOGI(kTag, "Status: %s", status);
    }
}

void LinkDisplay::ShowNotification(const char* notification, int duration_ms) {
    (void)duration_ms;
    if (notification != nullptr) {
        ESP_LOGI(kTag, "Notification: %s", notification);
    }
}

bool LinkDisplay::SetEmotion(const char* emotion) {
    if (emotion == nullptr) {
        return false;
    }
    ExpressionMapping mapped;
    if (!MapXiaoZhiEmotion(emotion, &mapped)) {
        ESP_LOGW(kTag, "Unknown XiaoZhi emotion: %s", emotion);
        return false;
    }

    // Application::HandleStateChangedEvent calls SetStatus(...) followed by
    // SetEmotion("neutral") for idle/connecting/listening states. Keep the
    // device-state face for those neutral placeholders.
    if (mapped.base == BUNO_EXPR_BASE_NEUTRAL &&
        (mode_ == UiMode::kListening || mode_ == UiMode::kConnecting)) {
        return true;
    }

    LightMonitor::GetInstance().NotifyActivity();
    has_emotion_ = true;
    base_ = mapped.base;
    intensity_ = mapped.intensity;
    ApplyExpression();
    return true;
}

void LinkDisplay::SetChatMessage(const char* role, const char* content) {
    if (role != nullptr && content != nullptr) {
        ESP_LOGD(kTag, "Chat [%s]: %s", role, content);
    }
}

void LinkDisplay::ClearChatMessages() {}

void LinkDisplay::SetPowerSaveMode(bool on) {
    Link::GetInstance().SetBrightness(on ? 10 : 80);
}

}  // namespace buno
