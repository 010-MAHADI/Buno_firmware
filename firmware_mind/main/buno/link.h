#pragma once

#include <cstdint>
#include <mutex>
#include <string>

#include "protocol_gen.h"

namespace buno {

struct DesiredBodyState {
    uint8_t expr_base = 0;
    uint8_t expr_intensity = 1;
    uint8_t expr_modifier = 0;
    int8_t gaze_x = 0;
    int8_t gaze_y = 0;
    uint8_t brightness_val = 80;
    uint8_t speaking = 0;
    uint8_t servo_power = BUNO_SERVO_POWER_MODE_OFF;
    uint8_t sleep_mode = BUNO_SLEEP_MODE_AWAKE;
};

/* Cached ESP-B telemetry/events received over UART1 (read via MCP/status). */
struct SensorCache {
    bool env_seen = false;
    bool env_ok = false;
    int16_t temp_c_x100 = 0;
    uint16_t humidity_x100 = 0xFFFFu;
    uint32_t pressure_pa = 0;
    uint32_t env_seen_ms = 0;

    bool touch_seen = false;
    uint8_t touch_kind = 0;
    uint32_t touch_seen_ms = 0;

    bool motion_seen = false;
    uint8_t motion_kind = 0;
    uint8_t motion_param = 0;
    uint32_t motion_seen_ms = 0;

    bool edge_seen = false;
    uint8_t edge_mask = 0;
    uint32_t edge_seen_ms = 0;

    bool obstacle_seen = false;
    uint16_t obstacle_mm = 0;
    uint32_t obstacle_seen_ms = 0;

    uint32_t ack_rx = 0;
    uint32_t nack_rx = 0;
    uint32_t events_rx = 0;
};

class Link {
public:
    static Link& GetInstance() {
        static Link instance;
        return instance;
    }

    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    void Start(uint8_t fw_major = 0, uint8_t fw_minor = 6, uint8_t fw_patch = 0);
    void RegisterMcpTools();

    bool IsConnected() const { return connected_; }
    bool EverConnected() const { return ever_connected_; }
    int32_t ClockOffsetMs() const { return clock_offset_ms_; }
    bool IsSpeaking() const;

    void SetExpression(uint8_t base, uint8_t intensity = 2, uint8_t modifier = 0, uint16_t hold_ms = 0);
    /* Update display expression only (no mapped clip/sound); for quiet restore. */
    void SetExpressionQuiet(uint8_t base, uint8_t intensity = 2, uint8_t modifier = 0);
    /* Map a XiaoZhi emotion name (for example "angry") and send it to ESP-B. */
    bool SetEmotion(const char* emotion);
    bool PlayClip(uint16_t clip_id, bool loop = false, uint8_t intensity = 2);
    void SetGaze(int8_t x, int8_t y, uint8_t speed = 50);
    void SetBrightness(uint8_t value);
    void SetSpeaking(bool speaking);
    /* Soft sleep command owned by ESP-A light/idle logic (display/sensor sleep). */
    void SetSleepMode(uint8_t mode);
    /* Small safe limb startle twitch (MOVE cmd=TWITCH) on ESP-B. */
    void StartleTwitch();
    uint8_t GetExpressionBase() const;
    // Called from the audio output task with a 0..100 normalized PCM level.
    void OnAudioOutputLevel(uint8_t level);
    void PulseBodyReset();
    /* Send ENV_REQ (a_to_b); ESP-B replies asynchronously with ENV_DATA. */
    void RequestEnvironmentUpdate(uint8_t req_flags = 0);
    std::string GetStatusJson() const;
    /* Cached BMP280/event telemetry plus local LDR status as a JSON object. */
    std::string GetSensorsJson() const;
    std::string GetMoodJson();

private:
    Link() = default;

    void RxTask();
    void TxTask();
    void SendFrame(uint8_t type, uint8_t flags, const void* payload, uint16_t len);
    void SendHello();
    void SendHeartbeat();
    void SendPing();
    void SendStateSync();
    void SendSpeakingState(uint8_t speaking);
    void SendMouthLevel(uint8_t level, uint16_t ts_ms);
    void HandleFrame(const buno_frame_hdr_t& hdr, const uint8_t* payload);
    uint16_t ComputeDesiredStateHash() const;

    mutable std::mutex state_mutex_;
    mutable std::mutex sensor_mutex_;
    std::mutex tx_mutex_;
    DesiredBodyState desired_{};
    SensorCache sensors_{};

    uint8_t audio_level_ = 0;
    int64_t audio_level_ms_ = 0;
    uint8_t last_sent_speaking_ = 0;

    uint8_t tx_wire_buf_[BUNO_FRAME_MAX_WIRE_SIZE]{};
    uint8_t tx_raw_buf_[BUNO_FRAME_MAX_RAW_SIZE]{};
    uint8_t rx_frame_buf_[BUNO_FRAME_MAX_WIRE_SIZE]{};
    uint8_t rx_raw_buf_[BUNO_FRAME_MAX_WIRE_SIZE]{};
    uint8_t rx_payload_buf_[BUNO_PROTO_MAX_PAYLOAD]{};

    uint8_t fw_major_ = 0;
    uint8_t fw_minor_ = 6;
    uint8_t fw_patch_ = 0;

    uint16_t tx_seq_ = 1;
    int64_t last_rx_ms_ = 0;
    bool started_ = false;
    bool connected_ = false;
    bool ever_connected_ = false;
    bool warn_logged_ = false;
    bool reset_sent_for_outage_ = false;
    uint8_t hash_mismatch_count_ = 0;
    int32_t clock_offset_ms_ = 0;

    uint32_t rx_frames_ = 0;
    uint32_t tx_frames_ = 0;
    uint32_t crc_errors_ = 0;
};

}  // namespace buno
