#pragma once

#include <cstdint>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

namespace buno {

class SoundPlayer {
public:
    static SoundPlayer& GetInstance();

    bool Start();
    bool Enqueue(uint16_t sound_id, uint8_t volume);

private:
    SoundPlayer() = default;
    SoundPlayer(const SoundPlayer&) = delete;
    SoundPlayer& operator=(const SoundPlayer&) = delete;

    void Run();

    QueueHandle_t queue_ = nullptr;
    StackType_t* task_stack_ = nullptr;
    StaticTask_t* task_buffer_ = nullptr;
    bool started_ = false;
};

}  // namespace buno
