"""AUTO-GENERATED FILE — DO NOT EDIT DIRECTLY.
Source: shared/protocol/protocol.yaml
Generator: tools/gen_protocol.py
"""

from __future__ import annotations
from dataclasses import dataclass
import struct
from typing import ClassVar

PROTO_VERSION_MAJOR = 1
PROTO_VERSION_MINOR = 0
LINK_BAUD_RATE = 921600
MAX_PAYLOAD = 1024
FRAME_DELIMITER = 0x00
CRC_POLY = 0x1021
CRC_INIT = 0xFFFF
HEARTBEAT_HZ = 5
BODY_SAFE_TIMEOUT_MS = 1500
MIND_WARN_TIMEOUT_MS = 3000
RESET_SILENCE_MS = 10000
MOUTH_LEVEL_HZ = 30
MOUTH_STALE_MS = 100

FLAG_ACK_REQ = 0x01
FLAG_IS_RETRY = 0x02

class Role:
    MIND = 1
    BODY = 2
    COUNT = 2

class ServoPowerMode:
    OFF = 0
    RELAX = 1
    ON = 2
    COUNT = 3

class SleepMode:
    AWAKE = 0
    SOFT_SLEEP = 1
    COUNT = 2

class MotionState:
    IDLE = 0
    WALKING = 1
    BLOCKED = 2
    DOCKED = 3
    COUNT = 4

class TouchKind:
    TAP = 1
    LONG = 2
    STROKE = 3
    COUNT = 3

class MotionEvent:
    LIFTED = 1
    SHAKE = 2
    UPSIDE_DOWN = 3
    FREE_FALL = 4
    SET_DOWN = 5
    COUNT = 5

class SoundId:
    HAPPY_CHIRP = 1
    PURR_LOVE = 2
    PUT_ME_DOWN = 3
    STARTLED = 4
    ANNOYED = 5
    RELIEVED = 6
    CURIOUS = 7
    GREETING_CHIRP = 8
    CURIOUS_UP = 9
    CURIOUS_DOWN = 10
    GIGGLE = 11
    YAWN = 12
    SLEEPY_SIGH = 13
    WAKING_CHIRP = 14
    DIZZY_WOBBLE = 15
    LOW_BATTERY_BEEP = 16
    CHARGING_HUM = 17
    THINKING_TICK = 18
    SURPRISED_POP = 19
    SAD_TONE = 20
    ANGRY_GROWL = 21
    BASHFUL_PEEP = 22
    BOUNCY_BOING = 23
    CONTENT_PURR = 24
    ALERT_BEEP = 25
    OFFLINE_TONE = 26
    EDGE_WARN = 27
    OBSTACLE_HMM = 28
    SHAKE_WARN = 29
    LIFTED_PEEP = 30
    SETDOWN_THUD = 31
    NIGHT_LULLABY = 32
    ELECTRIC_SHOCK = 33
    CRYING_WAIL = 34
    COUNT = 34

class PowerWarnLevel:
    NOTICE_30 = 1
    LOW_20 = 2
    CRITICAL_12 = 3
    SHUTDOWN_8 = 4
    SHUTTING_DOWN = 5
    COUNT = 5

class MoveCmd:
    STOP = 0
    FORWARD = 1
    BACKWARD = 2
    LEFT = 3
    RIGHT = 4
    TWITCH = 5
    COUNT = 6

class ExprBase:
    NEUTRAL = 0
    HAPPY = 1
    JOY = 2
    LAUGHING = 3
    LOVE = 4
    MISCHIEVOUS = 5
    EMBARRASSED = 6
    SURPRISED = 7
    SHOCKED = 8
    THINKING = 9
    WINK = 10
    SMUG = 11
    PROUD = 12
    CONFUSED = 13
    LISTENING = 14
    SAD = 15
    CRYING = 16
    SLEEPY = 17
    ANGRY = 18
    ALERT = 19
    OFFLINE = 20
    EXCITED = 21
    SHY = 22
    CURIOUS = 23
    SUSPICIOUS = 24
    DISAPPOINTED = 25
    WORRIED = 26
    SCARED = 27
    ANNOYED = 28
    BORED = 29
    YAWN = 30
    ASLEEP = 31
    WAKING = 32
    DIZZY = 33
    LOW_BATTERY = 34
    CHARGING = 35
    COUNT = 36

