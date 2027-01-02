#include "link.h"

#include <string.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "board_pins.h"
#include "display.h"
#include "expression.h"
#include "link_outbox.h"
#include "protocol_gen.h"
#include "sensors.h"
#include "servo.h"
#include "tick_utils.h"

static const char *TAG = "buno_link_body";

static portMUX_TYPE s_state_mux = portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t s_tx_mutex = NULL;
static SemaphoreHandle_t s_outbox_mutex = NULL;
static buno_outbox_t s_outbox;
static buno_body_state_t s_state = {
    .expr_base = 0,
    .expr_intensity = 1,
    .expr_modifier = 0,
    .gaze_x = 0,
    .gaze_y = 0,
    .brightness_val = 80,
    .speaking = 0,
    .servo_power = BUNO_SERVO_POWER_MODE_OFF,
    .sleep_mode = BUNO_SLEEP_MODE_AWAKE,
};

static buno_lipsync_t s_lipsync;
static buno_clip_play_state_t s_clip;

static uint8_t s_fw_major = 0;
static uint8_t s_fw_minor = 6;
static uint8_t s_fw_patch = 0;

static uint16_t s_tx_seq = 1;
static volatile int64_t s_last_rx_ms = 0;
static volatile bool s_ever_connected = false;
static volatile bool s_connected = false;
static volatile bool s_proto_mismatch = false;
static volatile bool s_reset_sent_for_outage = false;

static volatile uint32_t s_rx_frames = 0;
static volatile uint32_t s_tx_frames = 0;
static volatile uint32_t s_crc_errors = 0;

static uint16_t compute_state_hash(const buno_body_state_t *st) {
    return buno_crc16_ccitt((const uint8_t *)st, sizeof(*st));
}

static uint32_t uptime_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000LL);
}

static uint8_t s_tx_wire_buf[BUNO_FRAME_MAX_WIRE_SIZE];
static uint8_t s_tx_raw_buf[BUNO_FRAME_MAX_RAW_SIZE];
static uint8_t s_rx_frame_buf[BUNO_FRAME_MAX_WIRE_SIZE];
static uint8_t s_rx_raw_buf[BUNO_FRAME_MAX_WIRE_SIZE];
static uint8_t s_rx_payload_buf[BUNO_PROTO_MAX_PAYLOAD];

static bool send_frame_locked(uint8_t type, uint8_t flags, uint16_t seq,
                              const void *payload, uint16_t len) {
    size_t wire_len = buno_frame_encode_with_scratch(
        type, flags, seq, payload, len,
        s_tx_wire_buf, sizeof(s_tx_wire_buf),
        s_tx_raw_buf, sizeof(s_tx_raw_buf));
    if (wire_len == 0) {
        return false;
    }
    uart_write_bytes(LINK_UART, s_tx_wire_buf, wire_len);
    s_tx_frames++;
    return true;
}

static void send_frame(uint8_t type, uint8_t flags, const void *payload, uint16_t len) {
    if (s_tx_mutex == NULL) {
        return;
    }
    xSemaphoreTake(s_tx_mutex, portMAX_DELAY);
    uint16_t seq = s_tx_seq++;
    (void)send_frame_locked(type, flags, seq, payload, len);
    xSemaphoreGive(s_tx_mutex);
}

static bool send_frame_explicit(uint8_t type, uint8_t flags, uint16_t seq,
                                const void *payload, uint16_t len) {
    if (s_tx_mutex == NULL) {
        return false;
    }
    xSemaphoreTake(s_tx_mutex, portMAX_DELAY);
    bool ok = send_frame_locked(type, flags, seq, payload, len);
    xSemaphoreGive(s_tx_mutex);
    return ok;
}

static bool outbox_tx_cb(void *ctx, const buno_outbox_tx_t *frame) {
    (void)ctx;
    return send_frame_explicit(frame->type, frame->flags, frame->seq,
                               frame->payload, frame->len);
}

