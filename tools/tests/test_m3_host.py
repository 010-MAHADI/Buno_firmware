import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TOOLS_DIR = ROOT / "tools"
MIND_BUNO = ROOT / "firmware_mind" / "main" / "buno"
sys.path.insert(0, str(TOOLS_DIR))

import buno_protocol as proto  # noqa: E402
import fake_body  # noqa: E402
import laptop_mind  # noqa: E402


def _decode(wire: bytes) -> proto.Frame:
    assert wire[-1] == proto.FRAME_DELIMITER
    return proto.Frame.decode(wire[:-1])


def _build_and_run(compiler: str, sources: list[pathlib.Path], includes: list[pathlib.Path],
                   harness_name: str, harness_source: str) -> None:
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = pathlib.Path(tmp)
        harness = tmp_path / harness_name
        harness.write_text(harness_source, encoding="utf-8")
        exe = tmp_path / ("test_prog.exe" if sys.platform == "win32" else "test_prog")
        cmd = [compiler, "-O1", "-Wall", "-Wextra"]
        if harness.suffix == ".cpp":
            cmd.append("-std=c++17")
        else:
            cmd.append("-std=c11")
        for inc in includes:
            cmd.extend(["-I", str(inc)])
        cmd.extend([str(src) for src in sources])
        cmd.append(str(harness))
        cmd.extend(["-o", str(exe)])
        build = subprocess.run(cmd, capture_output=True, text=True, check=False)
        if build.returncode != 0:
            raise AssertionError(f"compile failed:\n{' '.join(cmd)}\n{build.stdout}\n{build.stderr}")
        try:
            run = subprocess.run([str(exe)], capture_output=True, text=True, check=False)
        except OSError as exc:
            # Some Windows machines have an Application Control policy that
            # blocks executing freshly compiled binaries (WinError 4551). The
            # harness compiled fine above; CI on Linux executes it for real.
            if sys.platform == "win32" and (
                getattr(exc, "winerror", None) == 4551
                or "blocked this file" in str(exc)
                or "Application Control" in str(exc)
            ):
                raise unittest.SkipTest(
                    "Windows Application Control blocked the compiled test binary; "
                    "compilation succeeded and CI (Linux) runs the harness"
                ) from exc
            raise
        if run.returncode != 0:
            raise AssertionError(f"harness failed (rc={run.returncode}):\n{run.stdout}\n{run.stderr}")


TOUCH_TALK_HARNESS = r"""
#include <cstdint>
#include <cstdio>

#include "touch_talk.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

int main() {
    CHECK(buno::kTouchTalkDebounceMs == 350);
    CHECK(buno::TouchKindTriggersTalk(BUNO_TOUCH_KIND_TAP));
    CHECK(!buno::TouchKindTriggersTalk(BUNO_TOUCH_KIND_LONG));
    CHECK(!buno::TouchKindTriggersTalk(BUNO_TOUCH_KIND_STROKE));
    CHECK(!buno::TouchKindTriggersTalk(0));
    CHECK(!buno::TouchKindTriggersTalk(99));

    CHECK(buno::TouchTalkDebounceAllows(1000u, 0u, false));
    CHECK(!buno::TouchTalkDebounceAllows(1349u, 1000u, true));
    CHECK(buno::TouchTalkDebounceAllows(1350u, 1000u, true));
    CHECK(buno::TouchTalkDebounceAllows(5000u, 1000u, true));
    /* uint32_t wraparound: 0xFFFFFF00 -> 0 is 256 ms (< 350), -> 100 is 356 ms. */
    CHECK(!buno::TouchTalkDebounceAllows(0u, 0xFFFFFF00u, true));
    CHECK(buno::TouchTalkDebounceAllows(100u, 0xFFFFFF00u, true));
    return fails == 0 ? 0 : 1;
}
"""


