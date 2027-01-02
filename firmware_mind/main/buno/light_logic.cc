#include "light_logic.h"

namespace buno {

namespace {
constexpr uint16_t kLdrMaxRaw = 4095u;

bool Elapsed(uint32_t now_ms, uint32_t since_ms, uint32_t duration_ms) {
    return static_cast<int32_t>(now_ms - since_ms) >= static_cast<int32_t>(duration_ms);
}
}  // namespace

void LdrFilter::Reset() {
    for (uint8_t i = 0; i < kLdrFilterSamples; ++i) {
        samples[i] = 0;
    }
    count = 0;
    index = 0;
    sum = 0;
}

uint16_t LdrFilter::Add(uint16_t raw) {
    if (raw > kLdrMaxRaw) {
        raw = kLdrMaxRaw;
    }
    if (count < kLdrFilterSamples) {
        samples[index] = raw;
        sum += raw;
        count++;
    } else {
        sum -= samples[index];
        samples[index] = raw;
        sum += raw;
    }
    index = static_cast<uint8_t>((index + 1u) % kLdrFilterSamples);
    return Average();
}

uint16_t LdrFilter::Average() const {
    if (count == 0) {
        return 0;
    }
    return static_cast<uint16_t>((sum + (count / 2u)) / count);
}

void LightLogic::EnterSoftSleep(SoftSleepReason reason, LightActions* out) {
    if (soft_sleep_) {
        return;
    }
    soft_sleep_ = true;
    sleep_reason_ = reason;
    if (out != nullptr) {
        out->enter_soft_sleep = true;
        out->sleep_reason = reason;
    }
}

void LightLogic::UpdateTimers(uint32_t now_ms, LightActions* out) {
    if (soft_sleep_) {
        return;
    }

    if (Elapsed(now_ms, last_activity_ms_, kIdleSleepTimeoutMs)) {
        EnterSoftSleep(SoftSleepReason::kIdle, out);
        return;
    }

    if (!level_known_ || level_ != LightLevel::kDark) {
        return;
    }

    if (!yawn_done_ && Elapsed(now_ms, dark_since_ms_, kDarkYawnMs)) {
        yawn_done_ = true;
        if (out != nullptr) {
            out->yawn = true;
        }
    }
    if (yawn_done_ && !sleepy_done_ &&
        Elapsed(now_ms, dark_since_ms_, kDarkYawnMs + kDarkSleepySettleMs)) {
        sleepy_done_ = true;
        if (out != nullptr) {
            out->sleepy = true;
        }
    }
    if (!asleep_done_ && Elapsed(now_ms, dark_since_ms_, kDarkSleepMs)) {
        asleep_done_ = true;
        asleep_started_ = true;
        asleep_start_ms_ = now_ms;
        if (out != nullptr) {
            out->fall_asleep = true;
        }
    }
    if (asleep_done_ && asleep_started_ &&
        Elapsed(now_ms, asleep_start_ms_, kDarkSleepEnterDelayMs)) {
        EnterSoftSleep(SoftSleepReason::kDarkness, out);
    }
}

void LightLogic::FeedSample(uint32_t now_ms, uint16_t raw, LightActions* out) {
    if (out != nullptr) {
        *out = LightActions{};
    }
    last_raw_ = raw > kLdrMaxRaw ? kLdrMaxRaw : raw;
    const uint16_t filtered = filter_.Add(last_raw_);

    if (!level_known_) {
        level_ = (filtered <= kLdrDarkThresholdRaw) ? LightLevel::kDark : LightLevel::kBright;
        level_known_ = true;
        last_activity_ms_ = now_ms;
        if (level_ == LightLevel::kDark) {
            dark_since_ms_ = now_ms;
        }
        UpdateTimers(now_ms, out);
        return;
    }

    const LightLevel before = level_;
    if (level_ == LightLevel::kDark && filtered >= kLdrBrightThresholdRaw) {
        level_ = LightLevel::kBright;
    } else if (level_ == LightLevel::kBright && filtered <= kLdrDarkThresholdRaw) {
        level_ = LightLevel::kDark;
    }

    if (level_ != before) {
        if (soft_sleep_) {
            soft_sleep_ = false;
            sleep_reason_ = SoftSleepReason::kNone;
            if (out != nullptr) {
                out->wake = true;
            }
        }
        last_activity_ms_ = now_ms;
        dark_since_ms_ = now_ms;
        yawn_done_ = false;
        sleepy_done_ = false;
        asleep_done_ = false;
        asleep_started_ = false;
        if (!startle_seen_ || Elapsed(now_ms, last_startle_ms_, kLightStartleCooldownMs)) {
            startle_seen_ = true;
            last_startle_ms_ = now_ms;
            if (out != nullptr) {
                out->startle = true;
            }
        }
    }

    UpdateTimers(now_ms, out);
}

void LightLogic::NotifyActivity(uint32_t now_ms, LightActions* out) {
    if (out != nullptr) {
        *out = LightActions{};
    }
    if (soft_sleep_) {
        soft_sleep_ = false;
        sleep_reason_ = SoftSleepReason::kNone;
        if (out != nullptr) {
            out->wake = true;
        }
    }
    last_activity_ms_ = now_ms;
    if (level_known_ && level_ == LightLevel::kDark) {
        dark_since_ms_ = now_ms;
        yawn_done_ = false;
        sleepy_done_ = false;
        asleep_done_ = false;
        asleep_started_ = false;
    }
}

}  // namespace buno