static bool send_reliable(uint8_t type, const void *payload, uint16_t len) {
    if (len > BUNO_OUTBOX_MAX_PAYLOAD || s_outbox_mutex == NULL || s_tx_mutex == NULL) {
        return false;
    }
    xSemaphoreTake(s_outbox_mutex, portMAX_DELAY);
    xSemaphoreTake(s_tx_mutex, portMAX_DELAY);
    uint16_t seq = s_tx_seq++;
    xSemaphoreGive(s_tx_mutex);
    bool ok = buno_outbox_enqueue(&s_outbox, type, seq, payload, len,
                                  uptime_ms(), outbox_tx_cb, NULL);
    xSemaphoreGive(s_outbox_mutex);
    return ok;
}

static void outbox_clear_all(void) {
    if (s_outbox_mutex == NULL) {
        return;
    }
    xSemaphoreTake(s_outbox_mutex, portMAX_DELAY);
    buno_outbox_clear(&s_outbox);
    xSemaphoreGive(s_outbox_mutex);
}

static void send_env_data(const buno_env_sample_t *env, bool ok) {
    buno_msg_env_data_t msg = {0};
    if (ok && env != NULL && env->valid) {
        int32_t t = env->temp_c_x100;
        if (t < -32768) {
            t = -32768;
        } else if (t > 32767) {
            t = 32767;
        }
        msg.temp_c_x100 = (int16_t)t;
        msg.humidity_x100 = env->humidity_x100;
        msg.pressure_pa = env->pressure_pa;
        msg.ok = 1;
    } else {
        msg.temp_c_x100 = 0;
        msg.humidity_x100 = 0xFFFFu;
        msg.pressure_pa = 0;
        msg.ok = 0;
    }
    send_frame(BUNO_MSG_ENV_DATA, 0, &msg, sizeof(msg));
}

static void send_hello(void) {
    buno_msg_hello_t msg = {
        .proto_major = BUNO_PROTO_VERSION_MAJOR,
        .proto_minor = BUNO_PROTO_VERSION_MINOR,
        .fw_major = s_fw_major,
        .fw_minor = s_fw_minor,
        .fw_patch = s_fw_patch,
        .role = BUNO_ROLE_BODY,
        .capabilities = 0x00000001u,
    };
    send_frame(BUNO_MSG_HELLO, 0, &msg, sizeof(msg));
}

static void send_heartbeat(void) {
    buno_body_state_t snap;
    buno_link_get_state(&snap);

    buno_msg_heartbeat_t msg = {
        .uptime_ms = uptime_ms(),
        .state = s_connected ? 1 : 2,
        .flags = 0,
        .state_hash = compute_state_hash(&snap),
        .battery_mv = 0,
    };
    send_frame(BUNO_MSG_HEARTBEAT, 0, &msg, sizeof(msg));
}

void buno_link_pulse_a_reset(void) {
    ESP_LOGW(TAG, "Pulsing A_RESET (GPIO%d) open-drain LOW for 100ms", A_RESET);
    gpio_set_direction(A_RESET, GPIO_MODE_OUTPUT);
    gpio_set_level(A_RESET, 0);
    vTaskDelay((TickType_t)buno_ms_to_ticks(100u, configTICK_RATE_HZ));
    gpio_set_direction(A_RESET, GPIO_MODE_INPUT);
}

static int8_t clamp_gaze(int value) {
    if (value < -10) return -10;
    if (value > 10) return 10;
    return (int8_t)value;
}

static uint8_t clamp_brightness(int value) {
    if (value < 0) return 0;
    if (value > 100) return 100;
    return (uint8_t)value;
}

static void enter_safe_state(void) {
    gpio_set_level(SERVO_EN, 0);
    outbox_clear_all();
    portENTER_CRITICAL(&s_state_mux);
    s_state.servo_power = BUNO_SERVO_POWER_MODE_OFF;
    s_state.speaking = 0;
    s_state.sleep_mode = BUNO_SLEEP_MODE_AWAKE;
    buno_lipsync_reset(&s_lipsync);
    s_clip.active = false;
    portEXIT_CRITICAL(&s_state_mux);
    buno_servo_stop();
}

