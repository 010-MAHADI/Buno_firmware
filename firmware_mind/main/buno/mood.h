#pragma once

#include <cstdint>
#include <mutex>

#include "protocol_gen.h"

namespace buno {

struct MoodState {
    uint8_t valence = 50;
    uint8_t arousal = 35;
    uint8_t energy = 75;
    uint8_t social = 35;
    uint8_t curiosity = 40;
};

class MoodEngine {
public:
    static MoodEngine& GetInstance();

    void ObserveExpression(uint8_t base, uint32_t now_ms);
    void ObserveTouch(uint8_t kind, uint32_t now_ms);
    void ObserveMotion(uint8_t kind, uint32_t now_ms);
    void ObserveSpeech(bool speaking, uint32_t now_ms);
    void Tick(uint32_t now_ms);
    MoodState Snapshot(uint32_t now_ms);
    uint16_t SelectClipId(uint8_t base, uint32_t now_ms);

private:
    void DecayLocked(uint32_t now_ms);
    uint32_t NextRandomLocked(uint32_t salt);

    std::mutex mutex_;
    MoodState state_{};
    uint32_t last_decay_ms_ = 0;
    uint32_t rng_ = 0x42554E4Fu;
    bool clock_started_ = false;
    uint8_t last_variant_[BUNO_EXPR_BASE_COUNT]{};
    uint32_t last_clip_ms_[BUNO_EXPR_BASE_COUNT]{};
    bool has_last_clip_[BUNO_EXPR_BASE_COUNT]{};
};

}  // namespace buno
