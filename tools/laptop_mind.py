#!/usr/bin/env python3
"""Host simulator acting as ESP-A 'Mind' for Phase 1 ESP-B body testing."""

from __future__ import annotations

import argparse
import sys
import time
from buno_protocol import (
    FRAME_DELIMITER,
    LINK_BAUD_RATE,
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
        print(f"Connected to ESP-B on {port} @ {baud}. Sending 5 Hz heartbeat + demo commands (Ctrl+C to stop).")
        last_hb = 0.0
        last_expr = 0.0
        expr_idx = 0
        try:
            while True:
                now = time.monotonic()
                if now - last_hb >= 0.2:
                    ser.write(build_heartbeat(seq, int((now - start) * 1000)))
                    seq = (seq + 1) & 0xFFFF
                    last_hb = now
                if now - last_expr >= 2.0:
                    ser.write(build_expr_set(seq, expr_idx % 36, 1, 0, 2000))
                    seq = (seq + 1) & 0xFFFF
                    expr_idx += 1
                    last_expr = now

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
        sample = build_hello(1) + build_heartbeat(2, 100) + build_expr_set(3, 1) + build_gaze_set(4, -20, 10)
        parts = [p for p in sample.split(bytes([FRAME_DELIMITER])) if p]
        assert len(parts) == 4
        for p in parts:
            Frame.decode(p)
        print("laptop_mind self-test OK (4 frames encoded and decoded).")
        return 0

    return run_demo_serial(args.port, args.baud)


if __name__ == "__main__":
    raise SystemExit(main())