static void handle_frame(const buno_frame_hdr_t *hdr, const uint8_t *payload) {
    s_last_rx_ms = (int64_t)uptime_ms();
    s_rx_frames++;
    s_reset_sent_for_outage = false;

    if (!s_connected) {
        s_connected = true;
        s_ever_connected = true;
        ESP_LOGI(TAG, "ESP-A link UP");
    }

    if (hdr->flags & BUNO_FLAG_ACK_REQ) {
        buno_msg_ack_t ack = {.ack_seq = hdr->seq, .code = 0};
        send_frame(BUNO_MSG_ACK, 0, &ack, sizeof(ack));
    }

    switch (hdr->type) {
        case BUNO_MSG_HELLO:
            if (hdr->len == sizeof(buno_msg_hello_t)) {
                buno_msg_hello_t h;
                memcpy(&h, payload, sizeof(h));
                if (h.proto_major != BUNO_PROTO_VERSION_MAJOR) {
                    s_proto_mismatch = true;
                    ESP_LOGE(TAG, "Protocol major mismatch: peer=%u.%u local=%u.%u",
                             h.proto_major, h.proto_minor,
                             BUNO_PROTO_VERSION_MAJOR, BUNO_PROTO_VERSION_MINOR);
                } else {
                    s_proto_mismatch = false;
                    ESP_LOGI(TAG, "HELLO from role=%u fw=%u.%u.%u proto=%u.%u",
                             h.role, h.fw_major, h.fw_minor, h.fw_patch,
                             h.proto_major, h.proto_minor);
                }
                send_hello();
            }
            break;

        case BUNO_MSG_PING:
            if (hdr->len == sizeof(buno_msg_ping_t)) {
                buno_msg_ping_t p;
                memcpy(&p, payload, sizeof(p));
                buno_msg_pong_t pong = {.t0_ms = p.t0_ms, .t1_ms = uptime_ms()};
                send_frame(BUNO_MSG_PONG, 0, &pong, sizeof(pong));
            }
            break;

        case BUNO_MSG_EXPR_SET:
            if (hdr->len == sizeof(buno_msg_expr_set_t)) {
                buno_msg_expr_set_t m;
                memcpy(&m, payload, sizeof(m));
                if (!buno_expr_valid_base(m.base) ||
                    !buno_expr_valid_intensity(m.intensity) ||
                    !buno_expr_valid_modifier(m.modifier)) {
                    ESP_LOGW(TAG, "Ignoring invalid EXPR_SET base=%u intensity=%u modifier=%u",
                             (unsigned)m.base, (unsigned)m.intensity, (unsigned)m.modifier);
                    break;
                }
                portENTER_CRITICAL(&s_state_mux);
                s_state.expr_base = m.base;
                s_state.expr_intensity = m.intensity;
                s_state.expr_modifier = m.modifier;
                portEXIT_CRITICAL(&s_state_mux);
            }
            break;

        case BUNO_MSG_CLIP_PLAY:
            if (hdr->len == sizeof(buno_msg_clip_play_t)) {
                buno_msg_clip_play_t m;
                memcpy(&m, payload, sizeof(m));
                if (m.clip_id == 0u) {
                    portENTER_CRITICAL(&s_state_mux);
                    s_clip.active = false;
                    portEXIT_CRITICAL(&s_state_mux);
                    break;
                }
                if (!buno_expr_valid_intensity(m.intensity) || m.loop > 1u) {
                    ESP_LOGW(TAG, "Ignoring invalid CLIP_PLAY id=%u loop=%u intensity=%u",
                             (unsigned)m.clip_id, (unsigned)m.loop, (unsigned)m.intensity);
                    break;
                }
                const buno_clip_t *clip = buno_clips_find(m.clip_id);
                if (clip == NULL) {
                    ESP_LOGW(TAG, "Ignoring unknown CLIP_PLAY id=%u (catalog=%u)",
                             (unsigned)m.clip_id, (unsigned)buno_clips_count());
                    break;
                }
                if (clip->sound_id == 0u || clip->sound_id > BUNO_SOUND_ID_COUNT) {
                    ESP_LOGE(TAG, "Clip %u has invalid sound_id=%u",
                             (unsigned)m.clip_id, (unsigned)clip->sound_id);
                    break;
                }
                uint32_t now_ms = uptime_ms();
                portENTER_CRITICAL(&s_state_mux);
                s_clip.active = true;
                s_clip.clip_id = m.clip_id;
                s_clip.loop = m.loop ? 1u : 0u;
                s_clip.intensity = m.intensity;
                s_clip.start_ms = now_ms;
                portEXIT_CRITICAL(&s_state_mux);
                buno_link_send_sound_req(clip->sound_id, (uint8_t)(m.intensity * 25u));
            }
            break;

        case BUNO_MSG_GAZE_SET:
            if (hdr->len == sizeof(buno_msg_gaze_set_t)) {
                buno_msg_gaze_set_t m;
                memcpy(&m, payload, sizeof(m));
                portENTER_CRITICAL(&s_state_mux);
                s_state.gaze_x = clamp_gaze(m.x);
                s_state.gaze_y = clamp_gaze(m.y);
                portEXIT_CRITICAL(&s_state_mux);
            }
            break;

        case BUNO_MSG_BRIGHTNESS:
            if (hdr->len == sizeof(buno_msg_brightness_t)) {
                buno_msg_brightness_t m;
                memcpy(&m, payload, sizeof(m));
                uint8_t val = clamp_brightness((int)m.value);
                portENTER_CRITICAL(&s_state_mux);
                s_state.brightness_val = val;
                portEXIT_CRITICAL(&s_state_mux);
            }
            break;

        case BUNO_MSG_MOVE:
            if (hdr->len == sizeof(buno_msg_move_t)) {
                buno_msg_move_t m;
                memcpy(&m, payload, sizeof(m));
                if (m.cmd == BUNO_MOVE_CMD_TWITCH) {
                    buno_servo_startle_twitch();
                } else if (m.cmd == BUNO_MOVE_CMD_STOP) {
                    buno_servo_stop();
                }
                /* FORWARD/BACKWARD/LEFT/RIGHT walking gaits are deferred to M9. */
            }
            break;

        case BUNO_MSG_MOUTH_LEVEL:
            if (hdr->len == sizeof(buno_msg_mouth_level_t)) {
                buno_msg_mouth_level_t m;
                memcpy(&m, payload, sizeof(m));
                uint32_t now_ms = uptime_ms();
                portENTER_CRITICAL(&s_state_mux);
                buno_lipsync_on_frame(&s_lipsync, m.level, m.ts_ms, now_ms);
                portEXIT_CRITICAL(&s_state_mux);
            }
            break;

        case BUNO_MSG_SPEAKING_STATE:
            if (hdr->len == sizeof(buno_msg_speaking_state_t)) {
                buno_msg_speaking_state_t m;
                memcpy(&m, payload, sizeof(m));
                if (m.speaking > 1u) {
                    break;
                }
                portENTER_CRITICAL(&s_state_mux);
                if (s_state.speaking != m.speaking) {
                    buno_lipsync_reset(&s_lipsync);
                }
                s_state.speaking = m.speaking;
                portEXIT_CRITICAL(&s_state_mux);
            }
            break;

        case BUNO_MSG_STATE_SYNC:
            if (hdr->len == sizeof(buno_msg_state_sync_t)) {
                buno_msg_state_sync_t m;
                memcpy(&m, payload, sizeof(m));
                bool expr_ok = buno_expr_valid_base(m.expr_base) &&
                               buno_expr_valid_intensity(m.expr_intensity) &&
                               buno_expr_valid_modifier(m.expr_modifier);
                uint8_t speaking = m.speaking ? 1u : 0u;
                uint8_t brightness_val = clamp_brightness((int)m.brightness_val);
                portENTER_CRITICAL(&s_state_mux);
                if (expr_ok) {
                    s_state.expr_base = m.expr_base;
                    s_state.expr_intensity = m.expr_intensity;
                    s_state.expr_modifier = m.expr_modifier;
                }
                s_state.gaze_x = clamp_gaze(m.gaze_x);
                s_state.gaze_y = clamp_gaze(m.gaze_y);
                s_state.brightness_val = brightness_val;
                if (s_state.speaking != speaking) {
                    buno_lipsync_reset(&s_lipsync);
                }
                s_state.speaking = speaking;
                if (m.servo_power < BUNO_SERVO_POWER_MODE_COUNT) {
                    s_state.servo_power = m.servo_power;
                }
                if (m.sleep_mode < BUNO_SLEEP_MODE_COUNT) {
                    s_state.sleep_mode = m.sleep_mode;
                }
                portEXIT_CRITICAL(&s_state_mux);
            }
            break;

        case BUNO_MSG_SLEEP_CMD:
            if (hdr->len == sizeof(buno_msg_sleep_cmd_t)) {
                buno_msg_sleep_cmd_t m;
                memcpy(&m, payload, sizeof(m));
                if (m.mode < BUNO_SLEEP_MODE_COUNT) {
                    portENTER_CRITICAL(&s_state_mux);
                    s_state.sleep_mode = m.mode;
                    portEXIT_CRITICAL(&s_state_mux);
                    ESP_LOGI(TAG, "SLEEP_CMD mode=%u", (unsigned)m.mode);
                }
            }
            break;

        case BUNO_MSG_ACK:
            if (hdr->len == sizeof(buno_msg_ack_t)) {
                buno_msg_ack_t ack;
                memcpy(&ack, payload, sizeof(ack));
                bool matched = false;
                if (s_outbox_mutex != NULL) {
                    xSemaphoreTake(s_outbox_mutex, portMAX_DELAY);
                    matched = buno_outbox_ack(&s_outbox, ack.ack_seq);
                    xSemaphoreGive(s_outbox_mutex);
                }
                ESP_LOGD(TAG, "ACK seq=%u code=%u matched=%d",
                         (unsigned)ack.ack_seq, (unsigned)ack.code, matched ? 1 : 0);
            }
            break;

        case BUNO_MSG_NACK:
            if (hdr->len == sizeof(buno_msg_nack_t)) {
                buno_msg_nack_t nack;
                memcpy(&nack, payload, sizeof(nack));
                bool matched = false;
                if (s_outbox_mutex != NULL) {
                    xSemaphoreTake(s_outbox_mutex, portMAX_DELAY);
                    matched = buno_outbox_nack(&s_outbox, nack.nack_seq);
                    xSemaphoreGive(s_outbox_mutex);
                }
                if (matched) {
                    ESP_LOGW(TAG, "NACK seq=%u code=%u -> dropped reliable event",
                             (unsigned)nack.nack_seq, (unsigned)nack.code);
                }
            }
            break;

        case BUNO_MSG_ENV_REQ:
            if (hdr->len == sizeof(buno_msg_env_req_t)) {
                buno_msg_env_req_t req;
                memcpy(&req, payload, sizeof(req));
                buno_env_sample_t env;
                bool ok = buno_sensors_read_env(&env);
                send_env_data(&env, ok);
                ESP_LOGI(TAG, "ENV_REQ flags=0x%02X -> ENV_DATA ok=%d temp_x100=%ld pressure_pa=%lu",
                         (unsigned)req.req_flags, ok ? 1 : 0,
                         (long)env.temp_c_x100, (unsigned long)env.pressure_pa);
            }
            break;

        case BUNO_MSG_HEARTBEAT:
        default:
            break;
    }
}