class ExprModifier:
    NONE = 0
    TALKING = 1
    TIRED = 2
    BOUNCY = 3
    BASHFUL = 4
    COUNT = 5

class MsgId:
    HELLO = 0x01
    HEARTBEAT = 0x02
    ACK = 0x03
    NACK = 0x04
    LOG = 0x05
    TIME_SYNC = 0x06
    CONFIG_SET = 0x07
    REBOOT = 0x08
    PING = 0x09
    PONG = 0x0A
    SOUND_REQ = 0x16
    MOUTH_LEVEL = 0x17
    SPEAKING_STATE = 0x18
    EXPR_SET = 0x20
    GAZE_SET = 0x21
    OVERLAY = 0x22
    BRIGHTNESS = 0x23
    CLIP_PLAY = 0x24
    MOVE = 0x30
    POSE = 0x31
    SERVO_POWER = 0x32
    MOTION_STATE = 0x33
    EVT_TOUCH = 0x40
    EVT_MOTION = 0x41
    EVT_EDGE = 0x42
    EVT_OBSTACLE = 0x43
    POWER = 0x46
    POWER_WARN = 0x47
    STATE_SYNC = 0x48
    ENV_REQ = 0x49
    ENV_DATA = 0x4A
    SLEEP_CMD = 0x4B
    FW_BEGIN = 0x50
    FW_CHUNK = 0x51
    FW_END = 0x52
    FW_STATUS = 0x53
    IMG_BEGIN = 0x60
    IMG_CHUNK = 0x61

MSG_SPECS = {
    0x01: ('HELLO', '<BBBBBBI', ['proto_major', 'proto_minor', 'fw_major', 'fw_minor', 'fw_patch', 'role', 'capabilities'], False),
    0x02: ('HEARTBEAT', '<IBBHH', ['uptime_ms', 'state', 'flags', 'state_hash', 'battery_mv'], False),
    0x03: ('ACK', '<HB', ['ack_seq', 'code'], False),
    0x04: ('NACK', '<HB', ['nack_seq', 'code'], False),
    0x05: ('LOG', '<B', ['level'], True),
    0x06: ('TIME_SYNC', '<Qh', ['epoch_s', 'tz_offset_min'], False),
    0x07: ('CONFIG_SET', '<BI', ['key', 'value'], False),
    0x08: ('REBOOT', '<B', ['reason'], False),
    0x09: ('PING', '<I', ['t0_ms'], False),
    0x0A: ('PONG', '<II', ['t0_ms', 't1_ms'], False),
    0x16: ('SOUND_REQ', '<HB', ['sound_id', 'volume'], False),
    0x17: ('MOUTH_LEVEL', '<BH', ['level', 'ts_ms'], False),
    0x18: ('SPEAKING_STATE', '<B', ['speaking'], False),
    0x20: ('EXPR_SET', '<BBBH', ['base', 'intensity', 'modifier', 'hold_ms'], False),
    0x21: ('GAZE_SET', '<bbB', ['x', 'y', 'speed'], False),
    0x22: ('OVERLAY', '<Bi', ['overlay_type', 'value_i32'], True),
    0x23: ('BRIGHTNESS', '<B', ['value'], False),
    0x24: ('CLIP_PLAY', '<HBB', ['clip_id', 'loop', 'intensity'], False),
    0x30: ('MOVE', '<BBB', ['cmd', 'speed', 'steps'], False),
    0x31: ('POSE', '<B', ['pose_id'], False),
    0x32: ('SERVO_POWER', '<B', ['mode'], False),
    0x33: ('MOTION_STATE', '<B', ['state'], False),
    0x40: ('EVT_TOUCH', '<B', ['kind'], False),
    0x41: ('EVT_MOTION', '<BB', ['kind', 'param'], False),
    0x42: ('EVT_EDGE', '<B', ['sensor_mask'], False),
    0x43: ('EVT_OBSTACLE', '<H', ['distance_mm'], False),
    0x46: ('POWER', '<HhBBh', ['vbat_mv', 'current_ma', 'soc_pct', 'flags', 'temp_c_x10'], False),
    0x47: ('POWER_WARN', '<BB', ['level', 'reason'], False),
    0x48: ('STATE_SYNC', '<BBBbbBBBB', ['expr_base', 'expr_intensity', 'expr_modifier', 'gaze_x', 'gaze_y', 'brightness_val', 'speaking', 'servo_power', 'sleep_mode'], False),
    0x49: ('ENV_REQ', '<B', ['req_flags'], False),
    0x4A: ('ENV_DATA', '<hHIB', ['temp_c_x100', 'humidity_x100', 'pressure_pa', 'ok'], False),
    0x4B: ('SLEEP_CMD', '<B', ['mode'], False),
    0x50: ('FW_BEGIN', '<IH', ['image_size', 'chunk_size'], False),
    0x51: ('FW_CHUNK', '<I', ['offset'], True),
    0x52: ('FW_END', '<I', ['total_crc32'], False),
    0x53: ('FW_STATUS', '<BBB', ['status', 'progress_pct', 'error_code'], False),
    0x60: ('IMG_BEGIN', '<HHBI', ['width', 'height', 'format', 'total_bytes'], False),
    0x61: ('IMG_CHUNK', '<I', ['offset'], True),
}

