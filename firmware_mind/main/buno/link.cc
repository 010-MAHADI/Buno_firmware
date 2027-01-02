#include "link.h"

#include <cstdio>
#include <cstring>
#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "boards/buno-mind/config.h"
#include "emotion_map.h"
#include "light_monitor.h"
#include "mcp_server.h"
#include "mood.h"
#include "sound_player.h"
#include "sound_synth.h"
#include "touch_talk.h"

namespace buno {

static const char* kTag = "buno_link_mind";

namespace {
uint32_t UptimeMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000LL);
}
}  // namespace

void Link::Start(uint8_t fw_major, uint8_t fw_minor, uint8_t fw_patch) {
    if (started_) {
        return;
    }
    started_ = true;
    fw_major_ = fw_major;
    fw_minor_ = fw_minor;
    fw_patch_ = fw_patch;

    const uart_config_t uart_cfg = {
        .baud_rate = BUNO_LINK_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(BUNO_LINK_UART, 2048, 2048, 0, nullptr, 0));
    ESP_ERROR_CHECK(uart_param_config(BUNO_LINK_UART, &uart_cfg));
    ESP_ERROR_CHECK(uart_set_pin(BUNO_LINK_UART, BUNO_LINK_TX_GPIO, BUNO_LINK_RX_GPIO,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    ESP_LOGI(kTag, "UART1 link ready (%d baud, TX=GPIO%d, RX=GPIO%d)",
             BUNO_LINK_BAUD, BUNO_LINK_TX_GPIO, BUNO_LINK_RX_GPIO);

    if (!SoundPlayer::GetInstance().Start()) {
        ESP_LOGE(kTag, "Sound effects unavailable; UART expression control continues");
    }

    xTaskCreatePinnedToCore(
        [](void* arg) { static_cast<Link*>(arg)->RxTask(); },
        "buno_link_rx", 4096, this, 5, nullptr, 0);
    xTaskCreatePinnedToCore(
        [](void* arg) { static_cast<Link*>(arg)->TxTask(); },
        "buno_link_tx", 4096, this, 4, nullptr, 0);
}

void Link::RegisterMcpTools() {
    auto& mcp = McpServer::GetInstance();

    mcp.AddTool(
        "self.buno.link_status",
        "Get the ESP-A to ESP-B UART1 link connection status, frame counters, and clock offset.",
        PropertyList(),
        [this](const PropertyList&) -> ToolResult {
            return GetStatusJson();
        });

    mcp.AddTool(
        "self.buno.reset_body",
        "Pulse the open-drain B_RESET line to hardware-reset ESP-B Body.",
        PropertyList(),
        [this](const PropertyList&) -> ToolResult {
            PulseBodyReset();
            return true;
        });

    mcp.AddTool(
        "self.buno.set_expression",
        "Set Buno's procedural expression on ESP-B. base: 0=neutral,1=happy,2=joy,3=laughing,"
        "4=love,5=mischievous,6=embarrassed,7=surprised,8=shocked,9=thinking,10=wink,"
        "11=smug,12=proud,13=confused,14=listening,15=sad,16=crying,17=sleepy,18=angry,"
        "19=alert,20=offline,21=excited,22=shy,23=curious,24=suspicious,25=disappointed,"
        "26=worried,27=scared,28=annoyed,29=bored,30=yawn,31=asleep,32=waking,33=dizzy,"
        "34=low_battery,35=charging. intensity: 1=low,2=mid,3=high. modifier: 0=none,"
        "1=talking,2=tired,3=bouncy,4=bashful. Expression changes play a mapped clip and sound.",
        PropertyList({
            Property("base", kPropertyTypeInteger, 0, BUNO_EXPR_BASE_COUNT - 1),
            Property("intensity", kPropertyTypeInteger, 2, 1, 3),
            Property("modifier", kPropertyTypeInteger, 0, 0, BUNO_EXPR_MODIFIER_COUNT - 1),
            Property("hold_ms", kPropertyTypeInteger, 0, 0, 60000),
        }),
        [this](const PropertyList& props) -> ToolResult {
            int base = props["base"].value<int>();
            int intensity = props["intensity"].value<int>();
            int modifier = props["modifier"].value<int>();
            int hold_ms = props["hold_ms"].value<int>();
            SetExpression(static_cast<uint8_t>(base), static_cast<uint8_t>(intensity),
                          static_cast<uint8_t>(modifier), static_cast<uint16_t>(hold_ms));
            return true;
        });

    mcp.AddTool(
        "self.buno.set_emotion",
        "Set Buno's expression on ESP-B using a XiaoZhi emotion name (for example neutral, happy, "
        "laughing, sad, angry, crying, loving, sleepy, surprised, shocked, thinking, winking, "
        "cool, relaxed, confident, confused). Uses the existing emotion map and EXPR_SET protocol.",
        PropertyList({
            Property("emotion", kPropertyTypeString),
        }),
        [this](const PropertyList& props) -> ToolResult {
            const std::string emotion = props["emotion"].value<std::string>();
            if (emotion.empty()) {
                return std::unexpected(std::string("emotion must not be empty"));
            }
            if (!SetEmotion(emotion.c_str())) {
                return std::unexpected("Unknown emotion: " + emotion);
            }
            return true;
        });

    mcp.AddTool(
        "self.buno.play_clip",
        "Play one of the 150 procedural expression clips on ESP-B; each clip requests its mapped "
        "sound effect from ESP-A. clip_id: 1-144 expression variants, 145-150 ambient clips.",
        PropertyList({
            Property("clip_id", kPropertyTypeInteger, 1, 1, 150),
            Property("loop", kPropertyTypeInteger, 0, 0, 1),
            Property("intensity", kPropertyTypeInteger, 2, 1, 3),
        }),
        [this](const PropertyList& props) -> ToolResult {
            return PlayClip(
                static_cast<uint16_t>(props["clip_id"].value<int>()),
                props["loop"].value<int>() != 0,
                static_cast<uint8_t>(props["intensity"].value<int>()));
        });

    mcp.AddTool(
        "self.buno.get_mood",
        "Get the ESP-A mood engine v1 values (valence, arousal, energy, social, curiosity; 0-100).",
        PropertyList(),
        [this](const PropertyList&) -> ToolResult {
            return GetMoodJson();
        });

    mcp.AddTool(
        "self.buno.set_brightness",
        "Set ESP-B display brightness (value 0-100). Brightness is fixed until explicitly changed.",
        PropertyList({
            Property("value", kPropertyTypeInteger, 0, 100),
        }),
        [this](const PropertyList& props) -> ToolResult {
            int value = props["value"].value<int>();
            SetBrightness(static_cast<uint8_t>(value));
            return true;
        });

    mcp.AddTool(
        "self.buno.set_gaze",
        "Move Buno's eye gaze on ESP-B display (x and y from -10 to 10).",
        PropertyList({
            Property("x", kPropertyTypeInteger, -10, 10),
            Property("y", kPropertyTypeInteger, -10, 10),
        }),
        [this](const PropertyList& props) -> ToolResult {
            int x = props["x"].value<int>();
            int y = props["y"].value<int>();
            SetGaze(static_cast<int8_t>(x), static_cast<int8_t>(y));
            return true;
        });

    mcp.AddTool(
        "self.buno.get_sensors",
        "Read cached ESP-B sensor telemetry: BMP280 temperature (temp_c) and pressure (pressure_pa),"
        " local ESP-A LDR raw/filtered values and dark/soft-sleep state, and the latest"
        " touch/motion/edge/obstacle events. ESP-B's BMP280 has no humidity sensor"
        " (humidity_x100=65535 unavailable). Also asks ESP-B for a fresh environment reading;"
        " the reply is cached asynchronously for the next call.",
        PropertyList(),
        [this](const PropertyList&) -> ToolResult {
            if (IsConnected()) {
                RequestEnvironmentUpdate(0);
            }
            return GetSensorsJson();
        });
}

void Link::SendFrame(uint8_t type, uint8_t flags, const void* payload, uint16_t len) {
    std::lock_guard<std::mutex> lock(tx_mutex_);
    uint16_t seq = tx_seq_++;
    size_t wire_len = buno_frame_encode_with_scratch(
        type, flags, seq, payload, len,
        tx_wire_buf_, sizeof(tx_wire_buf_),
        tx_raw_buf_, sizeof(tx_raw_buf_));
    if (wire_len > 0) {
        uart_write_bytes(BUNO_LINK_UART, tx_wire_buf_, wire_len);
        tx_frames_++;
    }
}

void Link::SendHello() {
    buno_msg_hello_t msg = {
        .proto_major = BUNO_PROTO_VERSION_MAJOR,
        .proto_minor = BUNO_PROTO_VERSION_MINOR,
        .fw_major = fw_major_,
        .fw_minor = fw_minor_,
        .fw_patch = fw_patch_,
        .role = BUNO_ROLE_MIND,
        .capabilities = 0x00000001u,
    };
    SendFrame(BUNO_MSG_HELLO, 0, &msg, sizeof(msg));
}

uint16_t Link::ComputeDesiredStateHash() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    uint8_t buf[9] = {
        desired_.expr_base,
        desired_.expr_intensity,
        desired_.expr_modifier,
        static_cast<uint8_t>(desired_.gaze_x),
        static_cast<uint8_t>(desired_.gaze_y),
        desired_.brightness_val,
        desired_.speaking,
        desired_.servo_power,
        desired_.sleep_mode,
    };
    return buno_crc16_ccitt(buf, sizeof(buf));
}

void Link::SendHeartbeat() {
    buno_msg_heartbeat_t msg = {
        .uptime_ms = UptimeMs(),
        .state = connected_ ? static_cast<uint8_t>(1) : static_cast<uint8_t>(2),
        .flags = 0,
        .state_hash = ComputeDesiredStateHash(),
        .battery_mv = 0,
    };
    SendFrame(BUNO_MSG_HEARTBEAT, 0, &msg, sizeof(msg));
}

void Link::SendPing() {
    buno_msg_ping_t msg = {.t0_ms = UptimeMs()};
    SendFrame(BUNO_MSG_PING, 0, &msg, sizeof(msg));
}

void Link::SendSpeakingState(uint8_t speaking) {
    buno_msg_speaking_state_t msg = {.speaking = speaking};
    SendFrame(BUNO_MSG_SPEAKING_STATE, 0, &msg, sizeof(msg));
}

void Link::SendMouthLevel(uint8_t level, uint16_t ts_ms) {
    buno_msg_mouth_level_t msg = {.level = level, .ts_ms = ts_ms};
    SendFrame(BUNO_MSG_MOUTH_LEVEL, 0, &msg, sizeof(msg));
}

void Link::SendStateSync() {
    buno_msg_state_sync_t msg{};
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        msg.expr_base = desired_.expr_base;
        msg.expr_intensity = desired_.expr_intensity;
        msg.expr_modifier = desired_.expr_modifier;
        msg.gaze_x = desired_.gaze_x;
        msg.gaze_y = desired_.gaze_y;
        msg.brightness_val = desired_.brightness_val;
        msg.speaking = desired_.speaking;
        msg.servo_power = desired_.servo_power;
        msg.sleep_mode = desired_.sleep_mode;
    }
    SendFrame(BUNO_MSG_STATE_SYNC, 0, &msg, sizeof(msg));
}

