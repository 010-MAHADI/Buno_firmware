#pragma once

#include <cstdint>

#include "protocol_gen.h"

namespace buno {

/* Touch-to-talk gesture policy (pure helpers are host-testable).
 *
 * Only a TAP toggles chat. LONG and STROKE are petting/reflex gestures and
 * must not open/close the audio channel. A short debounce ignores repeated
 * TAP events from a multi-tap stroke. */
constexpr uint32_t kTouchTalkDebounceMs = 350;

inline bool TouchKindTriggersTalk(uint8_t kind) {
    return kind == BUNO_TOUCH_KIND_TAP;
}

inline bool TouchTalkDebounceAllows(uint32_t now_ms, uint32_t last_ms, bool has_last,
                                    uint32_t debounce_ms = kTouchTalkDebounceMs) {
    return !has_last || static_cast<uint32_t>(now_ms - last_ms) >= debounce_ms;
}

class TouchTalk {
public:
    static TouchTalk& GetInstance() {
        static TouchTalk instance;
        return instance;
    }

    TouchTalk(const TouchTalk&) = delete;
    TouchTalk& operator=(const TouchTalk&) = delete;

    /* Called from the Link RX task on EVT_TOUCH; never blocks the RX loop.
     * Application::ToggleChatState only sets an event-group bit. */
    void OnTouchEvent(uint8_t kind);

private:
    TouchTalk() = default;

    uint32_t last_toggle_ms_ = 0;
    bool has_last_toggle_ = false;
};

}  // namespace buno
