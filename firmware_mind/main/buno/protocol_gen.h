/* AUTO-GENERATED FILE — DO NOT EDIT DIRECTLY.
 * Source: shared/protocol/protocol.yaml
 * Generator: tools/gen_protocol.py
 */
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BUNO_PROTO_VERSION_MAJOR 1
#define BUNO_PROTO_VERSION_MINOR 0
#define BUNO_LINK_BAUD_RATE      921600
#define BUNO_PROTO_MAX_PAYLOAD   1024
#define BUNO_FRAME_DELIMITER     0x00u
#define BUNO_CRC16_POLY          0x1021u
#define BUNO_CRC16_INIT          0xFFFFu
#define BUNO_HEARTBEAT_HZ        5
#define BUNO_BODY_SAFE_TIMEOUT_MS 1500
#define BUNO_MIND_WARN_TIMEOUT_MS 3000
#define BUNO_RESET_SILENCE_MS    10000
#define BUNO_MOUTH_LEVEL_HZ      30
#define BUNO_MOUTH_STALE_MS      100
#define BUNO_FRAME_MAX_RAW_SIZE  (6u + BUNO_PROTO_MAX_PAYLOAD + 2u)
#define BUNO_FRAME_MAX_WIRE_SIZE (BUNO_FRAME_MAX_RAW_SIZE + (BUNO_FRAME_MAX_RAW_SIZE / 254u) + 3u)

/* Frame flags */
#define BUNO_FLAG_ACK_REQ        0x01u
#define BUNO_FLAG_IS_RETRY       0x02u

/* Message IDs */
typedef enum {
    BUNO_MSG_HELLO              = 0x01,
    BUNO_MSG_HEARTBEAT          = 0x02,
    BUNO_MSG_ACK                = 0x03,
    BUNO_MSG_NACK               = 0x04,
    BUNO_MSG_LOG                = 0x05,
    BUNO_MSG_TIME_SYNC          = 0x06,
    BUNO_MSG_CONFIG_SET         = 0x07,
    BUNO_MSG_REBOOT             = 0x08,
    BUNO_MSG_PING               = 0x09,
    BUNO_MSG_PONG               = 0x0A,
    BUNO_MSG_SOUND_REQ          = 0x16,
    BUNO_MSG_MOUTH_LEVEL        = 0x17,
    BUNO_MSG_SPEAKING_STATE     = 0x18,
    BUNO_MSG_EXPR_SET           = 0x20,
    BUNO_MSG_GAZE_SET           = 0x21,
    BUNO_MSG_OVERLAY            = 0x22,
    BUNO_MSG_BRIGHTNESS         = 0x23,
    BUNO_MSG_CLIP_PLAY          = 0x24,
    BUNO_MSG_MOVE               = 0x30,
    BUNO_MSG_POSE               = 0x31,
    BUNO_MSG_SERVO_POWER        = 0x32,
    BUNO_MSG_MOTION_STATE       = 0x33,
    BUNO_MSG_EVT_TOUCH          = 0x40,
    BUNO_MSG_EVT_MOTION         = 0x41,
    BUNO_MSG_EVT_EDGE           = 0x42,
    BUNO_MSG_EVT_OBSTACLE       = 0x43,
    BUNO_MSG_POWER              = 0x46,
    BUNO_MSG_POWER_WARN         = 0x47,
    BUNO_MSG_STATE_SYNC         = 0x48,
    BUNO_MSG_ENV_REQ            = 0x49,
    BUNO_MSG_ENV_DATA           = 0x4A,
    BUNO_MSG_SLEEP_CMD          = 0x4B,
    BUNO_MSG_FW_BEGIN           = 0x50,
    BUNO_MSG_FW_CHUNK           = 0x51,
    BUNO_MSG_FW_END             = 0x52,
    BUNO_MSG_FW_STATUS          = 0x53,
    BUNO_MSG_IMG_BEGIN          = 0x60,
    BUNO_MSG_IMG_CHUNK          = 0x61,
} buno_msg_id_t;