void Link::SetExpression(uint8_t base, uint8_t intensity, uint8_t modifier, uint16_t hold_ms) {
    if (base >= BUNO_EXPR_BASE_COUNT || intensity < 1u || intensity > 3u ||
        modifier >= BUNO_EXPR_MODIFIER_COUNT) {
        ESP_LOGW(kTag, "Rejecting invalid expression base=%u intensity=%u modifier=%u",
                 static_cast<unsigned>(base), static_cast<unsigned>(intensity),
                 static_cast<unsigned>(modifier));
        return;
    }
    MoodEngine::GetInstance().ObserveExpression(base, UptimeMs());
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        desired_.expr_base = base;
        desired_.expr_intensity = intensity;
        desired_.expr_modifier = modifier;
    }
    buno_msg_expr_set_t msg = {
        .base = base,
        .intensity = intensity,
        .modifier = modifier,
        .hold_ms = hold_ms,
    };
    SendFrame(BUNO_MSG_EXPR_SET, 0, &msg, sizeof(msg));

    const uint16_t clip_id = MoodEngine::GetInstance().SelectClipId(base, UptimeMs());
    if (clip_id != 0u) {
        PlayClip(clip_id, false, intensity);
    }
}

void Link::SetExpressionQuiet(uint8_t base, uint8_t intensity, uint8_t modifier) {
    if (base >= BUNO_EXPR_BASE_COUNT || intensity < 1u || intensity > 3u ||
        modifier >= BUNO_EXPR_MODIFIER_COUNT) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        desired_.expr_base = base;
        desired_.expr_intensity = intensity;
        desired_.expr_modifier = modifier;
    }
    buno_msg_expr_set_t msg = {
        .base = base,
        .intensity = intensity,
        .modifier = modifier,
        .hold_ms = 0,
    };
    SendFrame(BUNO_MSG_EXPR_SET, 0, &msg, sizeof(msg));
}

