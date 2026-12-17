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
#include "mcp_server.h"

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
        desired_.brightness_mode,
        desired_.brightness_val,
        desired_.speaking,
        desired_.servo_power,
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

void Link::SendStateSync() {
    buno_msg_state_sync_t msg{};
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        msg.expr_base = desired_.expr_base;
        msg.expr_intensity = desired_.expr_intensity;
        msg.expr_modifier = desired_.expr_modifier;
        msg.gaze_x = desired_.gaze_x;
        msg.gaze_y = desired_.gaze_y;
        msg.brightness_mode = desired_.brightness_mode;
        msg.brightness_val = desired_.brightness_val;
        msg.speaking = desired_.speaking;
        msg.servo_power = desired_.servo_power;
    }
    SendFrame(BUNO_MSG_STATE_SYNC, 0, &msg, sizeof(msg));
}

void Link::SetExpression(uint8_t base, uint8_t intensity, uint8_t modifier, uint16_t hold_ms) {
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

void Link::PulseBodyReset() {
    ESP_LOGW(kTag, "Pulsing B_RESET (GPIO%d) open-drain LOW for 100ms", BUNO_B_RESET_GPIO);
    gpio_set_direction(BUNO_B_RESET_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(BUNO_B_RESET_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_direction(BUNO_B_RESET_GPIO, GPIO_MODE_INPUT);
}

std::string Link::GetStatusJson() const {
    char buf[192];
    std::snprintf(buf, sizeof(buf),
                  "{\"connected\":%s,\"ever_connected\":%s,\"rx\":%lu,\"tx\":%lu,"
                  "\"crc_err\":%lu,\"clock_offset_ms\":%ld}",
                  connected_ ? "true" : "false",
                  ever_connected_ ? "true" : "false",
                  static_cast<unsigned long>(rx_frames_),
                  static_cast<unsigned long>(tx_frames_),
                  static_cast<unsigned long>(crc_errors_),
                  static_cast<long>(clock_offset_ms_));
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
    uint32_t ticks = 0;

    while (true) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1000 / BUNO_HEARTBEAT_HZ));
        ticks++;
        SendHeartbeat();

        /* Level-triggered desired state repeat at 1 Hz (Sync Rule 2). */
        if (ticks % BUNO_HEARTBEAT_HZ == 0u) {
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
        if (ticks % (BUNO_HEARTBEAT_HZ * 5u) == 0u) {
            SendPing();
        }

        if (!connected_ && (ticks % 10u == 0u)) {
            SendHello();
        }

        if (ever_connected_) {
            int64_t silent_ms = static_cast<int64_t>(UptimeMs()) - last_rx_ms_;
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