typedef enum {
    BUNO_ROLE_MIND = 1,
    BUNO_ROLE_BODY = 2,
    BUNO_ROLE_COUNT = 2,
} buno_role_t;

typedef enum {
    BUNO_SERVO_POWER_MODE_OFF = 0,
    BUNO_SERVO_POWER_MODE_RELAX = 1,
    BUNO_SERVO_POWER_MODE_ON = 2,
    BUNO_SERVO_POWER_MODE_COUNT = 3,
} buno_servo_power_mode_t;

typedef enum {
    BUNO_SLEEP_MODE_AWAKE = 0,
    BUNO_SLEEP_MODE_SOFT_SLEEP = 1,
    BUNO_SLEEP_MODE_COUNT = 2,
} buno_sleep_mode_t;

typedef enum {
    BUNO_MOTION_STATE_IDLE = 0,
    BUNO_MOTION_STATE_WALKING = 1,
    BUNO_MOTION_STATE_BLOCKED = 2,
    BUNO_MOTION_STATE_DOCKED = 3,
    BUNO_MOTION_STATE_COUNT = 4,
} buno_motion_state_t;

typedef enum {
    BUNO_TOUCH_KIND_TAP = 1,
    BUNO_TOUCH_KIND_LONG = 2,
    BUNO_TOUCH_KIND_STROKE = 3,
    BUNO_TOUCH_KIND_COUNT = 3,
} buno_touch_kind_t;

typedef enum {
    BUNO_MOTION_EVENT_LIFTED = 1,
    BUNO_MOTION_EVENT_SHAKE = 2,
    BUNO_MOTION_EVENT_UPSIDE_DOWN = 3,
    BUNO_MOTION_EVENT_FREE_FALL = 4,
    BUNO_MOTION_EVENT_SET_DOWN = 5,
    BUNO_MOTION_EVENT_COUNT = 5,
} buno_motion_event_t;

typedef enum {
    BUNO_SOUND_ID_HAPPY_CHIRP = 1,
    BUNO_SOUND_ID_PURR_LOVE = 2,
    BUNO_SOUND_ID_PUT_ME_DOWN = 3,
    BUNO_SOUND_ID_STARTLED = 4,
    BUNO_SOUND_ID_ANNOYED = 5,
    BUNO_SOUND_ID_RELIEVED = 6,
    BUNO_SOUND_ID_CURIOUS = 7,
    BUNO_SOUND_ID_GREETING_CHIRP = 8,
    BUNO_SOUND_ID_CURIOUS_UP = 9,
    BUNO_SOUND_ID_CURIOUS_DOWN = 10,
    BUNO_SOUND_ID_GIGGLE = 11,
    BUNO_SOUND_ID_YAWN = 12,
    BUNO_SOUND_ID_SLEEPY_SIGH = 13,
    BUNO_SOUND_ID_WAKING_CHIRP = 14,
    BUNO_SOUND_ID_DIZZY_WOBBLE = 15,
    BUNO_SOUND_ID_LOW_BATTERY_BEEP = 16,
    BUNO_SOUND_ID_CHARGING_HUM = 17,
    BUNO_SOUND_ID_THINKING_TICK = 18,
    BUNO_SOUND_ID_SURPRISED_POP = 19,
    BUNO_SOUND_ID_SAD_TONE = 20,
    BUNO_SOUND_ID_ANGRY_GROWL = 21,
    BUNO_SOUND_ID_BASHFUL_PEEP = 22,
    BUNO_SOUND_ID_BOUNCY_BOING = 23,
    BUNO_SOUND_ID_CONTENT_PURR = 24,
    BUNO_SOUND_ID_ALERT_BEEP = 25,
    BUNO_SOUND_ID_OFFLINE_TONE = 26,
    BUNO_SOUND_ID_EDGE_WARN = 27,
    BUNO_SOUND_ID_OBSTACLE_HMM = 28,
    BUNO_SOUND_ID_SHAKE_WARN = 29,
    BUNO_SOUND_ID_LIFTED_PEEP = 30,
    BUNO_SOUND_ID_SETDOWN_THUD = 31,
    BUNO_SOUND_ID_NIGHT_LULLABY = 32,
    BUNO_SOUND_ID_ELECTRIC_SHOCK = 33,
    BUNO_SOUND_ID_CRYING_WAIL = 34,
    BUNO_SOUND_ID_COUNT = 34,
} buno_sound_id_t;