bool Link::SetEmotion(const char* emotion) {
    ExpressionMapping mapped;
    if (!MapXiaoZhiEmotion(emotion, &mapped)) {
        return false;
    }
    SetExpression(mapped.base, mapped.intensity, mapped.modifier, 0);
    return true;
}

bool Link::PlayClip(uint16_t clip_id, bool loop, uint8_t intensity) {
    if (clip_id == 0u || clip_id > 150u || intensity < 1u || intensity > 3u) {
        ESP_LOGW(kTag, "Rejecting invalid clip id=%u loop=%u intensity=%u",
                 static_cast<unsigned>(clip_id), loop ? 1u : 0u,
                 static_cast<unsigned>(intensity));
        return false;
    }
    buno_msg_clip_play_t msg = {
        .clip_id = clip_id,
        .loop = static_cast<uint8_t>(loop ? 1 : 0),
        .intensity = intensity,
    };
    SendFrame(BUNO_MSG_CLIP_PLAY, 0, &msg, sizeof(msg));
    return true;
}

void Link::SetGaze(int8_t x, int8_t y, uint8_t speed) {
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        desired_.gaze_x = x;
        desired_.gaze_y = y;
    }
    buno_msg_gaze_set_t msg = {.x = x, .y = y, .speed = speed};
    SendFrame(BUNO_MSG_GAZE_SET, 0, &msg, sizeof(msg));
}

