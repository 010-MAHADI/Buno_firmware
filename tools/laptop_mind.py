#!/usr/bin/env python3
"""Host simulator acting as ESP-A 'Mind' for Phase 1 ESP-B body testing."""

from __future__ import annotations

import argparse
import math
import sys
import time
from buno_protocol import (
    FLAG_ACK_REQ,
    FRAME_DELIMITER,
    LINK_BAUD_RATE,
    MOUTH_LEVEL_HZ,
    Frame,
    MoveCmd,
    MsgId,
    MotionEvent,
    PROTO_VERSION_MAJOR,
    PROTO_VERSION_MINOR,
    Role,
    SleepMode,
    SoundId,
    TouchKind,
    pack_payload,
    unpack_payload,
)


def build_hello(seq: int) -> bytes:
    payload = pack_payload(
        MsgId.HELLO,
        PROTO_VERSION_MAJOR,
        PROTO_VERSION_MINOR,
        0,
        1,
        0,
        Role.MIND,
        0x00000001,
    )
    return Frame(MsgId.HELLO, 0, seq, payload).encode()


def build_heartbeat(seq: int, uptime_ms: int, state: int = 1, state_hash: int = 0) -> bytes:
    payload = pack_payload(MsgId.HEARTBEAT, uptime_ms, state, 0, state_hash, 0)
    return Frame(MsgId.HEARTBEAT, 0, seq, payload).encode()


def build_expr_set(seq: int, base: int, intensity: int = 1, modifier: int = 0, hold_ms: int = 2000) -> bytes:
    payload = pack_payload(MsgId.EXPR_SET, base, intensity, modifier, hold_ms)
    return Frame(MsgId.EXPR_SET, 0, seq, payload).encode()


def build_clip_play(seq: int, clip_id: int, loop: int = 0, intensity: int = 2) -> bytes:
    return Frame(
        MsgId.CLIP_PLAY, 0, seq,
        pack_payload(MsgId.CLIP_PLAY, clip_id, loop, intensity),
    ).encode()


def build_gaze_set(seq: int, x: int, y: int, speed: int = 50) -> bytes:
    payload = pack_payload(MsgId.GAZE_SET, x, y, speed)
    return Frame(MsgId.GAZE_SET, 0, seq, payload).encode()


def build_mouth_level(seq: int, level: int, ts_ms: int) -> bytes:
    payload = pack_payload(MsgId.MOUTH_LEVEL, max(0, min(100, level)), ts_ms & 0xFFFF)
    return Frame(MsgId.MOUTH_LEVEL, 0, seq, payload).encode()


def build_speaking_state(seq: int, speaking: bool) -> bytes:
    payload = pack_payload(MsgId.SPEAKING_STATE, 1 if speaking else 0)
    return Frame(MsgId.SPEAKING_STATE, 0, seq, payload).encode()


def build_brightness(seq: int, value: int) -> bytes:
    payload = pack_payload(MsgId.BRIGHTNESS, max(0, min(100, value)))
    return Frame(MsgId.BRIGHTNESS, 0, seq, payload).encode()


def build_sleep_cmd(seq: int, mode: int) -> bytes:
    payload = pack_payload(MsgId.SLEEP_CMD, mode)
    return Frame(MsgId.SLEEP_CMD, 0, seq, payload).encode()


def build_move(seq: int, cmd: int, speed: int = 2, steps: int = 1) -> bytes:
    payload = pack_payload(MsgId.MOVE, cmd, speed, steps)
    return Frame(MsgId.MOVE, 0, seq, payload).encode()


def build_env_req(seq: int, req_flags: int = 0) -> bytes:
    return Frame(MsgId.ENV_REQ, 0, seq, pack_payload(MsgId.ENV_REQ, req_flags & 0xFF)).encode()


def build_ack(seq: int, ack_seq: int, code: int = 0) -> bytes:
    return Frame(MsgId.ACK, 0, seq, pack_payload(MsgId.ACK, ack_seq & 0xFFFF, code & 0xFF)).encode()


def build_nack(seq: int, nack_seq: int, code: int = 0) -> bytes:
    return Frame(MsgId.NACK, 0, seq, pack_payload(MsgId.NACK, nack_seq & 0xFFFF, code & 0xFF)).encode()


TOUCH_TALK_DEBOUNCE_MS = 350


