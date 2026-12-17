#include "buno_audio_codec.h"

#include <cstdint>

#include "link.h"

namespace buno {

namespace {
uint32_t IntegerSqrt(uint64_t value) {
    uint64_t x = value;
    uint64_t result = 0;
    uint64_t bit = 1ULL << 62;
    while (bit > x) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (x >= result + bit) {
            x -= result + bit;
            result = (result >> 1) + bit;
        } else {
            result >>= 1;
        }
        bit >>= 2;
    }
    return static_cast<uint32_t>(result);
}
}  // namespace

void BunoAudioCodec::OutputData(std::vector<int16_t>& data) {
    if (!data.empty()) {
        uint64_t sum_sq = 0;
        for (int16_t sample : data) {
            int32_t v = sample;
            sum_sq += static_cast<uint64_t>(v * v);
        }
        uint32_t mean_sq = static_cast<uint32_t>(sum_sq / static_cast<uint64_t>(data.size()));
        uint32_t rms = IntegerSqrt(mean_sq);
        uint32_t level = (rms * 100u) / 8000u;
        if (level > 100u) {
            level = 100u;
        }
        Link::GetInstance().OnAudioOutputLevel(static_cast<uint8_t>(level));
    }
    NoAudioCodecDuplex::OutputData(data);
}

}  // namespace buno