typedef enum {
    BUNO_POWER_WARN_LEVEL_NOTICE_30 = 1,
    BUNO_POWER_WARN_LEVEL_LOW_20 = 2,
    BUNO_POWER_WARN_LEVEL_CRITICAL_12 = 3,
    BUNO_POWER_WARN_LEVEL_SHUTDOWN_8 = 4,
    BUNO_POWER_WARN_LEVEL_SHUTTING_DOWN = 5,
    BUNO_POWER_WARN_LEVEL_COUNT = 5,
} buno_power_warn_level_t;

typedef enum {
    BUNO_MOVE_CMD_STOP = 0,
    BUNO_MOVE_CMD_FORWARD = 1,
    BUNO_MOVE_CMD_BACKWARD = 2,
    BUNO_MOVE_CMD_LEFT = 3,
    BUNO_MOVE_CMD_RIGHT = 4,
    BUNO_MOVE_CMD_TWITCH = 5,
    BUNO_MOVE_CMD_COUNT = 6,
} buno_move_cmd_t;

typedef enum {
    BUNO_EXPR_BASE_NEUTRAL = 0,
    BUNO_EXPR_BASE_HAPPY = 1,
    BUNO_EXPR_BASE_JOY = 2,
    BUNO_EXPR_BASE_LAUGHING = 3,
    BUNO_EXPR_BASE_LOVE = 4,
    BUNO_EXPR_BASE_MISCHIEVOUS = 5,
    BUNO_EXPR_BASE_EMBARRASSED = 6,
    BUNO_EXPR_BASE_SURPRISED = 7,
    BUNO_EXPR_BASE_SHOCKED = 8,
    BUNO_EXPR_BASE_THINKING = 9,
    BUNO_EXPR_BASE_WINK = 10,
    BUNO_EXPR_BASE_SMUG = 11,
    BUNO_EXPR_BASE_PROUD = 12,
    BUNO_EXPR_BASE_CONFUSED = 13,
    BUNO_EXPR_BASE_LISTENING = 14,
    BUNO_EXPR_BASE_SAD = 15,
    BUNO_EXPR_BASE_CRYING = 16,
    BUNO_EXPR_BASE_SLEEPY = 17,
    BUNO_EXPR_BASE_ANGRY = 18,
    BUNO_EXPR_BASE_ALERT = 19,
    BUNO_EXPR_BASE_OFFLINE = 20,
    BUNO_EXPR_BASE_EXCITED = 21,
    BUNO_EXPR_BASE_SHY = 22,
    BUNO_EXPR_BASE_CURIOUS = 23,
    BUNO_EXPR_BASE_SUSPICIOUS = 24,
    BUNO_EXPR_BASE_DISAPPOINTED = 25,
    BUNO_EXPR_BASE_WORRIED = 26,
    BUNO_EXPR_BASE_SCARED = 27,
    BUNO_EXPR_BASE_ANNOYED = 28,
    BUNO_EXPR_BASE_BORED = 29,
    BUNO_EXPR_BASE_YAWN = 30,
    BUNO_EXPR_BASE_ASLEEP = 31,
    BUNO_EXPR_BASE_WAKING = 32,
    BUNO_EXPR_BASE_DIZZY = 33,
    BUNO_EXPR_BASE_LOW_BATTERY = 34,
    BUNO_EXPR_BASE_CHARGING = 35,
    BUNO_EXPR_BASE_COUNT = 36,
} buno_expr_base_t;