class MindSim:
    """Host model of ESP-A M3/M4 RX cache, touch-to-talk, and sound requests.

    Mirrors firmware_mind/main/buno/link.cc + touch_talk.h for protocol-level
    host tests without ESP hardware. ``handle_frame`` returns encoded replies
    (auto-ACK for ACK_REQ frames) that a serial demo or test can send back.
    """

    def __init__(self) -> None:
        self.connected = False
        self.ever_connected = False
        self._tx_seq = 100
        self.frames_rx = 0
        self.rejected = 0
        self.ack_sent = 0
        self.ack_rx = 0
        self.nack_rx = 0
        self.events_rx = 0

        self.env_seen = False
        self.env_ok = False
        self.temp_c_x100 = 0
        self.humidity_x100 = 0xFFFF
        self.pressure_pa = 0
        self.env_seen_ms = 0
        # Local ESP-A LDR state (bare LDR on GPIO10; no lux from ESP-B).
        self.light_valid = False
        self.light_raw = 0
        self.light_filtered = 0
        self.light_dark = False
        self.soft_sleep = False
        self.sleep_reason = 0
        self.touch_seen = False
        self.touch_kind = 0
        self.motion_seen = False
        self.motion_kind = 0
        self.motion_param = 0
        self.edge_seen = False
        self.edge_mask = 0
        self.obstacle_seen = False
        self.obstacle_mm = 0

        self.touch_toggles = 0
        self.last_toggle_ms: int | None = None
        self.sound_requests: list[tuple[int, int]] = []

    def _next_seq(self) -> int:
        seq = self._tx_seq
        self._tx_seq = (self._tx_seq + 1) & 0xFFFF
        return seq

    def request_env(self, req_flags: int = 0) -> bytes:
        return Frame(
            MsgId.ENV_REQ, 0, self._next_seq(), pack_payload(MsgId.ENV_REQ, req_flags & 0xFF)
        ).encode()

    def handle_frame(self, frame: Frame, now_ms: int) -> list[bytes]:
        replies: list[bytes] = []
        self.frames_rx += 1
        if not self.connected:
            self.connected = True
            self.ever_connected = True

        if frame.flags & FLAG_ACK_REQ:
            ack = Frame(MsgId.ACK, 0, self._next_seq(),
                        pack_payload(MsgId.ACK, frame.seq, 0))
            replies.append(ack.encode())
            self.ack_sent += 1

        try:
            fields, tail = unpack_payload(frame.msg_type, frame.payload)
        except ValueError:
            self.rejected += 1
            return replies
        if tail:
            self.rejected += 1
            return replies

        msg = frame.msg_type
        if msg == MsgId.EVT_TOUCH:
            kind = fields["kind"]
            if kind in (TouchKind.TAP, TouchKind.LONG, TouchKind.STROKE):
                self.touch_seen = True
                self.touch_kind = kind
                self.events_rx += 1
                if kind == TouchKind.TAP:
                    elapsed = 0xFFFFFFFF if self.last_toggle_ms is None else (now_ms - self.last_toggle_ms) & 0xFFFFFFFF
                    if self.last_toggle_ms is None or elapsed >= TOUCH_TALK_DEBOUNCE_MS:
                        self.last_toggle_ms = now_ms & 0xFFFFFFFF
                        self.touch_toggles += 1
            else:
                self.rejected += 1
        elif msg == MsgId.EVT_MOTION:
            kind = fields["kind"]
            if MotionEvent.LIFTED <= kind < MotionEvent.LIFTED + MotionEvent.COUNT:
                self.motion_seen = True
                self.motion_kind = kind
                self.motion_param = fields["param"]
                self.events_rx += 1
            else:
                self.rejected += 1
        elif msg == MsgId.EVT_EDGE:
            self.edge_seen = True
            self.edge_mask = fields["sensor_mask"] & 0x0F
            self.events_rx += 1
        elif msg == MsgId.EVT_OBSTACLE:
            self.obstacle_seen = True
            self.obstacle_mm = fields["distance_mm"]
            self.events_rx += 1
        elif msg == MsgId.ENV_DATA:
            self.env_seen = True
            self.env_ok = fields["ok"] != 0
            self.temp_c_x100 = fields["temp_c_x100"]
            self.humidity_x100 = fields["humidity_x100"]
            self.pressure_pa = fields["pressure_pa"]
            self.env_seen_ms = now_ms & 0xFFFFFFFF
        elif msg == MsgId.ACK:
            self.ack_rx += 1
        elif msg == MsgId.NACK:
            self.nack_rx += 1
        elif msg == MsgId.SOUND_REQ:
            sound_id = fields["sound_id"]
            volume = fields["volume"]
            if not 1 <= sound_id <= SoundId.COUNT or not 0 <= volume <= 100:
                self.rejected += 1
                return replies
            self.sound_requests.append((sound_id, volume))
        return replies

    def sensors_dict(self, now_ms: int) -> dict[str, object]:
        def age(seen: bool, seen_ms: int) -> int:
            return ((now_ms - seen_ms) & 0xFFFFFFFF) if seen else 0

        return {
            "connected": self.connected,
            "env": {
                "seen": self.env_seen,
                "ok": self.env_ok,
                "temp_c_x100": self.temp_c_x100,
                "humidity_available": bool(
                    self.env_seen and self.env_ok and self.humidity_x100 != 0xFFFF
                ),
                "humidity_x100": self.humidity_x100,
                "pressure_pa": self.pressure_pa,
                "age_ms": age(self.env_seen, self.env_seen_ms),
            },
            "light": {
                "valid": self.light_valid,
                "raw": self.light_raw,
                "filtered": self.light_filtered,
                "dark": self.light_dark,
                "soft_sleep": self.soft_sleep,
                "sleep_reason": self.sleep_reason,
            },
            "last_touch": {"seen": self.touch_seen, "kind": self.touch_kind},
            "last_motion": {
                "seen": self.motion_seen,
                "kind": self.motion_kind,
                "param": self.motion_param,
            },
            "last_edge": {"seen": self.edge_seen, "mask": self.edge_mask},
            "last_obstacle": {"seen": self.obstacle_seen, "distance_mm": self.obstacle_mm},
            "stats": {
                "ack_rx": self.ack_rx,
                "nack_rx": self.nack_rx,
                "events_rx": self.events_rx,
            },
        }


