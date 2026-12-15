#!/usr/bin/env python3
"""Host simulator acting as ESP-B 'Body' for testing ESP-A without body hardware."""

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
        0,
        1,
        Role.BODY,
        0x00000001,
    )
    return Frame(MsgId.HELLO, 0, seq, payload).encode()


def build_heartbeat(seq: int, uptime_ms: int, state_hash: int = 0, battery_mv: int = 4050) -> bytes:
    payload = pack_payload(MsgId.HEARTBEAT, uptime_ms, 1, 0, state_hash, battery_mv)
    return Frame(MsgId.HEARTBEAT, 0, seq, payload).encode()


def run_body_serial(port: str, baud: int) -> int:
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
        print(f"Fake Body listening on {port} @ {baud} (Ctrl+C to stop).")
        last_hb = 0.0
        try:
            while True:
                now = time.monotonic()
                if now - last_hb >= 0.2:
                    ser.write(build_heartbeat(seq, int((now - start) * 1000)))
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
                            fields, tail = unpack_payload(frame.msg_type, frame.payload)
                            print(f"BODY RX type=0x{frame.msg_type:02X} seq={frame.seq} fields={fields} tail_len={len(tail)}")
                        except Exception as exc:
                            print(f"BODY RX decode error: {exc}")
        except KeyboardInterrupt:
            print("Stopped fake_body.")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Buno Fake Body simulator (ESP-B over UART1)")
    parser.add_argument("--port", help="Serial COM port connected to ESP-A UART1 bridge")
    parser.add_argument("--baud", type=int, default=LINK_BAUD_RATE)
    parser.add_argument("--self-test", action="store_true", help="Verify packet builders without serial hardware")
    args = parser.parse_args()

    if args.self_test or not args.port:
        sample = build_hello(1) + build_heartbeat(2, 250)
        parts = [p for p in sample.split(bytes([FRAME_DELIMITER])) if p]
        assert len(parts) == 2
        for p in parts:
            Frame.decode(p)
        print("fake_body self-test OK (2 frames encoded and decoded).")
        return 0

    return run_body_serial(args.port, args.baud)


if __name__ == "__main__":
    raise SystemExit(main())
