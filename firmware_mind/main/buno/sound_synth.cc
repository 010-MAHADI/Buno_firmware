#include "sound_synth.h"

#include <cmath>
#include <cstdint>

#include "protocol_gen.h"

namespace buno {
namespace {

enum class Shape : uint8_t {
    kChirp,
    kPulse,
    kGiggle,
    kWail,
    kGrowl,
    kBounce,
    kWobble,
    kStatic,
};

struct SoundProfile {
    uint16_t duration_ms;
    uint16_t start_hz;
    uint16_t end_hz;
    uint8_t pulse_hz;
    Shape shape;
};

constexpr SoundProfile kProfiles[BUNO_SOUND_ID_COUNT] = {
    {150, 700, 1040, 0, Shape::kChirp},    // HAPPY_CHIRP
    {270, 190, 250, 0, Shape::kGrowl},     // PURR_LOVE
    {170, 430, 250, 0, Shape::kWail},      // PUT_ME_DOWN
    {130, 1120, 470, 0, Shape::kChirp},    // STARTLED
    {200, 320, 235, 0, Shape::kGrowl},     // ANNOYED
    {240, 560, 390, 0, Shape::kWail},      // RELIEVED
    {145, 540, 760, 0, Shape::kChirp},     // CURIOUS
    {180, 640, 980, 0, Shape::kChirp},     // GREETING_CHIRP
    {125, 530, 920, 0, Shape::kChirp},     // CURIOUS_UP
    {150, 890, 510, 0, Shape::kWail},      // CURIOUS_DOWN
    {320, 650, 820, 7, Shape::kGiggle},    // GIGGLE
    {380, 420, 230, 0, Shape::kWail},      // YAWN
    {320, 500, 220, 0, Shape::kWail},      // SLEEPY_SIGH
    {170, 390, 780, 0, Shape::kChirp},     // WAKING_CHIRP
    {290, 760, 430, 4, Shape::kWobble},    // DIZZY_WOBBLE
    {240, 300, 240, 3, Shape::kPulse},     // LOW_BATTERY_BEEP
    {280, 170, 230, 3, Shape::kGrowl},     // CHARGING_HUM
    {105, 1180, 920, 8, Shape::kPulse},    // THINKING_TICK
    {120, 470, 1160, 0, Shape::kChirp},    // SURPRISED_POP
    {340, 470, 290, 0, Shape::kWail},      // SAD_TONE
    {250, 175, 130, 0, Shape::kGrowl},     // ANGRY_GROWL
    {120, 800, 1030, 0, Shape::kChirp},    // BASHFUL_PEEP
    {210, 510, 890, 4, Shape::kBounce},    // BOUNCY_BOING
    {300, 155, 225, 0, Shape::kGrowl},     // CONTENT_PURR
    {190, 1000, 1000, 3, Shape::kPulse},   // ALERT_BEEP
    {300, 490, 250, 0, Shape::kWail},      // OFFLINE_TONE
    {220, 1100, 610, 4, Shape::kPulse},    // EDGE_WARN
    {250, 320, 410, 0, Shape::kWail},      // OBSTACLE_HMM
    {270, 380, 720, 5, Shape::kWobble},    // SHAKE_WARN
    {130, 940, 1160, 0, Shape::kChirp},    // LIFTED_PEEP
    {140, 200, 120, 0, Shape::kGrowl},     // SETDOWN_THUD
    {440, 520, 250, 0, Shape::kWail},      // NIGHT_LULLABY
    {225, 1320, 470, 19, Shape::kStatic},  // ELECTRIC_SHOCK
    {440, 760, 350, 2, Shape::kWail},      // CRYING_WAIL
};

const SoundProfile* FindProfile(uint16_t sound_id) {
    if (sound_id == 0 || sound_id > BUNO_SOUND_ID_COUNT) {
        return nullptr;
    }
    return &kProfiles[sound_id - 1u];
}

float ClampUnit(float value) {
    return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

}  // namespace

bool SoundIdIsValid(uint16_t sound_id) {
    return FindProfile(sound_id) != nullptr;
}

uint32_t SoundDurationSamples(uint16_t sound_id, uint32_t sample_rate) {
    const SoundProfile* profile = FindProfile(sound_id);
    if (profile == nullptr || sample_rate == 0) {
        return 0;
    }
    return (sample_rate * profile->duration_ms) / 1000u;
}

bool RenderSoundFrame(
    uint16_t sound_id,
    uint8_t volume,
    uint32_t sample_rate,
    uint32_t sample_offset,
    int16_t* output,
    size_t sample_count
) {
    const SoundProfile* profile = FindProfile(sound_id);
    if (profile == nullptr || sample_rate == 0 || volume > 100 || output == nullptr) {
        return false;
    }

    const uint32_t total_samples = SoundDurationSamples(sound_id, sample_rate);
    const uint32_t edge_samples = (sample_rate * 8u) / 1000u;
    constexpr float kTwoPi = 6.28318530718f;
    for (size_t i = 0; i < sample_count; ++i) {
        const uint64_t absolute_sample = static_cast<uint64_t>(sample_offset) + i;
        if (absolute_sample >= total_samples) {
            output[i] = 0;
            continue;
        }

        const float progress = static_cast<float>(absolute_sample) /
                               static_cast<float>(total_samples);
        const float seconds = static_cast<float>(absolute_sample) /
                              static_cast<float>(sample_rate);
        float frequency = static_cast<float>(profile->start_hz) +
            (static_cast<float>(profile->end_hz) - profile->start_hz) * progress;
        float gate = 1.0f;
        float wave = 0.0f;

        switch (profile->shape) {
            case Shape::kChirp:
                wave = std::sin(kTwoPi * frequency * seconds);
                break;
            case Shape::kPulse: {
                const float cycle = std::fmod(seconds * profile->pulse_hz, 1.0f);
                gate = cycle < 0.62f ? 1.0f : 0.0f;
                wave = std::sin(kTwoPi * frequency * seconds);
                break;
            }
            case Shape::kGiggle: {
                const float cycle = std::fmod(seconds * profile->pulse_hz, 1.0f);
                gate = cycle < 0.68f ? 1.0f : 0.0f;
                frequency += (cycle < 0.34f ? 90.0f : -80.0f) *
                             std::sin(kTwoPi * seconds * 2.2f);
                wave = std::sin(kTwoPi * frequency * seconds);
                break;
            }
            case Shape::kWail:
                frequency += 45.0f * std::sin(kTwoPi * seconds * 3.0f);
                wave = std::sin(kTwoPi * frequency * seconds);
                break;
            case Shape::kGrowl: {
                const float carrier = kTwoPi * frequency * seconds;
                wave = 0.78f * std::sin(carrier) + 0.22f * std::sin(carrier * 2.7f);
                break;
            }
            case Shape::kBounce: {
                const float cycle = std::fmod(seconds * profile->pulse_hz, 1.0f);
                gate = cycle < 0.72f ? 1.0f : 0.0f;
                wave = std::sin(kTwoPi * frequency * seconds);
                break;
            }
            case Shape::kWobble:
                frequency += 120.0f * std::sin(kTwoPi * seconds * profile->pulse_hz);
                wave = std::sin(kTwoPi * frequency * seconds);
                break;
            case Shape::kStatic: {
                const uint32_t noise = static_cast<uint32_t>(absolute_sample) * 1103515245u + 12345u;
                const float crackle = static_cast<float>((noise >> 16) & 0x7FFFu) / 16383.5f - 1.0f;
                const float carrier = std::sin(kTwoPi * frequency * seconds);
                gate = (noise & 3u) == 0u ? 1.0f : 0.55f;
                wave = 0.62f * carrier + 0.38f * crackle;
                break;
            }
        }

        float envelope = 1.0f;
        if (edge_samples != 0u) {
            envelope = ClampUnit(static_cast<float>(absolute_sample) / edge_samples);
            const uint32_t remaining = total_samples - static_cast<uint32_t>(absolute_sample);
            const float release = ClampUnit(static_cast<float>(remaining) / edge_samples);
            if (release < envelope) {
                envelope = release;
            }
        }
        const float scaled = wave * gate * envelope * static_cast<float>(volume) * 70.0f;
        output[i] = static_cast<int16_t>(scaled);
    }
    return true;
}

}  // namespace buno
