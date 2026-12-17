#pragma once

#include "codecs/no_audio_codec.h"

namespace buno {

/**
 * @brief I2S duplex codec (INMP441 + MAX98357A) that computes a 0..100 PCM
 * level for the ESP-B lip-sync stream on every output frame.
 */
class BunoAudioCodec : public NoAudioCodecDuplex {
public:
    using NoAudioCodecDuplex::NoAudioCodecDuplex;

    void OutputData(std::vector<int16_t>& data) override;
};

}  // namespace buno