def build_state_sync(
    seq: int,
    expr_base: int = 0,
    expr_intensity: int = 1,
    expr_modifier: int = 0,
    gaze_x: int = 0,
    gaze_y: int = 0,
    brightness_val: int = 80,
    speaking: int = 0,
    servo_power: int = 0,
    sleep_mode: int = SleepMode.AWAKE,
) -> bytes:
    payload = pack_payload(
        MsgId.STATE_SYNC,
        expr_base,
        expr_intensity,
        expr_modifier,
        gaze_x,
        gaze_y,
        brightness_val,
        speaking,
        servo_power,
        sleep_mode,
    )
    return Frame(MsgId.STATE_SYNC, 0, seq, payload).encode()


def run_demo_serial(port: str, baud: int) -> int:
    try:
        import serial  # type: ignore
    except ImportError:
        print("pyserial is required for live UART mode: pip install -r tools/requirements.txt", file=sys.stderr)
        return 1

    seq = 1
    start = time.monotonic()
    rx_buf = bytearray()
    with serial.Serial(port, baudrate=baud, timeout=0.05) as ser:
        ser.write(build_hello(seq))
        seq += 1
        print(f"Connected to ESP-B on {port} @ {baud}. Sending 5 Hz heartbeat + M2 expression/lip-sync demo (Ctrl+C to stop).")
        last_hb = 0.0
        last_expr = 0.0
        last_mouth = 0.0
        expr_idx = 0
        speaking_until = 0.0
        speaking = False

        def next_seq() -> int:
            nonlocal seq
            value = seq
            seq = (seq + 1) & 0xFFFF
            return value

        try:
            while True:
                now = time.monotonic()
                now_ms = int((now - start) * 1000)
                if now - last_hb >= 0.2:
                    ser.write(build_heartbeat(next_seq(), now_ms))
                    last_hb = now
                if now - last_expr >= 2.0:
                    base = expr_idx % 21
                    ser.write(build_expr_set(next_seq(), base, 2, 0, 2000))
                    if not speaking and expr_idx % 3 == 2:
                        speaking = True
                        speaking_until = now + 1.6
                        ser.write(build_speaking_state(next_seq(), True))
                    expr_idx += 1
                    last_expr = now
                if speaking and now - last_mouth >= 1.0 / MOUTH_LEVEL_HZ:
                    level = int(55 + 45 * math.sin(now * 18.0))
                    ser.write(build_mouth_level(next_seq(), level, now_ms))
                    last_mouth = now
                if speaking and now >= speaking_until:
                    speaking = False
                    ser.write(build_speaking_state(next_seq(), False))

                chunk = ser.read(256)
                if chunk:
                    rx_buf.extend(chunk)
                    while FRAME_DELIMITER in rx_buf:
                        idx = rx_buf.index(FRAME_DELIMITER)
                        raw_frame = bytes(rx_buf[:idx])
                        del rx_buf[: idx + 1]
                        if not raw_frame:
                            continue
                        try:
                            frame = Frame.decode(raw_frame)
                            fields, tail = unpack_payload(frame.msg_type, frame.payload)
                            print(f"RX type=0x{frame.msg_type:02X} seq={frame.seq} fields={fields} tail_len={len(tail)}")
                        except Exception as exc:
                            print(f"RX decode error (resynced): {exc}")
        except KeyboardInterrupt:
            print("Stopped laptop_mind.")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Buno Laptop Mind simulator (ESP-A over UART1)")
    parser.add_argument("--port", help="Serial COM port connected to ESP-B UART1 bridge")
    parser.add_argument("--baud", type=int, default=LINK_BAUD_RATE)
    parser.add_argument("--self-test", action="store_true", help="Verify packet builders without serial hardware")
    args = parser.parse_args()

    if args.self_test or not args.port:
        sample = (
            build_hello(1)
            + build_heartbeat(2, 100)
            + build_expr_set(3, 1)
            + build_gaze_set(4, -20, 10)
            + build_mouth_level(5, 73, 1234)
            + build_speaking_state(6, True)
            + build_brightness(7, 65)
            + build_state_sync(8, expr_base=2, expr_intensity=3, expr_modifier=1,
                               gaze_x=3, gaze_y=-4, brightness_val=55, speaking=1,
                               sleep_mode=SleepMode.SOFT_SLEEP)
            + build_env_req(9, 1)
            + build_ack(10, 777, 0)
            + build_nack(11, 778, 2)
            + build_sleep_cmd(12, SleepMode.SOFT_SLEEP)
            + build_move(13, MoveCmd.TWITCH)
        )
        parts = [p for p in sample.split(bytes([FRAME_DELIMITER])) if p]
        assert len(parts) == 13, f"expected 13 frames, got {len(parts)}"
        expected_types = [
            MsgId.HELLO, MsgId.HEARTBEAT, MsgId.EXPR_SET, MsgId.GAZE_SET,
            MsgId.MOUTH_LEVEL, MsgId.SPEAKING_STATE, MsgId.BRIGHTNESS, MsgId.STATE_SYNC,
            MsgId.ENV_REQ, MsgId.ACK, MsgId.NACK, MsgId.SLEEP_CMD, MsgId.MOVE,
        ]
        for i, (p, expected_type) in enumerate(zip(parts, expected_types)):
            frame = Frame.decode(p)
            assert frame.msg_type == expected_type, f"frame {i} type mismatch"
            fields, tail = unpack_payload(frame.msg_type, frame.payload)
            assert tail == b""
            if expected_type == MsgId.MOUTH_LEVEL:
                assert fields["level"] == 73 and fields["ts_ms"] == 1234
            if expected_type == MsgId.STATE_SYNC:
                assert fields["expr_base"] == 2 and fields["expr_modifier"] == 1
            if expected_type == MsgId.ENV_REQ:
                assert fields["req_flags"] == 1
            if expected_type == MsgId.ACK:
                assert fields["ack_seq"] == 777
            if expected_type == MsgId.NACK:
                assert fields["nack_seq"] == 778 and fields["code"] == 2
            if expected_type == MsgId.SLEEP_CMD:
                assert fields["mode"] == SleepMode.SOFT_SLEEP
            if expected_type == MsgId.MOVE:
                assert fields["cmd"] == MoveCmd.TWITCH
        print("laptop_mind self-test OK (13 M2/M3/sleep frames encoded and decoded).")
        return 0

    return run_demo_serial(args.port, args.baud)


if __name__ == "__main__":
    raise SystemExit(main())
