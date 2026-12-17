#!/usr/bin/env python3
"""Host simulator acting as ESP-A 'Mind' for Phase 1 ESP-B body testing."""

from __future__ import annotations

import argparse
import math
import sys
import time
from buno_protocol import (
    FRAME_DELIMITER,
    LINK_BAUD_RATE,
    MOUTH_LEVEL_HZ,
    Frame,
    MsgId,
    PROTO_VERSION_MAJOR,
    PROTO_VERSION_MINOR,
    Role,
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


def build_gaze_set(seq: int, x: int, y: int, speed: int = 50) -> bytes:
    payload = pack_payload(MsgId.GAZE_SET, x, y, speed)
    return Frame(MsgId.GAZE_SET, 0, seq, payload).encode()


def build_mouth_level(seq: int, level: int, ts_ms: int) -> bytes:
    payload = pack_payload(MsgId.MOUTH_LEVEL, max(0, min(100, level)), ts_ms & 0xFFFF)
    return Frame(MsgId.MOUTH_LEVEL, 0, seq, payload).encode()


def build_speaking_state(seq: int, speaking: bool) -> bytes:
    payload = pack_payload(MsgId.SPEAKING_STATE, 1 if speaking else 0)
    return Frame(MsgId.SPEAKING_STATE, 0, seq, payload).encode()


def build_brightness(seq: int, value: int, auto_mode: int = 0) -> bytes:
    payload = pack_payload(MsgId.BRIGHTNESS, 1 if auto_mode else 0, max(0, min(100, value)))
    return Frame(MsgId.BRIGHTNESS, 0, seq, payload).encode()


def build_state_sync(
    seq: int,
    expr_base: int = 0,
    expr_intensity: int = 1,
    expr_modifier: int = 0,
    gaze_x: int = 0,
    gaze_y: int = 0,
    brightness_mode: int = 0,
    brightness_val: int = 80,
    speaking: int = 0,
    servo_power: int = 0,
) -> bytes:
    payload = pack_payload(
        MsgId.STATE_SYNC,
        expr_base,
        expr_intensity,
        expr_modifier,
        gaze_x,
        gaze_y,
        brightness_mode,
        brightness_val,
        speaking,
        servo_power,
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
                               gaze_x=3, gaze_y=-4, brightness_val=55, speaking=1)
        )
        parts = [p for p in sample.split(bytes([FRAME_DELIMITER])) if p]
        assert len(parts) == 8, f"expected 8 frames, got {len(parts)}"
        expected_types = [
            MsgId.HELLO, MsgId.HEARTBEAT, MsgId.EXPR_SET, MsgId.GAZE_SET,
            MsgId.MOUTH_LEVEL, MsgId.SPEAKING_STATE, MsgId.BRIGHTNESS, MsgId.STATE_SYNC,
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
        print("laptop_mind self-test OK (8 M2 frames encoded and decoded).")
        return 0

    return run_demo_serial(args.port, args.baud)


if __name__ == "__main__":
    raise SystemExit(main())