typedef enum {
    BUNO_EXPR_MODIFIER_NONE = 0,
    BUNO_EXPR_MODIFIER_TALKING = 1,
    BUNO_EXPR_MODIFIER_TIRED = 2,
    BUNO_EXPR_MODIFIER_BOUNCY = 3,
    BUNO_EXPR_MODIFIER_BASHFUL = 4,
    BUNO_EXPR_MODIFIER_COUNT = 5,
} buno_expr_modifier_t;

typedef struct __attribute__((packed)) {
    uint8_t type;
    uint8_t flags;
    uint16_t seq;
    uint16_t len;
} buno_frame_hdr_t;

typedef struct __attribute__((packed)) {
    uint8_t proto_major;
    uint8_t proto_minor;
    uint8_t fw_major;
    uint8_t fw_minor;
    uint8_t fw_patch;
    uint8_t role;
    uint32_t capabilities;
} buno_msg_hello_t;

typedef struct __attribute__((packed)) {
    uint32_t uptime_ms;
    uint8_t state;
    uint8_t flags;
    uint16_t state_hash;
    uint16_t battery_mv;
} buno_msg_heartbeat_t;

typedef struct __attribute__((packed)) {
    uint16_t ack_seq;
    uint8_t code;
} buno_msg_ack_t;

typedef struct __attribute__((packed)) {
    uint16_t nack_seq;
    uint8_t code;
} buno_msg_nack_t;

typedef struct __attribute__((packed)) {
    uint8_t level;
} buno_msg_log_t;

typedef struct __attribute__((packed)) {
    uint64_t epoch_s;
    int16_t tz_offset_min;
} buno_msg_time_sync_t;

typedef struct __attribute__((packed)) {
    uint8_t key;
    uint32_t value;
} buno_msg_config_set_t;

typedef struct __attribute__((packed)) {
    uint8_t reason;
} buno_msg_reboot_t;

typedef struct __attribute__((packed)) {
    uint32_t t0_ms;
} buno_msg_ping_t;

typedef struct __attribute__((packed)) {
    uint32_t t0_ms;
    uint32_t t1_ms;
} buno_msg_pong_t;

typedef struct __attribute__((packed)) {
    uint16_t sound_id;
    uint8_t volume;
} buno_msg_sound_req_t;

typedef struct __attribute__((packed)) {
    uint8_t level;
    uint16_t ts_ms;
} buno_msg_mouth_level_t;

typedef struct __attribute__((packed)) {
    uint8_t speaking;
} buno_msg_speaking_state_t;

typedef struct __attribute__((packed)) {
    uint8_t base;
    uint8_t intensity;
    uint8_t modifier;
    uint16_t hold_ms;
} buno_msg_expr_set_t;

typedef struct __attribute__((packed)) {
    int8_t x;
    int8_t y;
    uint8_t speed;
} buno_msg_gaze_set_t;

typedef struct __attribute__((packed)) {
    uint8_t overlay_type;
    int32_t value_i32;
} buno_msg_overlay_t;

typedef struct __attribute__((packed)) {
    uint8_t value;
} buno_msg_brightness_t;

typedef struct __attribute__((packed)) {
    uint16_t clip_id;
    uint8_t loop;
    uint8_t intensity;
} buno_msg_clip_play_t;

typedef struct __attribute__((packed)) {
    uint8_t cmd;
    uint8_t speed;
    uint8_t steps;
} buno_msg_move_t;

typedef struct __attribute__((packed)) {
    uint8_t pose_id;
} buno_msg_pose_t;

typedef struct __attribute__((packed)) {
    uint8_t mode;
} buno_msg_servo_power_t;

typedef struct __attribute__((packed)) {
    uint8_t state;
} buno_msg_motion_state_t;

typedef struct __attribute__((packed)) {
    uint8_t kind;
} buno_msg_evt_touch_t;

typedef struct __attribute__((packed)) {
    uint8_t kind;
    uint8_t param;
} buno_msg_evt_motion_t;

typedef struct __attribute__((packed)) {
    uint8_t sensor_mask;
} buno_msg_evt_edge_t;