static void link_rx_task(void *arg) {
    (void)arg;
    uint8_t rx_chunk[128];
    size_t frame_pos = 0;

    while (true) {
        int n = uart_read_bytes(LINK_UART, rx_chunk, sizeof(rx_chunk),
                                (TickType_t)buno_ms_to_ticks(20u, configTICK_RATE_HZ));
        for (int i = 0; i < n; ++i) {
            uint8_t b = rx_chunk[i];
            if (b == BUNO_FRAME_DELIMITER) {
                if (frame_pos > 0) {
                    buno_frame_hdr_t hdr;
                    if (buno_frame_decode_with_scratch(
                            s_rx_frame_buf, frame_pos, &hdr,
                            s_rx_payload_buf, sizeof(s_rx_payload_buf),
                            s_rx_raw_buf, sizeof(s_rx_raw_buf))) {
                        handle_frame(&hdr, s_rx_payload_buf);
                    } else {
                        s_crc_errors++;
                    }
                    frame_pos = 0;
                }
            } else if (frame_pos < sizeof(s_rx_frame_buf)) {
                s_rx_frame_buf[frame_pos++] = b;
            } else {
                frame_pos = 0;
                s_crc_errors++;
            }
        }
    }
}

static void link_tx_task(void *arg) {
    (void)arg;
    send_hello();
    uint32_t now0 = uptime_ms();
    uint32_t last_heartbeat_ms = now0;
    uint32_t last_hello_ms = now0;
    uint32_t last_env_ms = now0;
    TickType_t last_wake = xTaskGetTickCount();

    while (true) {
        vTaskDelayUntil(&last_wake, (TickType_t)buno_ms_to_ticks(20u, configTICK_RATE_HZ));
        uint32_t now = uptime_ms();

        if (s_outbox_mutex != NULL) {
            xSemaphoreTake(s_outbox_mutex, portMAX_DELAY);
            (void)buno_outbox_process(&s_outbox, now, outbox_tx_cb, NULL);
            xSemaphoreGive(s_outbox_mutex);
        }

        if ((uint32_t)(now - last_heartbeat_ms) >= (1000u / BUNO_HEARTBEAT_HZ)) {
            last_heartbeat_ms = now;
            send_heartbeat();
            if (!s_connected && (uint32_t)(now - last_hello_ms) >= 2000u) {
                last_hello_ms = now;
                send_hello();
            }

            if (s_ever_connected) {
                int64_t silent_ms = (int64_t)now - s_last_rx_ms;
                if (s_connected && silent_ms > BUNO_BODY_SAFE_TIMEOUT_MS) {
                    s_connected = false;
                    enter_safe_state();
                    ESP_LOGW(TAG, "ESP-A heartbeat lost (%lld ms) -> entered safe state",
                             (long long)silent_ms);
                }
                if (!s_connected && !s_reset_sent_for_outage &&
                    silent_ms > BUNO_RESET_SILENCE_MS) {
                    s_reset_sent_for_outage = true;
                    buno_link_pulse_a_reset();
                }
            }
        }

        if (s_connected) {
            buno_sensors_snapshot_t snap;
            if ((uint32_t)(now - last_env_ms) >= 2000u) {
                last_env_ms = now;
                buno_sensors_get_snapshot(&snap);
                send_env_data(&snap.env, snap.env.valid);
            }
        }
    }
}