class M3HostTests(unittest.TestCase):
    def test_protocol_m3_enums(self) -> None:
        self.assertEqual(proto.TouchKind.TAP, 1)
        self.assertEqual(proto.TouchKind.LONG, 2)
        self.assertEqual(proto.TouchKind.STROKE, 3)
        self.assertEqual(proto.MotionEvent.LIFTED, 1)
        self.assertEqual(proto.MotionEvent.SET_DOWN, 5)
        self.assertEqual(proto.SoundId.HAPPY_CHIRP, 1)
        self.assertEqual(proto.SoundId.CURIOUS, 7)
        self.assertEqual(proto.SoundId.COUNT, 34)
        self.assertEqual(proto.SoundId.ELECTRIC_SHOCK, 33)
        self.assertEqual(proto.SoundId.CRYING_WAIL, 34)
        self.assertEqual(proto.MsgId.EVT_TOUCH, 0x40)
        self.assertEqual(proto.MsgId.ENV_REQ, 0x49)
        self.assertEqual(proto.MsgId.ENV_DATA, 0x4A)
        self.assertEqual(proto.MsgId.SLEEP_CMD, 0x4B)
        self.assertFalse(hasattr(proto.MsgId, "LIGHT"))
        self.assertEqual(proto.SleepMode.AWAKE, 0)
        self.assertEqual(proto.SleepMode.SOFT_SLEEP, 1)
        self.assertEqual(proto.SleepMode.COUNT, 2)
        self.assertEqual(proto.MoveCmd.TWITCH, 5)
        self.assertEqual(proto.FLAG_ACK_REQ, 0x01)

    def test_a_to_b_builders_roundtrip(self) -> None:
        env_req = _decode(laptop_mind.build_env_req(9, 3))
        self.assertEqual(env_req.msg_type, proto.MsgId.ENV_REQ)
        fields, tail = proto.unpack_payload(env_req.msg_type, env_req.payload)
        self.assertEqual(tail, b"")
        self.assertEqual(fields["req_flags"], 3)

        ack = _decode(laptop_mind.build_ack(10, 1234, 0))
        fields, tail = proto.unpack_payload(ack.msg_type, ack.payload)
        self.assertEqual(tail, b"")
        self.assertEqual((ack.msg_type, fields["ack_seq"], fields["code"]),
                         (proto.MsgId.ACK, 1234, 0))

        nack = _decode(laptop_mind.build_nack(11, 1235, 7))
        fields, tail = proto.unpack_payload(nack.msg_type, nack.payload)
        self.assertEqual(tail, b"")
        self.assertEqual((nack.msg_type, fields["nack_seq"], fields["code"]),
                         (proto.MsgId.NACK, 1235, 7))

    def test_b_to_a_builders_roundtrip(self) -> None:
        touch = _decode(fake_body.build_evt_touch(20, proto.TouchKind.TAP))
        self.assertEqual(touch.msg_type, proto.MsgId.EVT_TOUCH)
        self.assertTrue(touch.flags & proto.FLAG_ACK_REQ)
        fields, tail = proto.unpack_payload(touch.msg_type, touch.payload)
        self.assertEqual((tail, fields["kind"]), (b"", proto.TouchKind.TAP))

        motion = _decode(fake_body.build_evt_motion(21, proto.MotionEvent.SHAKE, 4))
        self.assertTrue(motion.flags & proto.FLAG_ACK_REQ)
        fields, tail = proto.unpack_payload(motion.msg_type, motion.payload)
        self.assertEqual((tail, fields["kind"], fields["param"]),
                         (b"", proto.MotionEvent.SHAKE, 4))

        edge = _decode(fake_body.build_evt_edge(22, 0x0F))
        self.assertTrue(edge.flags & proto.FLAG_ACK_REQ)
        fields, tail = proto.unpack_payload(edge.msg_type, edge.payload)
        self.assertEqual((tail, fields["sensor_mask"]), (b"", 0x0F))

        obstacle = _decode(fake_body.build_evt_obstacle(23, 120))
        self.assertTrue(obstacle.flags & proto.FLAG_ACK_REQ)
        fields, tail = proto.unpack_payload(obstacle.msg_type, obstacle.payload)
        self.assertEqual((tail, fields["distance_mm"]), (b"", 120))

        env = _decode(fake_body.build_env_data(25, -550, 101325, 1, 0xFFFF))
        fields, tail = proto.unpack_payload(env.msg_type, env.payload)
        self.assertEqual(tail, b"")
        self.assertEqual((fields["temp_c_x100"], fields["humidity_x100"],
                          fields["pressure_pa"], fields["ok"]),
                         (-550, 0xFFFF, 101325, 1))

        ack = _decode(fake_body.build_ack(26, 55, 0))
        fields, tail = proto.unpack_payload(ack.msg_type, ack.payload)
        self.assertEqual((tail, fields["ack_seq"], fields["code"]), (b"", 55, 0))
        nack = _decode(fake_body.build_nack(27, 56, 3))
        fields, tail = proto.unpack_payload(nack.msg_type, nack.payload)
        self.assertEqual((tail, fields["nack_seq"], fields["code"]), (b"", 56, 3))

    def test_mind_sim_auto_ack_cache_and_touch_talk_debounce(self) -> None:
        sim = laptop_mind.MindSim()
        self.assertFalse(sim.connected)

        hello = _decode(laptop_mind.build_hello(1))
        self.assertEqual(sim.handle_frame(hello, 0), [])
        self.assertTrue(sim.connected and sim.ever_connected)

        # Reliable B->A event: auto-ACK with matching seq, then cache + talk.
        replies = sim.handle_frame(
            _decode(fake_body.build_evt_touch(30, proto.TouchKind.TAP)), 1000
        )
        self.assertEqual(len(replies), 1)
        ack = _decode(replies[0])
        fields, tail = proto.unpack_payload(ack.msg_type, ack.payload)
        self.assertEqual((ack.msg_type, ack.msg_type == proto.MsgId.ACK,
                          fields["ack_seq"], tail),
                         (proto.MsgId.ACK, True, 30, b""))
        self.assertEqual(sim.ack_sent, 1)
        self.assertTrue(sim.touch_seen)
        self.assertEqual(sim.touch_kind, proto.TouchKind.TAP)
        self.assertEqual(sim.touch_toggles, 1)
        self.assertEqual(sim.events_rx, 1)

        # A second TAP inside 350 ms is debounced; LONG/STROKE never toggle.
        sim.handle_frame(_decode(fake_body.build_evt_touch(31, proto.TouchKind.TAP)), 1100)
        sim.handle_frame(_decode(fake_body.build_evt_touch(32, proto.TouchKind.LONG)), 1200)
        sim.handle_frame(_decode(fake_body.build_evt_touch(33, proto.TouchKind.STROKE)), 1300)
        self.assertEqual(sim.touch_toggles, 1)
        self.assertEqual(sim.touch_kind, proto.TouchKind.STROKE)
        self.assertEqual(sim.events_rx, 4)

        # After debounce, TAP toggles again; uint32 wrap handled.
        sim.handle_frame(_decode(fake_body.build_evt_touch(34, proto.TouchKind.TAP)), 1350)
        self.assertEqual(sim.touch_toggles, 2)
        sim.handle_frame(_decode(fake_body.build_evt_touch(35, proto.TouchKind.TAP)), 1700)
        self.assertEqual(sim.touch_toggles, 3)

        # Remaining telemetry/event messages are cached and acked if reliable.
        for wire, now_ms in (
            (fake_body.build_evt_motion(40, proto.MotionEvent.FREE_FALL, 0), 2000),
            (fake_body.build_evt_edge(41, 0xFF), 2100),
            (fake_body.build_evt_obstacle(42, 123), 2200),
            (fake_body.build_env_data(44, 2650, 101325, 1, 0xFFFF), 2400),
        ):
            frame = _decode(wire)
            replies = sim.handle_frame(frame, now_ms)
            self.assertEqual(len(replies), 1 if (frame.flags & proto.FLAG_ACK_REQ) else 0)

        self.assertTrue(sim.motion_seen)
        self.assertEqual((sim.motion_kind, sim.motion_param),
                         (proto.MotionEvent.FREE_FALL, 0))
        self.assertTrue(sim.edge_seen)
        self.assertEqual(sim.edge_mask, 0x0F)
        self.assertTrue(sim.obstacle_seen)
        self.assertEqual(sim.obstacle_mm, 123)
        self.assertTrue(sim.env_seen and sim.env_ok)
        self.assertEqual(sim.temp_c_x100, 2650)
        self.assertEqual(sim.pressure_pa, 101325)
        self.assertEqual(sim.humidity_x100, 0xFFFF)

        # ACK/NACK received from B are counted.
        sim.handle_frame(_decode(fake_body.build_ack(50, 777, 0)), 2500)
        sim.handle_frame(_decode(fake_body.build_nack(51, 778, 2)), 2510)
        self.assertEqual((sim.ack_rx, sim.nack_rx), (1, 1))

        view = sim.sensors_dict(3400)
        self.assertTrue(view["connected"])
        self.assertEqual(view["env"]["temp_c_x100"], 2650)
        self.assertFalse(view["env"]["humidity_available"])
        self.assertEqual(view["env"]["humidity_x100"], 0xFFFF)
        self.assertEqual(view["env"]["age_ms"], 1000)
        self.assertEqual(set(view["light"].keys()),
                         {"valid", "raw", "filtered", "dark", "soft_sleep", "sleep_reason"})
        self.assertFalse(view["light"]["valid"])
        self.assertEqual(view["stats"], {"ack_rx": 1, "nack_rx": 1, "events_rx": 9})

    def test_mind_sim_rejects_invalid_event_values(self) -> None:
        sim = laptop_mind.MindSim()
        sim.handle_frame(_decode(laptop_mind.build_hello(1)), 0)
        sim.handle_frame(_decode(fake_body.build_evt_touch(2, 99)), 100)
        sim.handle_frame(_decode(fake_body.build_evt_motion(3, 99, 0)), 200)
        self.assertEqual(sim.rejected, 2)
        self.assertEqual(sim.events_rx, 0)
        self.assertEqual(sim.touch_toggles, 0)

        # Malformed payload is rejected, but an ACK_REQ frame is still acked.
        malformed = _decode(fake_body.build_evt_touch(4, proto.TouchKind.TAP))
        bad = proto.Frame(malformed.msg_type, proto.FLAG_ACK_REQ, 4, b"\x01\x02")
        replies = sim.handle_frame(bad, 300)
        self.assertEqual(len(replies), 1)
        self.assertEqual(sim.rejected, 3)
        self.assertEqual(sim.touch_toggles, 0)

    def test_body_sim_env_req_response(self) -> None:
        sim = fake_body.BodySim()
        sim.handle_frame(_decode(laptop_mind.build_hello(1)), 0)

        reply = _decode(laptop_mind.build_env_req(2, 1))
        self.assertTrue(sim.handle_frame(reply, 100))
        self.assertEqual((sim.env_req_count, sim.env_req_flags), (1, 1))
        pending = sim.take_pending()
        self.assertEqual(len(pending), 1)
        self.assertEqual(pending[0].msg_type, proto.MsgId.ENV_DATA)
        fields, tail = proto.unpack_payload(pending[0].msg_type, pending[0].payload)
        self.assertEqual(tail, b"")
        self.assertEqual((fields["ok"], fields["temp_c_x100"], fields["humidity_x100"],
                          fields["pressure_pa"]),
                         (1, 2650, 0xFFFF, 101325))
        self.assertEqual(sim.take_pending(), [])

        # Invalid/unavailable BMP280 forced read reports ok=0 and humidity unavailable.
        sim.env_valid = False
        self.assertTrue(sim.handle_frame(_decode(laptop_mind.build_env_req(3, 0)), 200))
        pending = sim.take_pending()
        fields, _ = proto.unpack_payload(pending[0].msg_type, pending[0].payload)
        self.assertEqual((fields["ok"], fields["temp_c_x100"], fields["pressure_pa"],
                          fields["humidity_x100"]),
                         (0, 0, 0, 0xFFFF))

        # B->A ACK/NACK from A are accepted (for reliable B event frames).
        sim.handle_frame(_decode(fake_body.build_ack(4, 10, 0)), 300)
        sim.handle_frame(_decode(fake_body.build_nack(5, 11, 2)), 310)
        self.assertEqual((sim.ack_rx, sim.nack_rx), (1, 1))

    def test_mind_to_body_env_flow(self) -> None:
        mind = laptop_mind.MindSim()
        body = fake_body.BodySim()
        mind.handle_frame(_decode(laptop_mind.build_hello(1)), 0)
        body.handle_frame(_decode(laptop_mind.build_hello(1)), 0)

        req = _decode(mind.request_env(0))
        self.assertEqual(req.msg_type, proto.MsgId.ENV_REQ)
        self.assertTrue(body.handle_frame(req, 100))
        pending = body.take_pending()
        self.assertEqual(len(pending), 1)
        mind.handle_frame(pending[0], 120)
        self.assertTrue(mind.env_seen and mind.env_ok)
        self.assertEqual((mind.temp_c_x100, mind.pressure_pa), (2650, 101325))
        self.assertFalse(mind.sensors_dict(200)["env"]["humidity_available"])

    def test_firmware_version_wiring(self) -> None:
        body_cmake = (ROOT / "firmware_body" / "CMakeLists.txt").read_text(encoding="utf-8")
        body_app = (ROOT / "firmware_body" / "main" / "app_main.c").read_text(encoding="utf-8")
        body_link = (ROOT / "firmware_body" / "main" / "link.c").read_text(encoding="utf-8")
        mind_link_h = (MIND_BUNO / "link.h").read_text(encoding="utf-8")
        mind_board = (ROOT / "firmware_mind" / "main" / "boards" / "buno-mind" /
                      "buno_mind_board.cc").read_text(encoding="utf-8")

        self.assertRegex(body_cmake, r'set\(PROJECT_VER\s+"0\.6\.0"\)')
        self.assertRegex(body_app, r"buno_link_init\(0,\s*6,\s*0\)")
        self.assertRegex(body_link, r"s_fw_minor\s*=\s*6;")
        self.assertRegex(mind_link_h, r"Start\(uint8_t fw_major = 0, uint8_t fw_minor = 6,")
        self.assertRegex(mind_link_h, r"fw_minor_\s*=\s*6;")
        self.assertRegex(mind_board, r"Start\(0,\s*6,\s*0\)")

    def test_touch_talk_pure_helpers_compile_and_run(self) -> None:
        compiler = shutil.which("g++")
        if not compiler:
            self.skipTest("g++ not available")
        _build_and_run(
            compiler,
            [],
            [MIND_BUNO],
            "touch_talk_harness.cpp",
            TOUCH_TALK_HARNESS,
        )


if __name__ == "__main__":
    unittest.main()
