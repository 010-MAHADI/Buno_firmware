#include "mood.h"

namespace buno {
namespace {

uint8_t ClampMood(int value) {
    if (value < 0) return 0;
    if (value > 100) return 100;
    return static_cast<uint8_t>(value);
}

uint8_t Approach(uint8_t value, uint8_t target, uint32_t steps) {
    if (value < target) {
        const uint32_t next = static_cast<uint32_t>(value) + steps;
        return static_cast<uint8_t>(next > target ? target : next);
    }
    if (value > target) {
        return static_cast<uint8_t>(steps >= value - target ? target : value - steps);
    }
    return value;
}

}  // namespace

MoodEngine& MoodEngine::GetInstance() {
    static MoodEngine instance;
    return instance;
}

void MoodEngine::DecayLocked(uint32_t now_ms) {
    if (!clock_started_) {
        last_decay_ms_ = now_ms;
        clock_started_ = true;
        return;
    }
    const uint32_t elapsed = now_ms - last_decay_ms_;
    const uint32_t steps = elapsed / 10000u;
    if (steps == 0u) {
        return;
    }
    last_decay_ms_ += steps * 10000u;
    state_.valence = Approach(state_.valence, 50, steps / 3u);
    state_.arousal = Approach(state_.arousal, 30, steps / 2u);
    state_.energy = Approach(state_.energy, 75, steps / 4u);
    state_.social = Approach(state_.social, 35, steps / 4u);
    state_.curiosity = Approach(state_.curiosity, 40, steps / 3u);
}

uint32_t MoodEngine::NextRandomLocked(uint32_t salt) {
    rng_ ^= salt + 0x9E3779B9u + (rng_ << 6) + (rng_ >> 2);
    rng_ = rng_ * 1664525u + 1013904223u;
    return rng_;
}

void MoodEngine::ObserveExpression(uint8_t base, uint32_t now_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    DecayLocked(now_ms);
    switch (base) {
        case BUNO_EXPR_BASE_HAPPY:
        case BUNO_EXPR_BASE_JOY:
        case BUNO_EXPR_BASE_LAUGHING:
        case BUNO_EXPR_BASE_LOVE:
        case BUNO_EXPR_BASE_EXCITED:
        case BUNO_EXPR_BASE_PROUD:
            state_.valence = ClampMood(state_.valence + 8);
            state_.arousal = ClampMood(state_.arousal + 6);
            state_.social = ClampMood(state_.social + 2);
            break;
        case BUNO_EXPR_BASE_SAD:
        case BUNO_EXPR_BASE_CRYING:
        case BUNO_EXPR_BASE_DISAPPOINTED:
        case BUNO_EXPR_BASE_WORRIED:
            state_.valence = ClampMood(state_.valence - 10);
            state_.arousal = ClampMood(state_.arousal + 4);
            break;
        case BUNO_EXPR_BASE_ANGRY:
        case BUNO_EXPR_BASE_ANNOYED:
        case BUNO_EXPR_BASE_SCARED:
        case BUNO_EXPR_BASE_SHOCKED:
            state_.valence = ClampMood(state_.valence - 6);
            state_.arousal = ClampMood(state_.arousal + 12);
            break;
        case BUNO_EXPR_BASE_CURIOUS:
        case BUNO_EXPR_BASE_THINKING:
        case BUNO_EXPR_BASE_SUSPICIOUS:
            state_.curiosity = ClampMood(state_.curiosity + 9);
            state_.arousal = ClampMood(state_.arousal + 3);
            break;
        case BUNO_EXPR_BASE_SLEEPY:
        case BUNO_EXPR_BASE_ASLEEP:
        case BUNO_EXPR_BASE_YAWN:
            state_.energy = ClampMood(state_.energy - 8);
            state_.arousal = ClampMood(state_.arousal - 6);
            break;
        default:
            break;
    }
}

void MoodEngine::ObserveTouch(uint8_t kind, uint32_t now_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    DecayLocked(now_ms);
    if (kind == BUNO_TOUCH_KIND_TAP) {
        state_.valence = ClampMood(state_.valence + 6);
        state_.arousal = ClampMood(state_.arousal + 4);
        state_.social = ClampMood(state_.social + 12);
        state_.curiosity = ClampMood(state_.curiosity + 3);
    } else if (kind == BUNO_TOUCH_KIND_LONG || kind == BUNO_TOUCH_KIND_STROKE) {
        state_.valence = ClampMood(state_.valence + 10);
        state_.arousal = ClampMood(state_.arousal + 5);
        state_.social = ClampMood(state_.social + 18);
    }
}

void MoodEngine::ObserveMotion(uint8_t kind, uint32_t now_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    DecayLocked(now_ms);
    if (kind == BUNO_MOTION_EVENT_SHAKE || kind == BUNO_MOTION_EVENT_FREE_FALL) {
        state_.valence = ClampMood(state_.valence - 8);
        state_.arousal = ClampMood(state_.arousal + 14);
        state_.energy = ClampMood(state_.energy - 3);
    } else if (kind == BUNO_MOTION_EVENT_LIFTED) {
        state_.curiosity = ClampMood(state_.curiosity + 8);
        state_.arousal = ClampMood(state_.arousal + 4);
    } else if (kind == BUNO_MOTION_EVENT_SET_DOWN) {
        state_.valence = ClampMood(state_.valence + 3);
        state_.arousal = ClampMood(state_.arousal - 4);
    } else if (kind == BUNO_MOTION_EVENT_UPSIDE_DOWN) {
        state_.valence = ClampMood(state_.valence - 6);
        state_.arousal = ClampMood(state_.arousal + 8);
    }
}

void MoodEngine::ObserveSpeech(bool speaking, uint32_t now_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    DecayLocked(now_ms);
    if (speaking) {
        state_.social = ClampMood(state_.social + 2);
        state_.energy = ClampMood(state_.energy - 1);
    } else {
        state_.energy = ClampMood(state_.energy + 1);
    }
}

void MoodEngine::Tick(uint32_t now_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    DecayLocked(now_ms);
}

MoodState MoodEngine::Snapshot(uint32_t now_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    DecayLocked(now_ms);
    return state_;
}

uint16_t MoodEngine::SelectClipId(uint8_t base, uint32_t now_ms) {
    if (base >= BUNO_EXPR_BASE_COUNT) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    DecayLocked(now_ms);

    uint8_t variant = 2;  // REACT
    if (state_.energy < 24u || (state_.valence < 35u && state_.social < 20u)) {
        variant = 4;  // SETTLE
    } else if (state_.arousal > 74u) {
        variant = 3;  // EMPHASIS
    } else {
        const uint32_t roll = NextRandomLocked(now_ms ^ base) % 100u;
        const uint32_t emphasis_weight = 25u + state_.arousal / 3u + state_.curiosity / 5u;
        variant = roll < emphasis_weight ? 3u : 2u;
    }

    if (has_last_clip_[base] && last_variant_[base] == variant &&
        static_cast<uint32_t>(now_ms - last_clip_ms_[base]) < 2500u) {
        variant = variant == 2u ? 3u : 2u;
    }
    last_variant_[base] = variant;
    last_clip_ms_[base] = now_ms;
    has_last_clip_[base] = true;
    return static_cast<uint16_t>(base * 4u + variant);
}

}  // namespace buno