typedef struct __attribute__((packed)) {
    uint16_t distance_mm;
} buno_msg_evt_obstacle_t;

typedef struct __attribute__((packed)) {
    uint16_t vbat_mv;
    int16_t current_ma;
    uint8_t soc_pct;
    uint8_t flags;
    int16_t temp_c_x10;
} buno_msg_power_t;

typedef struct __attribute__((packed)) {
    uint8_t level;
    uint8_t reason;
} buno_msg_power_warn_t;

typedef struct __attribute__((packed)) {
    uint8_t expr_base;
    uint8_t expr_intensity;
    uint8_t expr_modifier;
    int8_t gaze_x;
    int8_t gaze_y;
    uint8_t brightness_val;
    uint8_t speaking;
    uint8_t servo_power;
    uint8_t sleep_mode;
} buno_msg_state_sync_t;

typedef struct __attribute__((packed)) {
    uint8_t req_flags;
} buno_msg_env_req_t;

typedef struct __attribute__((packed)) {
    int16_t temp_c_x100;
    uint16_t humidity_x100;
    uint32_t pressure_pa;
    uint8_t ok;
} buno_msg_env_data_t;

typedef struct __attribute__((packed)) {
    uint8_t mode;
} buno_msg_sleep_cmd_t;

typedef struct __attribute__((packed)) {
    uint32_t image_size;
    uint16_t chunk_size;
} buno_msg_fw_begin_t;

typedef struct __attribute__((packed)) {
    uint32_t offset;
} buno_msg_fw_chunk_t;

typedef struct __attribute__((packed)) {
    uint32_t total_crc32;
} buno_msg_fw_end_t;

typedef struct __attribute__((packed)) {
    uint8_t status;
    uint8_t progress_pct;
    uint8_t error_code;
} buno_msg_fw_status_t;

typedef struct __attribute__((packed)) {
    uint16_t width;
    uint16_t height;
    uint8_t format;
    uint32_t total_bytes;
} buno_msg_img_begin_t;

typedef struct __attribute__((packed)) {
    uint32_t offset;
} buno_msg_img_chunk_t;

static inline uint16_t buno_crc16_ccitt(const uint8_t *data, size_t len) {
    uint16_t crc = BUNO_CRC16_INIT;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint16_t)data[i] << 8;
        for (int b = 0; b < 8; ++b) {
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ BUNO_CRC16_POLY) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

static inline size_t buno_cobs_encode(const uint8_t *src, size_t len, uint8_t *dst) {
    size_t read_idx = 0;
    size_t write_idx = 1;
    size_t code_idx = 0;
    uint8_t code = 1;
    while (read_idx < len) {
        if (src[read_idx] == 0) {
            dst[code_idx] = code;
            code = 1;
            code_idx = write_idx++;
            read_idx++;
        } else {
            dst[write_idx++] = src[read_idx++];
            code++;
            if (code == 0xFF) {
                dst[code_idx] = code;
                code = 1;
                code_idx = write_idx++;
            }
        }
    }
    dst[code_idx] = code;
    return write_idx;
}

static inline size_t buno_cobs_decode(const uint8_t *src, size_t len, uint8_t *dst) {
    size_t read_idx = 0;
    size_t write_idx = 0;
    while (read_idx < len) {
        uint8_t code = src[read_idx];
        if (code == 0 || read_idx + code > len) {
            return 0;
        }
        read_idx++;
        for (uint8_t i = 1; i < code; ++i) {
            dst[write_idx++] = src[read_idx++];
        }
        if (code < 0xFF && read_idx < len) {
            dst[write_idx++] = 0;
        }
    }
    return write_idx;
}