void Link::SetBrightness(uint8_t value) {
    if (value > 100) {
        value = 100;
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        desired_.brightness_val = value;
    }
    buno_msg_brightness_t msg = {.value = value};
    SendFrame(BUNO_MSG_BRIGHTNESS, 0, &msg, sizeof(msg));
}

void Link::SetSleepMode(uint8_t mode) {
    if (mode >= BUNO_SLEEP_MODE_COUNT) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (desired_.sleep_mode == mode) {
            return;
        }
        desired_.sleep_mode = mode;
    }
    buno_msg_sleep_cmd_t msg = {.mode = mode};
    SendFrame(BUNO_MSG_SLEEP_CMD, 0, &msg, sizeof(msg));
    ESP_LOGI(kTag, "SLEEP_CMD mode=%u", static_cast<unsigned>(mode));
}

void Link::StartleTwitch() {
    buno_msg_move_t msg = {
        .cmd = BUNO_MOVE_CMD_TWITCH,
        .speed = 2,
        .steps = 1,
    };
    SendFrame(BUNO_MSG_MOVE, 0, &msg, sizeof(msg));
}

uint8_t Link::GetExpressionBase() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return desired_.expr_base;
}

bool Link::IsSpeaking() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return desired_.speaking != 0;
}

void Link::SetSpeaking(bool speaking) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    uint8_t want = speaking ? 1 : 0;
    if (desired_.speaking == want) {
        return;
    }
    desired_.speaking = want;
    if (want) {
        // Start with a closed mouth until fresh audio frames arrive.
        audio_level_ = 0;
        audio_level_ms_ = 0;
    } else {
        audio_level_ = 0;
        audio_level_ms_ = 0;
    }
}

void Link::OnAudioOutputLevel(uint8_t level) {
    if (level > 100) {
        level = 100;
    }
    std::lock_guard<std::mutex> lock(state_mutex_);
    audio_level_ = level;
    audio_level_ms_ = static_cast<int64_t>(UptimeMs());
}

