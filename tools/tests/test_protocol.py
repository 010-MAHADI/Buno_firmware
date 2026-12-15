import pathlib
import subprocess
import sys
import unittest

TOOLS_DIR = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(TOOLS_DIR))

from buno_protocol import (  # noqa: E402
    FLAG_ACK_REQ,
    FRAME_DELIMITER,
    Frame,
    MAX_PAYLOAD,
    MsgId,
    Role,
    cobs_decode,
    cobs_encode,
    crc16_ccitt,
    pack_payload,
    unpack_payload,
)


class ProtocolTests(unittest.TestCase):
    def test_cobs_roundtrip_with_zeros(self) -> None:
        for raw in (b"", b"\x00", b"\x00\x00\x00", bytes(range(256)), b"hello\x00world\x00!"):
            enc = cobs_encode(raw)
            self.assertNotIn(0, enc)
            self.assertEqual(cobs_decode(enc), raw)

    def test_crc16_known_vector(self) -> None:
        # Standard CCITT-FALSE check value for b"123456789" is 0x29B1
        self.assertEqual(crc16_ccitt(b"123456789"), 0x29B1)

    def test_hello_and_env_roundtrip(self) -> None:
        hello_payload = pack_payload(MsgId.HELLO, 1, 0, 0, 1, 0, Role.BODY, 0x12345678)
        wire = Frame(MsgId.HELLO, FLAG_ACK_REQ, 42, hello_payload).encode()
        self.assertTrue(wire.endswith(bytes([FRAME_DELIMITER])))
        decoded = Frame.decode(wire[:-1])
        self.assertEqual(decoded.msg_type, MsgId.HELLO)
        self.assertEqual(decoded.flags, FLAG_ACK_REQ)
        self.assertEqual(decoded.seq, 42)
        fields, tail = unpack_payload(decoded.msg_type, decoded.payload)
        self.assertEqual(tail, b"")
        self.assertEqual(fields["role"], Role.BODY)
        self.assertEqual(fields["capabilities"], 0x12345678)

        env_payload = pack_payload(MsgId.ENV_DATA, 2745, 0xFFFF, 101325, 1)
        env_wire = Frame(MsgId.ENV_DATA, 0, 7, env_payload).encode()
        env_dec = Frame.decode(env_wire[:-1])
        env_fields, _ = unpack_payload(env_dec.msg_type, env_dec.payload)
        self.assertEqual(env_fields["temp_c_x100"], 2745)
        self.assertEqual(env_fields["humidity_x100"], 0xFFFF)
        self.assertEqual(env_fields["pressure_pa"], 101325)

    def test_variable_tail_log_and_chunk(self) -> None:
        log_payload = pack_payload(MsgId.LOG, 2, tail=b"Buno body ready")
        wire = Frame(MsgId.LOG, 0, 99, log_payload).encode()
        dec = Frame.decode(wire[:-1])
        fields, tail = unpack_payload(dec.msg_type, dec.payload)
        self.assertEqual(fields["level"], 2)
        self.assertEqual(tail, b"Buno body ready")

    def test_crc_corruption_and_resync(self) -> None:
        valid_wire = Frame(MsgId.PING, 0, 1, pack_payload(MsgId.PING, 123456)).encode()
        corrupt = bytearray(valid_wire[:-1])
        corrupt[3] ^= 0xFF
        with self.assertRaises(ValueError):
            Frame.decode(bytes(corrupt))

        # Garbage followed by valid frame delimited by 0x00 must resync cleanly
        stream = b"\x01\x02\x03\x04\x00" + valid_wire
        chunks = [c for c in stream.split(bytes([FRAME_DELIMITER])) if c]
        with self.assertRaises(ValueError):
            Frame.decode(chunks[0])
        ok = Frame.decode(chunks[1])
        fields, _ = unpack_payload(ok.msg_type, ok.payload)
        self.assertEqual(fields["t0_ms"], 123456)

    def test_max_payload_guard(self) -> None:
        with self.assertRaises(ValueError):
            Frame(MsgId.LOG, 0, 1, b"x" * (MAX_PAYLOAD + 1)).encode()

    def test_generator_check_in_sync(self) -> None:
        res = subprocess.run(
            [sys.executable, str(TOOLS_DIR / "gen_protocol.py"), "--check"],
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertEqual(res.returncode, 0, msg=res.stderr + res.stdout)


if __name__ == "__main__":
    unittest.main()
