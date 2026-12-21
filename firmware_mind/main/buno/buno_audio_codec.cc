#include "buno_audio_codec.h"

#include <algorithm>
#include <cstdint>

#include <driver/i2s_std.h>
#include <esp_err.h>
#include <esp_log.h>

#include "link.h"

namespace buno {

namespace {
constexpr char kTag[] = "BunoAudioCodec";
constexpr uint32_t kRightReadTimeoutMs = 200;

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

BunoAudioCodec::BunoAudioCodec(int input_sample_rate, int output_sample_rate,
                               gpio_num_t bclk, gpio_num_t ws, gpio_num_t dout,
                               gpio_num_t din, gpio_num_t right_mic_din)
    : NoAudioCodecDuplex(input_sample_rate, output_sample_rate, bclk, ws, dout, din) {
    InitializeRightMic(bclk, ws, right_mic_din, output_sample_rate);
}

BunoAudioCodec::~BunoAudioCodec() {
    if (right_rx_handle_ != nullptr) {
        std::lock_guard<std::mutex> lock(right_enable_mutex_);
        if (right_input_enabled_) {
            ESP_ERROR_CHECK(i2s_channel_disable(right_rx_handle_));
        }
        ESP_ERROR_CHECK(i2s_del_channel(right_rx_handle_));
    }
}

void BunoAudioCodec::InitializeRightMic(gpio_num_t bclk, gpio_num_t ws,
                                        gpio_num_t din, int sample_rate) {
    i2s_chan_config_t chan_cfg = {
        .id = XIAOZHI_I2S_PORT(1),
        .role = I2S_ROLE_SLAVE,
        .dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM,
        .dma_frame_num = AUDIO_CODEC_DMA_FRAME_NUM,
        .auto_clear_after_cb = true,
        .auto_clear_before_cb = false,
        .intr_priority = 0,
    };
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, nullptr, &right_rx_handle_));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(static_cast<uint32_t>(sample_rate)),
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = I2S_STD_SLOT_LEFT,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
#if SOC_I2S_HW_VERSION_2
            .left_align = true,
            .big_endian = false,
            .bit_order_lsb = false,
#endif
        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = bclk,
            .ws = ws,
            .dout = I2S_GPIO_UNUSED,
            .din = din,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(right_rx_handle_, &std_cfg));
    ESP_LOGI(kTag, "I2S1 right-mic slave RX initialized");
}

void BunoAudioCodec::EnableInput(bool enable) {
    std::lock_guard<std::mutex> lock(right_enable_mutex_);
    if (enable == right_input_enabled_) {
        return;
    }
    if (enable) {
        ESP_ERROR_CHECK(i2s_channel_enable(right_rx_handle_));
        NoAudioCodec::EnableInput(true);
    } else {
        NoAudioCodec::EnableInput(false);
        ESP_ERROR_CHECK(i2s_channel_disable(right_rx_handle_));
    }
    right_input_enabled_ = enable;
}

int BunoAudioCodec::Read(int16_t* dest, int samples) {
    if (dest == nullptr || samples <= 0) {
        return 0;
    }

    right_raw_.resize(static_cast<size_t>(samples));
    size_t right_bytes_read = 0;
    const esp_err_t right_err = i2s_channel_read(
        right_rx_handle_, right_raw_.data(), right_raw_.size() * sizeof(int32_t),
        &right_bytes_read, kRightReadTimeoutMs);

    const int left_samples = NoAudioCodec::Read(dest, samples);
    if (left_samples <= 0) {
        Direction ignored = Direction::kUnknown;
        direction_tracker_.Update(Direction::kUnknown, &ignored);
        return 0;
    }

    if (right_err != ESP_OK) {
        if (!right_read_failed_) {
            ESP_LOGW(kTag, "I2S1 right-mic read failed: %s", esp_err_to_name(right_err));
            right_read_failed_ = true;
        }
        Direction ignored = Direction::kUnknown;
        direction_tracker_.Update(Direction::kUnknown, &ignored);
        return left_samples;
    }
    if (right_read_failed_) {
        ESP_LOGI(kTag, "I2S1 right-mic capture recovered");
        right_read_failed_ = false;
    }

    const size_t right_samples = right_bytes_read / sizeof(int32_t);
    right_pcm_.resize(right_samples);
    for (size_t i = 0; i < right_samples; ++i) {
        const int32_t value = right_raw_[i] >> 12;
        right_pcm_[i] = static_cast<int16_t>(
            (value > INT16_MAX) ? INT16_MAX
                                : (value < -INT16_MAX) ? -INT16_MAX
                                                       : value);
    }

    const size_t paired_samples =
        std::min(static_cast<size_t>(left_samples), right_samples);
    if (paired_samples != static_cast<size_t>(left_samples) &&
        !right_size_mismatch_logged_) {
        ESP_LOGW(kTag, "I2S mic block sizes differ: left=%d right=%u",
                 left_samples, static_cast<unsigned>(right_samples));
        right_size_mismatch_logged_ = true;
    }
    if (paired_samples == 0) {
        Direction ignored = Direction::kUnknown;
        direction_tracker_.Update(Direction::kUnknown, &ignored);
        return left_samples;
    }

    const DirectionEstimate estimate =
        EstimateDirection(dest, right_pcm_.data(), paired_samples);
    Direction changed_direction = Direction::kUnknown;
    if (direction_tracker_.Update(estimate.direction, &changed_direction)) {
        const int8_t gaze_x = GazeXForDirection(changed_direction);
        ESP_LOGI(kTag, "DOA direction=%d lag=%d confidence=%.2f",
                 static_cast<int>(changed_direction), estimate.delay_samples,
                 static_cast<double>(estimate.confidence));
        Link::GetInstance().SetGaze(gaze_x, 0);
    }
    return left_samples;
}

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