void Link::PulseBodyReset() {
    ESP_LOGW(kTag, "Pulsing B_RESET (GPIO%d) open-drain LOW for 100ms", BUNO_B_RESET_GPIO);
    gpio_set_direction(BUNO_B_RESET_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(BUNO_B_RESET_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_direction(BUNO_B_RESET_GPIO, GPIO_MODE_INPUT);
}

void Link::RequestEnvironmentUpdate(uint8_t req_flags) {
    buno_msg_env_req_t msg = {.req_flags = req_flags};
    SendFrame(BUNO_MSG_ENV_REQ, 0, &msg, sizeof(msg));
}

std::string Link::GetStatusJson() const {
    SensorCache sensors;
    {
        std::lock_guard<std::mutex> lock(sensor_mutex_);
        sensors = sensors_;
    }
    char buf[320];
    std::snprintf(buf, sizeof(buf),
                  "{\"connected\":%s,\"ever_connected\":%s,\"rx\":%lu,\"tx\":%lu,"
                  "\"crc_err\":%lu,\"ack_rx\":%lu,\"nack_rx\":%lu,\"events_rx\":%lu,"
                  "\"clock_offset_ms\":%ld}",
                  connected_ ? "true" : "false",
                  ever_connected_ ? "true" : "false",
                  static_cast<unsigned long>(rx_frames_),
                  static_cast<unsigned long>(tx_frames_),
                  static_cast<unsigned long>(crc_errors_),
                  static_cast<unsigned long>(sensors.ack_rx),
                  static_cast<unsigned long>(sensors.nack_rx),
                  static_cast<unsigned long>(sensors.events_rx),
                  static_cast<long>(clock_offset_ms_));
    return std::string(buf);
}

std::string Link::GetSensorsJson() const {
    SensorCache s;
    {
        std::lock_guard<std::mutex> lock(sensor_mutex_);
        s = sensors_;
    }
    const uint32_t now_ms = UptimeMs();
    auto age_ms = [now_ms](bool seen, uint32_t seen_ms) -> uint32_t {
        return seen ? static_cast<uint32_t>(now_ms - seen_ms) : 0u;
    };

    char temp_text[24] = "0.00";
    if (s.env_seen) {
        int32_t temp = s.temp_c_x100;
        bool negative = temp < 0;
        uint32_t magnitude = negative ? static_cast<uint32_t>(-temp)
                                      : static_cast<uint32_t>(temp);
        std::snprintf(temp_text, sizeof(temp_text), "%s%lu.%02lu",
                      negative ? "-" : "",
                      static_cast<unsigned long>(magnitude / 100u),
                      static_cast<unsigned long>(magnitude % 100u));
    }
    const bool humidity_available =
        s.env_seen && s.env_ok && s.humidity_x100 != 0xFFFFu;

    const LightMonitor::Status light = LightMonitor::GetInstance().GetStatus();
    char buf[1024];
    std::snprintf(
        buf, sizeof(buf),
        "{\"connected\":%s,"
        "\"env\":{\"seen\":%s,\"ok\":%s,\"temp_c\":%s,\"temp_c_x100\":%d,"
        "\"humidity_available\":%s,\"humidity_x100\":%u,\"pressure_pa\":%lu,"
        "\"age_ms\":%lu},"
        "\"light\":{\"valid\":%s,\"raw\":%u,\"filtered\":%u,\"dark\":%s,"
        "\"soft_sleep\":%s,\"sleep_reason\":%u},"
        "\"last_touch\":{\"seen\":%s,\"kind\":%u,\"age_ms\":%lu},"
        "\"last_motion\":{\"seen\":%s,\"kind\":%u,\"param\":%u,\"age_ms\":%lu},"
        "\"last_edge\":{\"seen\":%s,\"mask\":%u,\"age_ms\":%lu},"
        "\"last_obstacle\":{\"seen\":%s,\"distance_mm\":%u,\"age_ms\":%lu},"
        "\"stats\":{\"ack_rx\":%lu,\"nack_rx\":%lu,\"events_rx\":%lu}}",
        connected_ ? "true" : "false",
        s.env_seen ? "true" : "false",
        s.env_ok ? "true" : "false",
        temp_text,
        static_cast<int>(s.temp_c_x100),
        humidity_available ? "true" : "false",
        static_cast<unsigned>(s.humidity_x100),
        static_cast<unsigned long>(s.pressure_pa),
        static_cast<unsigned long>(age_ms(s.env_seen, s.env_seen_ms)),
        light.valid ? "true" : "false",
        static_cast<unsigned>(light.raw),
        static_cast<unsigned>(light.filtered),
        light.dark ? "true" : "false",
        light.soft_sleep ? "true" : "false",
        static_cast<unsigned>(light.sleep_reason),
        s.touch_seen ? "true" : "false",
        static_cast<unsigned>(s.touch_kind),
        static_cast<unsigned long>(age_ms(s.touch_seen, s.touch_seen_ms)),
        s.motion_seen ? "true" : "false",
        static_cast<unsigned>(s.motion_kind),
        static_cast<unsigned>(s.motion_param),
        static_cast<unsigned long>(age_ms(s.motion_seen, s.motion_seen_ms)),
        s.edge_seen ? "true" : "false",
        static_cast<unsigned>(s.edge_mask),
        static_cast<unsigned long>(age_ms(s.edge_seen, s.edge_seen_ms)),
        s.obstacle_seen ? "true" : "false",
        static_cast<unsigned>(s.obstacle_mm),
        static_cast<unsigned long>(age_ms(s.obstacle_seen, s.obstacle_seen_ms)),
        static_cast<unsigned long>(s.ack_rx),
        static_cast<unsigned long>(s.nack_rx),
        static_cast<unsigned long>(s.events_rx));
    return std::string(buf);
}

std::string Link::GetMoodJson() {
    const MoodState mood = MoodEngine::GetInstance().Snapshot(UptimeMs());
    char buf[128];
    std::snprintf(buf, sizeof(buf),
                  "{\"valence\":%u,\"arousal\":%u,\"energy\":%u,"
                  "\"social\":%u,\"curiosity\":%u}",
                  static_cast<unsigned>(mood.valence),
                  static_cast<unsigned>(mood.arousal),
                  static_cast<unsigned>(mood.energy),
                  static_cast<unsigned>(mood.social),
                  static_cast<unsigned>(mood.curiosity));
    return std::string(buf);
}

void Link::HandleFrame(const buno_frame_hdr_t& hdr, const uint8_t* payload) {
    last_rx_ms_ = static_cast<int64_t>(UptimeMs());
    rx_frames_++;
    warn_logged_ = false;
    reset_sent_for_outage_ = false;

    if (!connected_) {
        connected_ = true;
        ever_connected_ = true;
        ESP_LOGI(kTag, "ESP-B link UP");
        SendStateSync();
    }

    if (hdr.flags & BUNO_FLAG_ACK_REQ) {
        buno_msg_ack_t ack = {.ack_seq = hdr.seq, .code = 0};
        SendFrame(BUNO_MSG_ACK, 0, &ack, sizeof(ack));
    }

    switch (hdr.type) {
        case BUNO_MSG_HELLO:
            if (hdr.len == sizeof(buno_msg_hello_t)) {
                buno_msg_hello_t h{};
                std::memcpy(&h, payload, sizeof(h));
                ESP_LOGI(kTag, "HELLO from role=%u fw=%u.%u.%u proto=%u.%u",
                         h.role, h.fw_major, h.fw_minor, h.fw_patch,
                         h.proto_major, h.proto_minor);
                SendStateSync();
            }
            break;

        case BUNO_MSG_HEARTBEAT:
            if (hdr.len == sizeof(buno_msg_heartbeat_t)) {
                buno_msg_heartbeat_t hb{};
                std::memcpy(&hb, payload, sizeof(hb));
                uint16_t expected_hash = ComputeDesiredStateHash();
                if (hb.state_hash != expected_hash) {
                    hash_mismatch_count_++;
                    if (hash_mismatch_count_ >= 2) {
                        ESP_LOGW(kTag, "State hash mismatch (body=0x%04X != mind=0x%04X), sending STATE_SYNC",
                                 hb.state_hash, expected_hash);
                        SendStateSync();
                        hash_mismatch_count_ = 0;
                    }
                } else {
                    hash_mismatch_count_ = 0;
                }
            }
            break;

        case BUNO_MSG_PONG:
            if (hdr.len == sizeof(buno_msg_pong_t)) {
                buno_msg_pong_t p{};
                std::memcpy(&p, payload, sizeof(p));
                uint32_t now = UptimeMs();
                uint32_t rtt = now - p.t0_ms;
                clock_offset_ms_ = static_cast<int32_t>(p.t1_ms) - static_cast<int32_t>(p.t0_ms + (rtt / 2u));
            }
            break;

        case BUNO_MSG_PING:
            if (hdr.len == sizeof(buno_msg_ping_t)) {
                buno_msg_ping_t p{};
                std::memcpy(&p, payload, sizeof(p));
                buno_msg_pong_t pong = {.t0_ms = p.t0_ms, .t1_ms = UptimeMs()};
                SendFrame(BUNO_MSG_PONG, 0, &pong, sizeof(pong));
            }
            break;

        case BUNO_MSG_EVT_TOUCH:
            if (hdr.len == sizeof(buno_msg_evt_touch_t)) {
                buno_msg_evt_touch_t evt{};
                std::memcpy(&evt, payload, sizeof(evt));
                if (evt.kind == BUNO_TOUCH_KIND_TAP ||
                    evt.kind == BUNO_TOUCH_KIND_LONG ||
                    evt.kind == BUNO_TOUCH_KIND_STROKE) {
                    uint32_t now = UptimeMs();
                    {
                        std::lock_guard<std::mutex> lock(sensor_mutex_);
                        sensors_.touch_seen = true;
                        sensors_.touch_kind = evt.kind;
                        sensors_.touch_seen_ms = now;
                        sensors_.events_rx++;
                    }
                    ESP_LOGI(kTag, "EVT_TOUCH kind=%u", static_cast<unsigned>(evt.kind));
                    MoodEngine::GetInstance().ObserveTouch(evt.kind, now);
                    TouchTalk::GetInstance().OnTouchEvent(evt.kind);
                    LightMonitor::GetInstance().NotifyActivity();
                } else {
                    ESP_LOGW(kTag, "EVT_TOUCH invalid kind=%u", static_cast<unsigned>(evt.kind));
                }
            }
            break;

        case BUNO_MSG_EVT_MOTION:
            if (hdr.len == sizeof(buno_msg_evt_motion_t)) {
                buno_msg_evt_motion_t evt{};
                std::memcpy(&evt, payload, sizeof(evt));
                if (evt.kind >= BUNO_MOTION_EVENT_LIFTED &&
                    evt.kind <= BUNO_MOTION_EVENT_SET_DOWN) {
                    uint32_t now = UptimeMs();
                    {
                        std::lock_guard<std::mutex> lock(sensor_mutex_);
                        sensors_.motion_seen = true;
                        sensors_.motion_kind = evt.kind;
                        sensors_.motion_param = evt.param;
                        sensors_.motion_seen_ms = now;
                        sensors_.events_rx++;
                    }
                    ESP_LOGI(kTag, "EVT_MOTION kind=%u param=%u",
                             static_cast<unsigned>(evt.kind), static_cast<unsigned>(evt.param));
                    MoodEngine::GetInstance().ObserveMotion(evt.kind, now);
                    LightMonitor::GetInstance().NotifyActivity();
                } else {
                    ESP_LOGW(kTag, "EVT_MOTION invalid kind=%u", static_cast<unsigned>(evt.kind));
                }
            }
            break;

        case BUNO_MSG_EVT_EDGE:
            if (hdr.len == sizeof(buno_msg_evt_edge_t)) {
                buno_msg_evt_edge_t evt{};
                std::memcpy(&evt, payload, sizeof(evt));
                uint32_t now = UptimeMs();
                {
                    std::lock_guard<std::mutex> lock(sensor_mutex_);
                    sensors_.edge_seen = true;
                    sensors_.edge_mask = static_cast<uint8_t>(evt.sensor_mask & 0x0Fu);
                    sensors_.edge_seen_ms = now;
                    sensors_.events_rx++;
                }
                ESP_LOGI(kTag, "EVT_EDGE lost_mask=0x%02X",
                         static_cast<unsigned>(evt.sensor_mask & 0x0Fu));
                LightMonitor::GetInstance().NotifyActivity();
            }
            break;

        case BUNO_MSG_EVT_OBSTACLE:
            if (hdr.len == sizeof(buno_msg_evt_obstacle_t)) {
                buno_msg_evt_obstacle_t evt{};
                std::memcpy(&evt, payload, sizeof(evt));
                uint32_t now = UptimeMs();
                {
                    std::lock_guard<std::mutex> lock(sensor_mutex_);
                    sensors_.obstacle_seen = true;
                    sensors_.obstacle_mm = evt.distance_mm;
                    sensors_.obstacle_seen_ms = now;
                    sensors_.events_rx++;
                }
                ESP_LOGI(kTag, "EVT_OBSTACLE distance_mm=%u",
                         static_cast<unsigned>(evt.distance_mm));
                LightMonitor::GetInstance().NotifyActivity();
            }
            break;

        case BUNO_MSG_ENV_DATA:
            if (hdr.len == sizeof(buno_msg_env_data_t)) {
                buno_msg_env_data_t env{};
                std::memcpy(&env, payload, sizeof(env));
                uint32_t now = UptimeMs();
                std::lock_guard<std::mutex> lock(sensor_mutex_);
                sensors_.env_seen = true;
                sensors_.env_ok = env.ok != 0;
                sensors_.temp_c_x100 = env.temp_c_x100;
                sensors_.humidity_x100 = env.humidity_x100;
                sensors_.pressure_pa = env.pressure_pa;
                sensors_.env_seen_ms = now;
                ESP_LOGD(kTag, "ENV_DATA ok=%u temp_x100=%d humidity_x100=0x%04X pressure_pa=%lu",
                         static_cast<unsigned>(env.ok), static_cast<int>(env.temp_c_x100),
                         static_cast<unsigned>(env.humidity_x100),
                         static_cast<unsigned long>(env.pressure_pa));
            }
            break;

        case BUNO_MSG_ACK:
            if (hdr.len == sizeof(buno_msg_ack_t)) {
                buno_msg_ack_t ack{};
                std::memcpy(&ack, payload, sizeof(ack));
                uint32_t count = 0;
                {
                    std::lock_guard<std::mutex> lock(sensor_mutex_);
                    count = ++sensors_.ack_rx;
                }
                ESP_LOGD(kTag, "ACK seq=%u code=%u (#%lu)",
                         static_cast<unsigned>(ack.ack_seq), static_cast<unsigned>(ack.code),
                         static_cast<unsigned long>(count));
            }
            break;

        case BUNO_MSG_NACK:
            if (hdr.len == sizeof(buno_msg_nack_t)) {
                buno_msg_nack_t nack{};
                std::memcpy(&nack, payload, sizeof(nack));
                {
                    std::lock_guard<std::mutex> lock(sensor_mutex_);
                    sensors_.nack_rx++;
                }
                ESP_LOGW(kTag, "NACK seq=%u code=%u",
                         static_cast<unsigned>(nack.nack_seq), static_cast<unsigned>(nack.code));
            }
            break;

        case BUNO_MSG_SOUND_REQ:
            if (hdr.len == sizeof(buno_msg_sound_req_t)) {
                buno_msg_sound_req_t sound{};
                std::memcpy(&sound, payload, sizeof(sound));
                if (!SoundIdIsValid(sound.sound_id) || sound.volume > 100u) {
                    ESP_LOGW(kTag, "Ignoring invalid SOUND_REQ id=%u volume=%u",
                             static_cast<unsigned>(sound.sound_id),
                             static_cast<unsigned>(sound.volume));
                } else if (!SoundPlayer::GetInstance().Enqueue(sound.sound_id, sound.volume)) {
                    ESP_LOGW(kTag, "Could not queue SOUND_REQ id=%u",
                             static_cast<unsigned>(sound.sound_id));
                }
            } else {
                ESP_LOGW(kTag, "Ignoring malformed SOUND_REQ length=%u",
                         static_cast<unsigned>(hdr.len));
            }
            break;

        default:
            break;
    }
}

void Link::RxTask() {
    uint8_t rx_chunk[128];
    size_t frame_pos = 0;

    while (true) {
        int n = uart_read_bytes(BUNO_LINK_UART, rx_chunk, sizeof(rx_chunk), pdMS_TO_TICKS(20));
        for (int i = 0; i < n; ++i) {
            uint8_t b = rx_chunk[i];
            if (b == BUNO_FRAME_DELIMITER) {
                if (frame_pos > 0) {
                    buno_frame_hdr_t hdr{};
                    if (buno_frame_decode_with_scratch(
                            rx_frame_buf_, frame_pos, &hdr,
                            rx_payload_buf_, sizeof(rx_payload_buf_),
                            rx_raw_buf_, sizeof(rx_raw_buf_))) {
                        HandleFrame(hdr, rx_payload_buf_);
                    } else {
                        crc_errors_++;
                    }
                    frame_pos = 0;
                }
            } else if (frame_pos < sizeof(rx_frame_buf_)) {
                rx_frame_buf_[frame_pos++] = b;
            } else {
                frame_pos = 0;
                crc_errors_++;
            }
        }
    }
}

void Link::TxTask() {
    SendHello();
    TickType_t last_wake = xTaskGetTickCount();
    const uint32_t hb_ticks = BUNO_MOUTH_LEVEL_HZ / BUNO_HEARTBEAT_HZ;
    const uint32_t ping_ticks = BUNO_MOUTH_LEVEL_HZ * 5u;
    const uint32_t hello_ticks = BUNO_MOUTH_LEVEL_HZ * 10u;
    uint32_t ticks = 0;

    while (true) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1000 / BUNO_MOUTH_LEVEL_HZ));
        ticks++;
        uint32_t now_ms = UptimeMs();

        bool speaking = false;
        uint8_t level = 0;
        int64_t level_ms = 0;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            speaking = desired_.speaking != 0;
            level = audio_level_;
            level_ms = audio_level_ms_;
        }

        /* Edge-triggered speaking state transition. */
        uint8_t speaking_u8 = speaking ? 1 : 0;
        if (speaking_u8 != last_sent_speaking_) {
            last_sent_speaking_ = speaking_u8;
            SendSpeakingState(speaking_u8);
        }

        /* 30 Hz lip-sync stream while speaking; stale audio >100 ms closes mouth. */
        if (speaking) {
            bool fresh = level_ms > 0 &&
                         (static_cast<int64_t>(now_ms) - level_ms) <= BUNO_MOUTH_STALE_MS;
            SendMouthLevel(fresh ? level : 0, static_cast<uint16_t>(now_ms & 0xFFFFu));
        }

        /* 5 Hz heartbeat. */
        if (ticks % hb_ticks == 0u) {
            SendHeartbeat();
            MoodEngine::GetInstance().Tick(now_ms);
        }

        /* Level-triggered desired state repeat at 1 Hz (Sync Rule 2). */
        if (ticks % BUNO_MOUTH_LEVEL_HZ == 0u) {
            DesiredBodyState snap;
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                snap = desired_;
            }
            buno_msg_expr_set_t expr = {
                .base = snap.expr_base,
                .intensity = snap.expr_intensity,
                .modifier = snap.expr_modifier,
                .hold_ms = 0,
            };
            SendFrame(BUNO_MSG_EXPR_SET, 0, &expr, sizeof(expr));
        }

        /* Clock offset PING every 5 seconds. */
        if (ticks % ping_ticks == 0u) {
            SendPing();
        }

        if (!connected_ && (ticks % hello_ticks == 0u)) {
            SendHello();
        }

        if (ever_connected_) {
            int64_t silent_ms = static_cast<int64_t>(now_ms) - last_rx_ms_;
            if (silent_ms > BUNO_MIND_WARN_TIMEOUT_MS) {
                if (connected_ || !warn_logged_) {
                    connected_ = false;
                    warn_logged_ = true;
                    ESP_LOGW(kTag, "ESP-B link lost (%lld ms) -> retrying HELLO",
                             static_cast<long long>(silent_ms));
                    SendHello();
                }
            }
            if (silent_ms > BUNO_RESET_SILENCE_MS && !reset_sent_for_outage_) {
                reset_sent_for_outage_ = true;
                PulseBodyReset();
            }
        }
    }
}

}  // namespace buno
