#include "emotion_map.h"

#include <cstring>

#include "protocol_gen.h"

namespace buno {

namespace {

struct EmotionEntry {
    const char* name;
    uint8_t base;
    uint8_t intensity;
};

// Primary table: the 21 XiaoZhi emotion names documented in
// Plans/Buno_Coding_Plan.md §5.4 ("XiaoZhi emotion -> Buno base").
constexpr EmotionEntry kPrimaryTable[] = {
    {"neutral", BUNO_EXPR_BASE_NEUTRAL, 2},
    {"happy", BUNO_EXPR_BASE_HAPPY, 2},
    {"laughing", BUNO_EXPR_BASE_LAUGHING, 2},
    {"funny", BUNO_EXPR_BASE_MISCHIEVOUS, 2},
    {"sad", BUNO_EXPR_BASE_SAD, 2},
    {"angry", BUNO_EXPR_BASE_ANGRY, 2},
    {"crying", BUNO_EXPR_BASE_CRYING, 2},
    {"loving", BUNO_EXPR_BASE_LOVE, 2},
    {"sleepy", BUNO_EXPR_BASE_SLEEPY, 2},
    {"delicious", BUNO_EXPR_BASE_JOY, 1},
    {"kissy", BUNO_EXPR_BASE_LOVE, 1},
    {"silly", BUNO_EXPR_BASE_MISCHIEVOUS, 2},
    {"embarrassed", BUNO_EXPR_BASE_EMBARRASSED, 2},
    {"surprised", BUNO_EXPR_BASE_SURPRISED, 2},
    {"shocked", BUNO_EXPR_BASE_SHOCKED, 2},
    {"thinking", BUNO_EXPR_BASE_THINKING, 2},
    {"winking", BUNO_EXPR_BASE_WINK, 2},
    {"cool", BUNO_EXPR_BASE_SMUG, 2},
    {"relaxed", BUNO_EXPR_BASE_JOY, 1},
    {"confident", BUNO_EXPR_BASE_PROUD, 2},
    {"confused", BUNO_EXPR_BASE_CONFUSED, 2},
};

// Extra XiaoZhi/UI names that are not in the emotion table above but can be
// emitted by the upstream firmware (fallback, alerts, network activity).
constexpr EmotionEntry kExtraTable[] = {
    {"robot_2", BUNO_EXPR_BASE_NEUTRAL, 2},
    {"warning", BUNO_EXPR_BASE_ALERT, 2},
    {"cancel", BUNO_EXPR_BASE_ALERT, 2},
    {"cloud_off", BUNO_EXPR_BASE_ALERT, 2},
    {"link", BUNO_EXPR_BASE_ALERT, 2},
    {"link_off", BUNO_EXPR_BASE_ALERT, 2},
    {"download", BUNO_EXPR_BASE_THINKING, 2},
    {"cloud_download", BUNO_EXPR_BASE_THINKING, 2},
    {"loading", BUNO_EXPR_BASE_THINKING, 2},
    {"offline", BUNO_EXPR_BASE_OFFLINE, 2},
};

}  // namespace

bool MapXiaoZhiEmotion(const char* emotion, ExpressionMapping* out) {
    if (emotion == nullptr || out == nullptr || emotion[0] == '\0') {
        return false;
    }
    for (const auto& entry : kPrimaryTable) {
        if (std::strcmp(emotion, entry.name) == 0) {
            out->base = entry.base;
            out->intensity = entry.intensity;
            out->modifier = BUNO_EXPR_MODIFIER_NONE;
            return true;
        }
    }
    for (const auto& entry : kExtraTable) {
        if (std::strcmp(emotion, entry.name) == 0) {
            out->base = entry.base;
            out->intensity = entry.intensity;
            out->modifier = BUNO_EXPR_MODIFIER_NONE;
            return true;
        }
    }
    return false;
}

}  // namespace buno
