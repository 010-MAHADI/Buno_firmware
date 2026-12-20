#include "touch_talk.h"

#include <esp_log.h>
#include <esp_timer.h>

#include "application.h"

namespace buno {

namespace {
constexpr const char* kTag = "buno_touch_talk";

uint32_t UptimeMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000LL);
}
}  // namespace

void TouchTalk::OnTouchEvent(uint8_t kind) {
    if (!TouchKindTriggersTalk(kind)) {
        ESP_LOGD(kTag, "touch kind=%u is petting; not toggling chat", static_cast<unsigned>(kind));
        return;
    }

    uint32_t now = UptimeMs();
    if (!TouchTalkDebounceAllows(now, last_toggle_ms_, has_last_toggle_)) {
        ESP_LOGD(kTag, "touch TAP debounced (%lu ms)", static_cast<unsigned long>(now - last_toggle_ms_));
        return;
    }
    last_toggle_ms_ = now;
    has_last_toggle_ = true;

    ESP_LOGI(kTag, "touch TAP -> ToggleChatState");
    // Thread-safe: ToggleChatState only sets MAIN_EVENT_TOGGLE_CHAT for the
    // application event loop, so it is safe to call from the Link RX task.
    Application::GetInstance().ToggleChatState();
}

}  // namespace buno
