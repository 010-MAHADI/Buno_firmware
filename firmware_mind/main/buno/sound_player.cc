#include "sound_player.h"

#include <array>
#include <memory>
#include <mutex>
#include <vector>

#include <esp_audio_enc.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_opus_enc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include "application.h"
#include "protocols/protocol.h"
#include "protocol_gen.h"
#include "sound_synth.h"

namespace buno {
namespace {

constexpr char kTag[] = "buno_sound";
constexpr uint32_t kSampleRate = 16000;
constexpr int kFrameDurationMs = 20;
constexpr size_t kPcmFrameSamples = kSampleRate * kFrameDurationMs / 1000;
constexpr UBaseType_t kQueueDepth = 4;
/* The Opus encoder needs a deep stack; match upstream's 4096 * 7 encode task stack. */
constexpr size_t kSoundTaskStackBytes = 4096 * 7;

struct SoundRequest {
    uint16_t sound_id;
    uint8_t volume;
};

}  // namespace

SoundPlayer& SoundPlayer::GetInstance() {
    static SoundPlayer instance;
    return instance;
}

bool SoundPlayer::Start() {
    static std::mutex start_mutex;
    std::lock_guard<std::mutex> lock(start_mutex);
    if (started_) {
        return true;
    }

    QueueHandle_t queue = xQueueCreate(kQueueDepth, sizeof(SoundRequest));
    if (queue == nullptr) {
        ESP_LOGE(kTag, "Failed to create sound request queue");
        return false;
    }

    StackType_t* stack = static_cast<StackType_t*>(
        heap_caps_malloc(kSoundTaskStackBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (stack == nullptr) {
        stack = static_cast<StackType_t*>(
            heap_caps_malloc(kSoundTaskStackBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    }
    StaticTask_t* task_buffer = static_cast<StaticTask_t*>(
        heap_caps_malloc(sizeof(StaticTask_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (stack == nullptr || task_buffer == nullptr) {
        heap_caps_free(stack);
        heap_caps_free(task_buffer);
        vQueueDelete(queue);
        ESP_LOGE(kTag, "Failed to allocate sound playback task memory (internal free=%u largest=%u)",
                 static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                 static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
        return false;
    }

    TaskHandle_t task = xTaskCreateStatic(
        [](void* arg) {
            static_cast<SoundPlayer*>(arg)->Run();
            vTaskDelete(nullptr);
        },
        "buno_sound", kSoundTaskStackBytes, this, 3, stack, task_buffer);
    if (task == nullptr) {
        heap_caps_free(stack);
        heap_caps_free(task_buffer);
        vQueueDelete(queue);
        ESP_LOGE(kTag, "Failed to create sound playback task");
        return false;
    }

    queue_ = queue;
    task_stack_ = stack;
    task_buffer_ = task_buffer;
    started_ = true;
    ESP_LOGI(kTag, "Sound effect worker started");
    return true;
}

bool SoundPlayer::Enqueue(uint16_t sound_id, uint8_t volume) {
    if (!SoundIdIsValid(sound_id) || volume > 100) {
        ESP_LOGW(kTag, "Rejecting sound request id=%u volume=%u",
                 static_cast<unsigned>(sound_id), static_cast<unsigned>(volume));
        return false;
    }
    if (!started_ || queue_ == nullptr) {
        ESP_LOGE(kTag, "Sound request received before playback worker start");
        return false;
    }
    const SoundRequest request = {.sound_id = sound_id, .volume = volume};
    if (xQueueSend(queue_, &request, 0) != pdPASS) {
        ESP_LOGW(kTag, "Sound request queue full; dropping id=%u",
                 static_cast<unsigned>(sound_id));
        return false;
    }
    return true;
}

void SoundPlayer::Run() {
    esp_opus_enc_config_t config{};
    config.sample_rate = kSampleRate;
    config.channel = ESP_AUDIO_MONO;
    config.bits_per_sample = ESP_AUDIO_BIT16;
    config.bitrate = ESP_OPUS_BITRATE_AUTO;
    config.frame_duration = ESP_OPUS_ENC_FRAME_DURATION_20_MS;
    config.application_mode = ESP_OPUS_ENC_APPLICATION_AUDIO;
    config.complexity = 2;
    config.enable_fec = false;
    config.enable_dtx = false;
    config.enable_vbr = true;

    void* encoder = nullptr;
    esp_err_t err = esp_opus_enc_open(&config, sizeof(config), &encoder);
    if (encoder == nullptr) {
        ESP_LOGE(kTag, "Failed to initialize Opus sound encoder: %d", static_cast<int>(err));
    }

    int frame_bytes = 0;
    int output_capacity = 0;
    if (encoder != nullptr) {
        err = esp_opus_enc_get_frame_size(encoder, &frame_bytes, &output_capacity);
        if (err != ESP_AUDIO_ERR_OK || frame_bytes != static_cast<int>(kPcmFrameSamples * sizeof(int16_t)) ||
            output_capacity <= 0) {
            ESP_LOGE(kTag, "Invalid Opus frame configuration: err=%d frame=%d out=%d",
                     static_cast<int>(err), frame_bytes, output_capacity);
            esp_opus_enc_close(encoder);
            encoder = nullptr;
        }
    }

    std::array<int16_t, kPcmFrameSamples> pcm{};
    std::vector<uint8_t> opus(static_cast<size_t>(output_capacity > 0 ? output_capacity : 1));
    QueueHandle_t queue = queue_;
    SoundRequest request{};

    while (queue != nullptr && xQueueReceive(queue, &request, portMAX_DELAY) == pdPASS) {
        if (encoder == nullptr) {
            ESP_LOGE(kTag, "Cannot play sound id=%u: Opus encoder unavailable",
                     static_cast<unsigned>(request.sound_id));
            continue;
        }

        const uint32_t total_samples = SoundDurationSamples(request.sound_id, kSampleRate);
        bool failed = false;
        for (uint32_t offset = 0; offset < total_samples; offset += kPcmFrameSamples) {
            if (!RenderSoundFrame(request.sound_id, request.volume, kSampleRate, offset,
                                  pcm.data(), pcm.size())) {
                ESP_LOGE(kTag, "Failed to synthesize sound id=%u",
                         static_cast<unsigned>(request.sound_id));
                failed = true;
                break;
            }

            esp_audio_enc_in_frame_t input = {
                .buffer = reinterpret_cast<uint8_t*>(pcm.data()),
                .len = static_cast<uint32_t>(pcm.size() * sizeof(int16_t)),
            };
            esp_audio_enc_out_frame_t output = {
                .buffer = opus.data(),
                .len = static_cast<uint32_t>(opus.size()),
                .encoded_bytes = 0,
            };
            err = esp_opus_enc_process(encoder, &input, &output);
            if (err != ESP_AUDIO_ERR_OK || output.encoded_bytes == 0) {
                ESP_LOGE(kTag, "Opus encode failed for sound id=%u err=%d",
                         static_cast<unsigned>(request.sound_id), static_cast<int>(err));
                failed = true;
                break;
            }

            auto packet = std::make_unique<AudioStreamPacket>();
            packet->sample_rate = static_cast<int>(kSampleRate);
            packet->frame_duration = kFrameDurationMs;
            packet->payload.assign(opus.begin(), opus.begin() + output.encoded_bytes);
            if (!Application::GetInstance().GetAudioService().PushPacketToDecodeQueue(
                    std::move(packet), true)) {
                ESP_LOGW(kTag, "Audio service rejected sound id=%u frame=%lu",
                         static_cast<unsigned>(request.sound_id),
                         static_cast<unsigned long>(offset / kPcmFrameSamples));
                failed = true;
                break;
            }
        }
        if (failed) {
            ESP_LOGW(kTag, "Sound playback incomplete for id=%u",
                     static_cast<unsigned>(request.sound_id));
        }
    }

    if (encoder != nullptr) {
        esp_opus_enc_close(encoder);
    }
}

}  // namespace buno