void buno_link_init(uint8_t fw_major, uint8_t fw_minor, uint8_t fw_patch) {
    s_fw_major = fw_major;
    s_fw_minor = fw_minor;
    s_fw_patch = fw_patch;

    const uart_config_t uart_cfg = {
        .baud_rate = LINK_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(LINK_UART, 2048, 2048, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(LINK_UART, &uart_cfg));
    ESP_ERROR_CHECK(uart_set_pin(LINK_UART, LINK_TX, LINK_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    s_tx_mutex = xSemaphoreCreateMutex();
    configASSERT(s_tx_mutex != NULL);
    s_outbox_mutex = xSemaphoreCreateMutex();
    configASSERT(s_outbox_mutex != NULL);
    buno_outbox_init(&s_outbox);

    ESP_LOGI(TAG, "UART1 link ready (%d baud, TX=GPIO%d, RX=GPIO%d)", LINK_BAUD, LINK_TX, LINK_RX);

    xTaskCreatePinnedToCore(link_rx_task, "buno_link_rx", 4096, NULL, 5, NULL, 0);
    xTaskCreatePinnedToCore(link_tx_task, "buno_link_tx", 4096, NULL, 4, NULL, 0);
}

bool buno_link_is_connected(void) {
    return s_connected;
}

bool buno_link_ever_connected(void) {
    return s_ever_connected;
}

bool buno_link_has_proto_mismatch(void) {
    return s_proto_mismatch;
}

void buno_link_get_state(buno_body_state_t *out_state) {
    portENTER_CRITICAL(&s_state_mux);
    *out_state = s_state;
    portEXIT_CRITICAL(&s_state_mux);
}

uint8_t buno_link_get_mouth_level(uint32_t now_ms) {
    buno_body_state_t st;
    buno_lipsync_t ls;
    portENTER_CRITICAL(&s_state_mux);
    st = s_state;
    ls = s_lipsync;
    portEXIT_CRITICAL(&s_state_mux);
    if (!st.speaking) {
        return 0;
    }
    return buno_lipsync_current_level(&ls, now_ms);
}

bool buno_link_get_clip_frame(uint32_t now_ms, buno_clip_frame_t *out) {
    if (out == NULL) {
        return false;
    }
    buno_clip_play_state_t play;
    portENTER_CRITICAL(&s_state_mux);
    play = s_clip;
    portEXIT_CRITICAL(&s_state_mux);
    return buno_clips_eval_current(&play, now_ms, out);
}

void buno_link_get_stats(uint32_t *rx_frames, uint32_t *tx_frames, uint32_t *crc_errors) {
    if (rx_frames) *rx_frames = s_rx_frames;
    if (tx_frames) *tx_frames = s_tx_frames;
    if (crc_errors) *crc_errors = s_crc_errors;
}

void buno_link_send_evt_touch(uint8_t kind) {
    if (kind != BUNO_TOUCH_KIND_TAP && kind != BUNO_TOUCH_KIND_LONG &&
        kind != BUNO_TOUCH_KIND_STROKE) {
        return;
    }
    buno_msg_evt_touch_t msg = {.kind = kind};
    (void)send_reliable(BUNO_MSG_EVT_TOUCH, &msg, sizeof(msg));
}

void buno_link_send_evt_motion(uint8_t kind, uint8_t param) {
    if (kind < BUNO_MOTION_EVENT_LIFTED || kind > BUNO_MOTION_EVENT_SET_DOWN) {
        return;
    }
    buno_msg_evt_motion_t msg = {.kind = kind, .param = param};
    (void)send_reliable(BUNO_MSG_EVT_MOTION, &msg, sizeof(msg));
}

void buno_link_send_evt_edge(uint8_t sensor_mask) {
    buno_msg_evt_edge_t msg = {.sensor_mask = (uint8_t)(sensor_mask & BUNO_DROP_ALL_MASK)};
    (void)send_reliable(BUNO_MSG_EVT_EDGE, &msg, sizeof(msg));
}

void buno_link_send_evt_obstacle(uint16_t distance_mm) {
    buno_msg_evt_obstacle_t msg = {.distance_mm = distance_mm};
    (void)send_reliable(BUNO_MSG_EVT_OBSTACLE, &msg, sizeof(msg));
}

void buno_link_send_sound_req(uint16_t sound_id, uint8_t volume) {
    buno_msg_sound_req_t msg = {.sound_id = sound_id, .volume = volume};
    send_frame(BUNO_MSG_SOUND_REQ, 0, &msg, sizeof(msg));
}