static inline size_t buno_frame_encode_with_scratch(
    uint8_t type,
    uint8_t flags,
    uint16_t seq,
    const void *payload,
    uint16_t len,
    uint8_t *out_wire,
    size_t out_cap,
    uint8_t *raw_scratch,
    size_t scratch_cap
) {
    if (out_wire == NULL || raw_scratch == NULL || len > BUNO_PROTO_MAX_PAYLOAD) {
        return 0;
    }
    if (len > 0 && payload == NULL) {
        return 0;
    }
    size_t raw_len = sizeof(buno_frame_hdr_t) + (size_t)len + 2u;
    if (scratch_cap < raw_len) {
        return 0;
    }
    size_t max_cobs = raw_len + (raw_len / 254u) + 2u;
    if (out_cap < max_cobs + 1u) {
        return 0;
    }
    buno_frame_hdr_t hdr = {
        .type = type,
        .flags = flags,
        .seq = seq,
        .len = len,
    };
    memcpy(raw_scratch, &hdr, sizeof(hdr));
    if (len > 0) {
        memcpy(raw_scratch + sizeof(hdr), payload, len);
    }
    uint16_t crc = buno_crc16_ccitt(raw_scratch, sizeof(hdr) + (size_t)len);
    raw_scratch[sizeof(hdr) + (size_t)len] = (uint8_t)(crc & 0xFFu);
    raw_scratch[sizeof(hdr) + (size_t)len + 1u] = (uint8_t)((crc >> 8) & 0xFFu);
    size_t cobs_len = buno_cobs_encode(raw_scratch, raw_len, out_wire);
    out_wire[cobs_len++] = BUNO_FRAME_DELIMITER;
    return cobs_len;
}

static inline size_t buno_frame_encode(
    uint8_t type,
    uint8_t flags,
    uint16_t seq,
    const void *payload,
    uint16_t len,
    uint8_t *out_wire,
    size_t out_cap
) {
    uint8_t raw[BUNO_FRAME_MAX_RAW_SIZE];
    return buno_frame_encode_with_scratch(type, flags, seq, payload, len, out_wire, out_cap, raw, sizeof(raw));
}

static inline bool buno_frame_decode_with_scratch(
    const uint8_t *cobs_buf,
    size_t cobs_len,
    buno_frame_hdr_t *out_hdr,
    uint8_t *out_payload,
    size_t payload_cap,
    uint8_t *raw_scratch,
    size_t scratch_cap
) {
    if (cobs_buf == NULL || out_hdr == NULL || raw_scratch == NULL || cobs_len == 0 || cobs_len > BUNO_FRAME_MAX_WIRE_SIZE || scratch_cap < cobs_len) {
        return false;
    }
    size_t raw_len = buno_cobs_decode(cobs_buf, cobs_len, raw_scratch);
    if (raw_len < sizeof(buno_frame_hdr_t) + 2u) {
        return false;
    }
    size_t body_len = raw_len - 2u;
    uint16_t expected_crc = (uint16_t)raw_scratch[body_len] | ((uint16_t)raw_scratch[body_len + 1u] << 8);
    uint16_t actual_crc = buno_crc16_ccitt(raw_scratch, body_len);
    if (expected_crc != actual_crc) {
        return false;
    }
    buno_frame_hdr_t hdr;
    memcpy(&hdr, raw_scratch, sizeof(hdr));
    if (hdr.len > BUNO_PROTO_MAX_PAYLOAD || (sizeof(hdr) + (size_t)hdr.len) != body_len) {
        return false;
    }
    if (hdr.len > 0) {
        if (out_payload == NULL || hdr.len > payload_cap) {
            return false;
        }
        memcpy(out_payload, raw_scratch + sizeof(hdr), hdr.len);
    }
    *out_hdr = hdr;
    return true;
}

static inline bool buno_frame_decode(
    const uint8_t *cobs_buf,
    size_t cobs_len,
    buno_frame_hdr_t *out_hdr,
    uint8_t *out_payload,
    size_t payload_cap
) {
    uint8_t raw[BUNO_FRAME_MAX_WIRE_SIZE];
    return buno_frame_decode_with_scratch(cobs_buf, cobs_len, out_hdr, out_payload, payload_cap, raw, sizeof(raw));
}

#ifdef __cplusplus
}
#endif
