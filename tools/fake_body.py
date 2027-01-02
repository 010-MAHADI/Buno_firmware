#!/usr/bin/env python3
"""Host simulator acting as ESP-B 'Body' for testing ESP-A without body hardware."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys
import time
from buno_protocol import (
    FLAG_ACK_REQ,
    FRAME_DELIMITER,
    LINK_BAUD_RATE,
    MOUTH_STALE_MS,
    ExprBase,
    ExprModifier,
    Frame,
    MotionEvent,
    MoveCmd,
    MsgId,
    PROTO_VERSION_MAJOR,
    PROTO_VERSION_MINOR,
    Role,
    SleepMode,
    SoundId,
    ServoPowerMode,
    TouchKind,
    pack_payload,
    unpack_payload,
)

_CLIP_CATALOG_PATH = (
    Path(__file__).resolve().parents[1]
    / "firmware_body"
    / "main"
    / "buno_clips.json"
)
_CLIP_SOUND_IDS = {
    clip["id"]: clip["sound_id"]
    for clip in json.loads(_CLIP_CATALOG_PATH.read_text(encoding="utf-8"))["clips"]
}


def build_hello(seq: int) -> bytes:
    payload = pack_payload(
        MsgId.HELLO,
        PROTO_VERSION_MAJOR,
        PROTO_VERSION_MINOR,
        0,
        0,
        1,
        Role.BODY,
        0x00000001,
    )
    return Frame(MsgId.HELLO, 0, seq, payload).encode()


def build_heartbeat(seq: int, uptime_ms: int, state_hash: int = 0, battery_mv: int = 4050) -> bytes:
    payload = pack_payload(MsgId.HEARTBEAT, uptime_ms, 1, 0, state_hash, battery_mv)
    return Frame(MsgId.HEARTBEAT, 0, seq, payload).encode()


def build_ack(seq: int, ack_seq: int, code: int = 0) -> bytes:
    return Frame(MsgId.ACK, 0, seq, pack_payload(MsgId.ACK, ack_seq & 0xFFFF, code & 0xFF)).encode()


def build_nack(seq: int, nack_seq: int, code: int = 0) -> bytes:
    return Frame(MsgId.NACK, 0, seq, pack_payload(MsgId.NACK, nack_seq & 0xFFFF, code & 0xFF)).encode()


def build_sound_req(seq: int, sound_id: int, volume: int) -> bytes:
    return Frame(
        MsgId.SOUND_REQ, 0, seq,
        pack_payload(MsgId.SOUND_REQ, sound_id, volume),
    ).encode()


def build_evt_touch(seq: int, kind: int, reliable: bool = True) -> bytes:
    flags = FLAG_ACK_REQ if reliable else 0
    return Frame(MsgId.EVT_TOUCH, flags, seq, pack_payload(MsgId.EVT_TOUCH, kind)).encode()


def build_evt_motion(seq: int, kind: int, param: int = 0, reliable: bool = True) -> bytes:
    flags = FLAG_ACK_REQ if reliable else 0
    return Frame(MsgId.EVT_MOTION, flags, seq, pack_payload(MsgId.EVT_MOTION, kind, param)).encode()


def build_evt_edge(seq: int, sensor_mask: int, reliable: bool = True) -> bytes:
    flags = FLAG_ACK_REQ if reliable else 0
    return Frame(MsgId.EVT_EDGE, flags, seq,
                 pack_payload(MsgId.EVT_EDGE, sensor_mask & 0xFF)).encode()


def build_evt_obstacle(seq: int, distance_mm: int, reliable: bool = True) -> bytes:
    flags = FLAG_ACK_REQ if reliable else 0
    return Frame(MsgId.EVT_OBSTACLE, flags, seq,
                 pack_payload(MsgId.EVT_OBSTACLE, distance_mm & 0xFFFF)).encode()


def build_env_data(seq: int, temp_c_x100: int = 2650, pressure_pa: int = 101325,
                   ok: int = 1, humidity_x100: int = 0xFFFF) -> bytes:
    return Frame(
        MsgId.ENV_DATA, 0, seq,
        pack_payload(MsgId.ENV_DATA, temp_c_x100, humidity_x100, pressure_pa, 1 if ok else 0),
    ).encode()


def _signed16(value: int) -> int:
    value &= 0xFFFF
    return value - 0x10000 if value & 0x8000 else value


def _clamp(value: int, lo: int, hi: int) -> int:
    return lo if value < lo else (hi if value > hi else value)


class BodySim:
    """Host model of ESP-B M2–M4 state, clips, mapped sounds, and lip-sync aging."""

    def __init__(self) -> None:
        self.connected = False
        self.ever_connected = False
        self.state = {
            "expr_base": ExprBase.NEUTRAL,
            "expr_intensity": 1,
            "expr_modifier": ExprModifier.NONE,
            "gaze_x": 0,
            "gaze_y": 0,
            "brightness_val": 80,
            "speaking": 0,
            "servo_power": ServoPowerMode.OFF,
            "sleep_mode": SleepMode.AWAKE,
        }
        self.last_move_cmd: int | None = None
        self.move_count = 0
        self.mouth_level = 0
        self.mouth_ts_ms = 0
        self.mouth_rx_ms = 0
        self.has_mouth_frame = False
        self.rejected = 0
        self.accepted_mouth_frames = 0
        self.dropped_mouth_frames = 0
        self.env_req_count = 0
        self.env_req_flags = 0
        self.env_valid = True
        self.env_temp_c_x100 = 2650
        self.env_pressure_pa = 101325
        self.ack_rx = 0
        self.nack_rx = 0
        self._tx_seq = 1
        self.pending_frames: list[Frame] = []

    def reset_mouth(self) -> None:
        self.mouth_level = 0
        self.mouth_ts_ms = 0
        self.mouth_rx_ms = 0
        self.has_mouth_frame = False

    def _next_seq(self) -> int:
        seq = self._tx_seq
        self._tx_seq = (self._tx_seq + 1) & 0xFFFF
        return seq

    def take_pending(self) -> list[Frame]:
        frames = list(self.pending_frames)
        self.pending_frames.clear()
        return frames

    def _on_mouth_frame(self, level: int, ts_ms: int, now_ms: int) -> bool:
        level = _clamp(level, 0, 100)
        if self.has_mouth_frame:
            dts = _signed16(ts_ms - self.mouth_ts_ms)
            if dts <= 0:
                return False
            drx = now_ms - self.mouth_rx_ms
            if drx < 0:
                drx = 0
            if drx - dts > MOUTH_STALE_MS:
                return False
        self.mouth_level = level
        self.mouth_ts_ms = ts_ms & 0xFFFF
        self.mouth_rx_ms = now_ms
        self.has_mouth_frame = True
        self.accepted_mouth_frames += 1
        return True

    def handle_frame(self, frame: Frame, now_ms: int) -> bool:
        try:
            fields, tail = unpack_payload(frame.msg_type, frame.payload)
        except ValueError:
            self.rejected += 1
            return False
        if tail:
            self.rejected += 1
            return False

        msg = frame.msg_type
        if msg == MsgId.HELLO:
            self.connected = True
            self.ever_connected = True
        elif msg == MsgId.EXPR_SET:
            if not self._valid_expression(fields["base"], fields["intensity"], fields["modifier"]):
                self.rejected += 1
                return False
            self.state["expr_base"] = fields["base"]
            self.state["expr_intensity"] = fields["intensity"]
            self.state["expr_modifier"] = fields["modifier"]
        elif msg == MsgId.GAZE_SET:
            self.state["gaze_x"] = _clamp(fields["x"], -10, 10)
            self.state["gaze_y"] = _clamp(fields["y"], -10, 10)
        elif msg == MsgId.BRIGHTNESS:
            self.state["brightness_val"] = _clamp(fields["value"], 0, 100)
        elif msg == MsgId.SPEAKING_STATE:
            if fields["speaking"] > 1:
                self.rejected += 1
                return False
            if self.state["speaking"] != fields["speaking"]:
                self.reset_mouth()
            self.state["speaking"] = fields["speaking"]
        elif msg == MsgId.MOUTH_LEVEL:
            if not self._on_mouth_frame(fields["level"], fields["ts_ms"], now_ms):
                self.dropped_mouth_frames += 1
                return False
        elif msg == MsgId.STATE_SYNC:
            if self._valid_expression(
                fields["expr_base"], fields["expr_intensity"], fields["expr_modifier"]
            ):
                self.state["expr_base"] = fields["expr_base"]
                self.state["expr_intensity"] = fields["expr_intensity"]
                self.state["expr_modifier"] = fields["expr_modifier"]
            else:
                self.rejected += 1
            self.state["gaze_x"] = _clamp(fields["gaze_x"], -10, 10)
            self.state["gaze_y"] = _clamp(fields["gaze_y"], -10, 10)
            self.state["brightness_val"] = _clamp(fields["brightness_val"], 0, 100)
            speaking = 1 if fields["speaking"] else 0
            if self.state["speaking"] != speaking:
                self.reset_mouth()
            self.state["speaking"] = speaking
            if fields["servo_power"] < ServoPowerMode.COUNT:
                self.state["servo_power"] = fields["servo_power"]
            if fields["sleep_mode"] < SleepMode.COUNT:
                self.state["sleep_mode"] = fields["sleep_mode"]
        elif msg == MsgId.SLEEP_CMD:
            if fields["mode"] >= SleepMode.COUNT:
                self.rejected += 1
                return False
            self.state["sleep_mode"] = fields["mode"]
        elif msg == MsgId.MOVE:
            if fields["cmd"] >= MoveCmd.COUNT:
                self.rejected += 1
                return False
            self.last_move_cmd = fields["cmd"]
            self.move_count += 1
        elif msg == MsgId.CLIP_PLAY:
            sound_id = _CLIP_SOUND_IDS.get(fields["clip_id"])
            if (
                sound_id is None
                or fields["loop"] not in (0, 1)
                or not 1 <= fields["intensity"] <= 3
            ):
                self.rejected += 1
                return False
            self.pending_frames.append(
                Frame(
                    MsgId.SOUND_REQ,
                    0,
                    self._next_seq(),
                    pack_payload(MsgId.SOUND_REQ, sound_id, fields["intensity"] * 25),
                )
            )
        elif msg == MsgId.ENV_REQ:
            self.env_req_count += 1
            self.env_req_flags = fields["req_flags"]
            ok = 1 if self.env_valid else 0
            temp_c_x100 = self.env_temp_c_x100 if self.env_valid else 0
            pressure_pa = self.env_pressure_pa if self.env_valid else 0
            response = Frame(
                MsgId.ENV_DATA, 0, self._next_seq(),
                pack_payload(MsgId.ENV_DATA, temp_c_x100, 0xFFFF, pressure_pa, ok),
            )
            self.pending_frames.append(response)
        elif msg == MsgId.ACK:
            self.ack_rx += 1
        elif msg == MsgId.NACK:
            self.nack_rx += 1
        return True

    @staticmethod
    def _valid_expression(base: int, intensity: int, modifier: int) -> bool:
        return (
            0 <= base < ExprBase.COUNT
            and 1 <= intensity <= 3
            and 0 <= modifier < ExprModifier.COUNT
        )

    def current_mouth_level(self, now_ms: int) -> int:
        if not self.state["speaking"] or not self.has_mouth_frame:
            return 0
        age = (now_ms - self.mouth_rx_ms) & 0xFFFFFFFF
        if age > MOUTH_STALE_MS:
            return 0
        return self.mouth_level


def run_body_serial(port: str, baud: int) -> int:
    try:
        import serial  # type: ignore
    except ImportError:
        print("pyserial is required for live UART mode: pip install -r tools/requirements.txt", file=sys.stderr)
        return 1

    seq = 1
    start = time.monotonic()
    rx_buf = bytearray()
    sim = BodySim()
    with serial.Serial(port, baudrate=baud, timeout=0.05) as ser:
        ser.write(build_hello(seq))
        seq += 1
        print(f"Fake Body listening on {port} @ {baud} (Ctrl+C to stop).")
        last_hb = 0.0
        try:
            while True:
                now = time.monotonic()
                now_ms = int((now - start) * 1000)
                if now - last_hb >= 0.2:
                    ser.write(build_heartbeat(seq, now_ms))
                    seq = (seq + 1) & 0xFFFF
                    last_hb = now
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
                            sim.handle_frame(frame, now_ms)
                            for pending in sim.take_pending():
                                ser.write(pending.encode())
                            fields, tail = unpack_payload(frame.msg_type, frame.payload)
                            print(
                                f"BODY RX type=0x{frame.msg_type:02X} seq={frame.seq} "
                                f"fields={fields} mouth={sim.current_mouth_level(now_ms)} "
                                f"expr={sim.state['expr_base']} tail_len={len(tail)}"
                            )
                        except Exception as exc:
                            print(f"BODY RX decode error: {exc}")
        except KeyboardInterrupt:
            print("Stopped fake_body.")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Buno Fake Body simulator (ESP-B over UART1)")
    parser.add_argument("--port", help="Serial COM port connected to ESP-A UART1 bridge")
    parser.add_argument("--baud", type=int, default=LINK_BAUD_RATE)
    parser.add_argument("--self-test", action="store_true", help="Verify packet builders and M2 state model without serial hardware")
    args = parser.parse_args()

    if args.self_test or not args.port:
        sample = build_hello(1) + build_heartbeat(2, 250)
        parts = [p for p in sample.split(bytes([FRAME_DELIMITER])) if p]
        assert len(parts) == 2
        for p in parts:
            Frame.decode(p)

        sim = BodySim()
        sim.handle_frame(Frame(MsgId.HELLO, 0, 1, pack_payload(
            MsgId.HELLO, PROTO_VERSION_MAJOR, PROTO_VERSION_MINOR, 0, 0, 1, Role.MIND, 1
        )), 0)
        assert sim.connected

        def feed(msg_type: int, *values: int) -> bool:
            frame = Frame(msg_type, 0, 1, pack_payload(msg_type, *values))
            return sim.handle_frame(frame, feed.now_ms)

        feed.now_ms = 0
        assert feed(MsgId.EXPR_SET, ExprBase.HAPPY, 2, ExprModifier.NONE, 1000)
        assert sim.state["expr_base"] == ExprBase.HAPPY
        assert not feed(MsgId.EXPR_SET, 99, 2, 0, 1000)
        assert sim.state["expr_base"] == ExprBase.HAPPY
        assert feed(MsgId.GAZE_SET, 50, -50, 50)
        assert sim.state["gaze_x"] == 10 and sim.state["gaze_y"] == -10
        assert feed(MsgId.BRIGHTNESS, 150)
        assert sim.state["brightness_val"] == 100
        assert feed(MsgId.SLEEP_CMD, SleepMode.SOFT_SLEEP)
        assert sim.state["sleep_mode"] == SleepMode.SOFT_SLEEP
        assert not feed(MsgId.SLEEP_CMD, SleepMode.COUNT)
        assert feed(MsgId.SLEEP_CMD, SleepMode.AWAKE)
        assert sim.state["sleep_mode"] == SleepMode.AWAKE
        assert feed(MsgId.MOVE, MoveCmd.TWITCH, 2, 1)
        assert sim.last_move_cmd == MoveCmd.TWITCH and sim.move_count == 1
        assert not feed(MsgId.MOVE, MoveCmd.COUNT, 0, 0)
        assert feed(MsgId.SPEAKING_STATE, 1)
        feed.now_ms = 1000
        assert feed(MsgId.MOUTH_LEVEL, 42, 1000)
        assert sim.current_mouth_level(1000) == 42
        assert sim.current_mouth_level(1100) == 42
        assert sim.current_mouth_level(1101) == 0  # stale >100 ms
        feed.now_ms = 1033
        assert feed(MsgId.MOUTH_LEVEL, 55, 1033)
        assert sim.current_mouth_level(1033) == 55
        feed.now_ms = 1066
        assert not feed(MsgId.MOUTH_LEVEL, 66, 1000)  # out-of-order timestamp
        assert sim.current_mouth_level(1033) == 55
        assert feed(MsgId.SPEAKING_STATE, 0)
        assert sim.current_mouth_level(1033) == 0

        # M3: ENV_REQ produces one ENV_DATA response (humidity unavailable).
        feed.now_ms = 2000
        assert feed(MsgId.ENV_REQ, 1)
        assert sim.env_req_count == 1 and sim.env_req_flags == 1
        pending = sim.take_pending()
        assert len(pending) == 1 and pending[0].msg_type == MsgId.ENV_DATA
        env_fields, tail = unpack_payload(pending[0].msg_type, pending[0].payload)
        assert tail == b""
        assert env_fields["ok"] == 1
        assert env_fields["temp_c_x100"] == 2650
        assert env_fields["pressure_pa"] == 101325
        assert env_fields["humidity_x100"] == 0xFFFF
        sim.env_valid = False
        assert feed(MsgId.ENV_REQ, 0)
        pending = sim.take_pending()
        env_fields, _ = unpack_payload(pending[0].msg_type, pending[0].payload)
        assert env_fields["ok"] == 0 and env_fields["humidity_x100"] == 0xFFFF

        # M3 builders round-trip with ACK_REQ flags on reliable events.
        for wire, expected_type in (
            (build_evt_touch(20, TouchKind.TAP), MsgId.EVT_TOUCH),
            (build_evt_motion(21, MotionEvent.FREE_FALL, 0), MsgId.EVT_MOTION),
            (build_evt_edge(22, 0x08), MsgId.EVT_EDGE),
            (build_evt_obstacle(23, 120), MsgId.EVT_OBSTACLE),
            (build_env_data(25), MsgId.ENV_DATA),
        ):
            decoded = Frame.decode(wire[:-1])
            assert decoded.msg_type == expected_type
            if expected_type in (MsgId.EVT_TOUCH, MsgId.EVT_MOTION, MsgId.EVT_EDGE, MsgId.EVT_OBSTACLE):
                assert decoded.flags & FLAG_ACK_REQ
        # M4: an expression clip produces a SOUND_REQ with the catalog mapping.
        feed.now_ms = 3000
        assert feed(MsgId.CLIP_PLAY, 66, 0, 3)
        pending = sim.take_pending()
        assert len(pending) == 1 and pending[0].msg_type == MsgId.SOUND_REQ
        sound_fields, _ = unpack_payload(pending[0].msg_type, pending[0].payload)
        assert sound_fields["sound_id"] == SoundId.CRYING_WAIL
        assert sound_fields["volume"] == 75

        print("fake_body self-test OK (M2-M4 state, clips, and sound requests).")
        return 0

    return run_body_serial(args.port, args.baud)


if __name__ == "__main__":
    raise SystemExit(main())
