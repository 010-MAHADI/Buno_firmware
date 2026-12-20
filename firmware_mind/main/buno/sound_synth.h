#pragma once

#include <cstddef>
#include <cstdint>

namespace buno {

bool SoundIdIsValid(uint16_t sound_id);
uint32_t SoundDurationSamples(uint16_t sound_id, uint32_t sample_rate);
bool RenderSoundFrame(
    uint16_t sound_id,
    uint8_t volume,
    uint32_t sample_rate,
    uint32_t sample_offset,
    int16_t* output,
    size_t sample_count
);

}  // namespace buno
