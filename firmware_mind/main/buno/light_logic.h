#pragma once

#include <cstdint>

namespace buno {

/* ===== LDR / light / idle / soft-sleep tuning constants =====
 * All room-dependent thresholds and timers live here. Recalibrate the bare
 * LDR on ESP-A GPIO10 (ADC1_CH9: 3.3V -> LDR -> node -> 10k -> GND, so more
 * light = higher raw ADC value) by editing only these constants.
 */
constexpr uint32_t kLdrSampleIntervalMs = 100u;
constexpr uint8_t kLdrOversampleCount = 4u;
constexpr uint8_t kLdrFilterSamples = 8u;
/* Filtered raw <= dark threshold enters dark; >= bright threshold leaves it
 * (hysteresis). 12-bit ADC range is 0..4095. */
constexpr uint16_t kLdrDarkThresholdRaw = 600u;
constexpr uint16_t kLdrBrightThresholdRaw = 1200u;
constexpr uint32_t kLdrLogIntervalMs = 1000u;

/* Throwable light/dark change reaction: scared/startled face + sound + limb
 * twitch, with cooldown so shadows do not retrigger. */
constexpr uint32_t kLightStartleCooldownMs = 15000u;
constexpr uint32_t kStartleRestoreMs = 1800u;

/* Prolonged darkness: yawn + sleepy slow blink around 3 min, gradual sleep
 * (asleep face/clip, then display/sensors off) around 5 min. */
constexpr uint32_t kDarkYawnMs = 3u * 60u * 1000u;
constexpr uint32_t kDarkSleepySettleMs = 3500u;
constexpr uint32_t kDarkSleepMs = 5u * 60u * 1000u;
constexpr uint32_t kDarkSleepEnterDelayMs = 2500u;

/* No talk/activity: soft sleep (display off + some sensors off) after
 * 12 minutes (inside the requested 10-15 minute window). */
constexpr uint32_t kIdleSleepTimeoutMs = 12u * 60u * 1000u;

struct LdrFilter {
    uint16_t samples[kLdrFilterSamples]{};
    uint8_t count = 0;
    uint8_t index = 0;
    uint32_t sum = 0;

    void Reset();
    /* Push one 0..4095 raw sample and return the rounded window average. */
    uint16_t Add(uint16_t raw);
    uint16_t Average() const;
};

enum class LightLevel : uint8_t {
    kUnknown = 0,
    kDark = 1,
    kBright = 2,
};

enum class SoftSleepReason : uint8_t {
    kNone = 0,
    kDarkness = 1,
    kIdle = 2,
};

/* Actions emitted by one logic step; the host glue maps these to UART frames. */
struct LightActions {
    bool startle = false;
    bool yawn = false;
    bool sleepy = false;
    bool fall_asleep = false;
    bool enter_soft_sleep = false;
    SoftSleepReason sleep_reason = SoftSleepReason::kNone;
    bool wake = false;
};

/* Pure light/idle/soft-sleep decision state machine (host-testable, no IDF). */
class LightLogic {
public:
    void FeedSample(uint32_t now_ms, uint16_t raw, LightActions* out);
    /* Talking, touch, wake word, speech, motion/edge/obstacle reset timers
     * and wake from soft sleep. */
    void NotifyActivity(uint32_t now_ms, LightActions* out);

    LightLevel level() const { return level_; }
    bool LevelKnown() const { return level_known_; }
    bool IsDark() const { return level_known_ && level_ == LightLevel::kDark; }
    bool IsSoftSleep() const { return soft_sleep_; }
    SoftSleepReason sleep_reason() const { return sleep_reason_; }
    uint16_t last_raw() const { return last_raw_; }
    uint16_t filtered_raw() const { return filter_.Average(); }

private:
    void UpdateTimers(uint32_t now_ms, LightActions* out);
    void EnterSoftSleep(SoftSleepReason reason, LightActions* out);

    LdrFilter filter_;
    uint16_t last_raw_ = 0;
    LightLevel level_ = LightLevel::kUnknown;
    bool level_known_ = false;

    uint32_t last_activity_ms_ = 0;
    uint32_t dark_since_ms_ = 0;
    bool yawn_done_ = false;
    bool sleepy_done_ = false;
    bool asleep_done_ = false;
    bool asleep_started_ = false;
    uint32_t asleep_start_ms_ = 0;

    bool startle_seen_ = false;
    uint32_t last_startle_ms_ = 0;

    bool soft_sleep_ = false;
    SoftSleepReason sleep_reason_ = SoftSleepReason::kNone;
};

}  // namespace buno
