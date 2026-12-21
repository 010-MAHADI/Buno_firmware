#pragma once

#include "doa_logic.h"
#include "codecs/no_audio_codec.h"

#include <mutex>
#include <vector>

namespace buno {

/**
 * @brief Duplex codec with a left mono AFE input, right-mic DOA capture,
 * MAX98357A output, and ESP-B lip-sync level reporting.
 */
class BunoAudioCodec : public NoAudioCodecDuplex {
public:
    BunoAudioCodec(int input_sample_rate, int output_sample_rate, gpio_num_t bclk,
                   gpio_num_t ws, gpio_num_t dout, gpio_num_t din,
                   gpio_num_t right_mic_din);
    ~BunoAudioCodec() override;

    void EnableInput(bool enable) override;
    void OutputData(std::vector<int16_t>& data) override;

protected:
    int Read(int16_t* dest, int samples) override;

private:
    void InitializeRightMic(gpio_num_t bclk, gpio_num_t ws, gpio_num_t din,
                            int sample_rate);

    i2s_chan_handle_t right_rx_handle_ = nullptr;
    std::vector<int32_t> right_raw_;
    std::vector<int16_t> right_pcm_;
    DirectionTracker direction_tracker_;
    std::mutex right_enable_mutex_;
    bool right_input_enabled_ = false;
    bool right_read_failed_ = false;
    bool right_size_mismatch_logged_ = false;
};

}  // namespace buno