def crc16_ccitt(data: bytes) -> int:
    crc = CRC_INIT
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ CRC_POLY) & 0xFFFF if (crc & 0x8000) else (crc << 1) & 0xFFFF
    return crc

def cobs_encode(data: bytes) -> bytes:
    out = bytearray()
    code_idx = 0
    out.append(0)
    code = 1
    for b in data:
        if b == 0:
            out[code_idx] = code
            code = 1
            code_idx = len(out)
            out.append(0)
        else:
            out.append(b)
            code += 1
            if code == 0xFF:
                out[code_idx] = code
                code = 1
                code_idx = len(out)
                out.append(0)
    out[code_idx] = code
    return bytes(out)

def cobs_decode(data: bytes) -> bytes:
    out = bytearray()
    i = 0
    n = len(data)
    while i < n:
        code = data[i]
        if code == 0 or i + code > n:
            raise ValueError("Invalid COBS frame")
        i += 1
        out.extend(data[i : i + code - 1])
        i += code - 1
        if code < 0xFF and i < n:
            out.append(0)
    return bytes(out)

@dataclass
class Frame:
    msg_type: int
    flags: int
    seq: int
    payload: bytes

    HEADER_FMT: ClassVar[str] = '<BBHH'

    def encode(self) -> bytes:
        if len(self.payload) > MAX_PAYLOAD:
            raise ValueError(f"Payload too large: {len(self.payload)}")
        body = struct.pack(self.HEADER_FMT, self.msg_type, self.flags, self.seq & 0xFFFF, len(self.payload)) + self.payload
        crc = crc16_ccitt(body)
        raw = body + struct.pack('<H', crc)
        return cobs_encode(raw) + bytes([FRAME_DELIMITER])

    @classmethod
    def decode(cls, encoded_without_delim: bytes) -> 'Frame':
        raw = cobs_decode(encoded_without_delim)
        if len(raw) < 8:
            raise ValueError("Frame too short")
        body, crc_bytes = raw[:-2], raw[-2:]
        expected_crc = struct.unpack('<H', crc_bytes)[0]
        actual_crc = crc16_ccitt(body)
        if expected_crc != actual_crc:
            raise ValueError(f"CRC mismatch: expected 0x{expected_crc:04X}, got 0x{actual_crc:04X}")
        msg_type, flags, seq, plen = struct.unpack(cls.HEADER_FMT, body[:6])
        payload = body[6:]
        if plen != len(payload) or plen > MAX_PAYLOAD:
            raise ValueError("Length mismatch")
        return cls(msg_type=msg_type, flags=flags, seq=seq, payload=payload)

def pack_payload(msg_type: int, *args: object, tail: bytes = b'') -> bytes:
    _, fmt, _, var_tail = MSG_SPECS[msg_type]
    base = struct.pack(fmt, *args)
    if tail and not var_tail:
        raise ValueError("Message does not support variable tail")
    return base + tail

def unpack_payload(msg_type: int, payload: bytes) -> tuple[dict[str, object], bytes]:
    _, fmt, fields, var_tail = MSG_SPECS[msg_type]
    size = struct.calcsize(fmt)
    if len(payload) < size or (not var_tail and len(payload) != size):
        raise ValueError("Invalid payload length")
    vals = struct.unpack(fmt, payload[:size])
    return dict(zip(fields, vals)), payload[size:]
