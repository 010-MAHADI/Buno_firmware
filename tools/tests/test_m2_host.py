import pathlib
import sys
import unittest

TOOLS_DIR = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(TOOLS_DIR))

import buno_protocol as proto  # noqa: E402
import fake_body  # noqa: E402
import laptop_mind  # noqa: E402


def _decode(wire: bytes) -> proto.Frame:
    return proto.Frame.decode(wire[:-1])


class M2HostTests(unittest.TestCase):
    def test_protocol_m2_constants_and_enums(self) -> None:
        self.assertEqual(proto.MOUTH_LEVEL_HZ, 30)
        self.assertEqual(proto.MOUTH_STALE_MS, 100)
        self.assertEqual(proto.ExprBase.COUNT, 36)
        self.assertEqual(proto.ExprBase.NEUTRAL, 0)
        self.assertEqual(proto.ExprBase.OFFLINE, 20)
        self.assertEqual(proto.ExprBase.CHARGING, 35)
        self.assertEqual(proto.ExprModifier.NONE, 0)
        self.assertEqual(proto.ExprModifier.TALKING, 1)
        self.assertEqual(proto.ExprModifier.COUNT, 5)
        self.assertEqual(proto.SoundId.COUNT, 34)
        self.assertEqual(proto.SoundId.ELECTRIC_SHOCK, 33)
        self.assertEqual(proto.SoundId.CRYING_WAIL, 34)

    def test_m2_builders_roundtrip(self) -> None:
        frames = [
            laptop_mind.build_mouth_level(11, 77, 4321),
            laptop_mind.build_speaking_state(12, True),
            laptop_mind.build_speaking_state(13, False),
            laptop_mind.build_brightness(14, 45),
            laptop_mind.build_state_sync(
                15, expr_base=proto.ExprBase.SAD, expr_intensity=3, expr_modifier=1,
                gaze_x=-4, gaze_y=6, brightness_val=70,
                speaking=1, servo_power=0,
                sleep_mode=proto.SleepMode.SOFT_SLEEP,
            ),
        ]
        dec = [_decode(w) for w in frames]
        self.assertEqual([f.msg_type for f in dec], [
            proto.MsgId.MOUTH_LEVEL, proto.MsgId.SPEAKING_STATE,
            proto.MsgId.SPEAKING_STATE, proto.MsgId.BRIGHTNESS, proto.MsgId.STATE_SYNC,
        ])
        fields, tail = proto.unpack_payload(dec[0].msg_type, dec[0].payload)
        self.assertEqual(tail, b"")
        self.assertEqual((fields["level"], fields["ts_ms"]), (77, 4321))
        fields, _ = proto.unpack_payload(dec[1].msg_type, dec[1].payload)
        self.assertEqual(fields["speaking"], 1)
        fields, _ = proto.unpack_payload(dec[3].msg_type, dec[3].payload)
        self.assertEqual(fields["value"], 45)
        self.assertNotIn("auto_mode", fields)
        fields, _ = proto.unpack_payload(dec[4].msg_type, dec[4].payload)
        self.assertEqual(fields["expr_base"], proto.ExprBase.SAD)
        self.assertEqual(fields["expr_intensity"], 3)
        self.assertEqual(fields["expr_modifier"], 1)
        self.assertEqual((fields["gaze_x"], fields["gaze_y"]), (-4, 6))
        self.assertEqual(fields["speaking"], 1)
        self.assertEqual(fields["sleep_mode"], proto.SleepMode.SOFT_SLEEP)
        self.assertNotIn("brightness_mode", fields)

    def test_body_sim_expression_gaze_brightness_validation(self) -> None:
        sim = fake_body.BodySim()
        sim.handle_frame(_decode(laptop_mind.build_hello(1)), 0)
        self.assertTrue(sim.connected)

        sim.handle_frame(_decode(laptop_mind.build_expr_set(2, 5, 2, 1, 0)), 10)
        self.assertEqual(sim.state["expr_base"], 5)
        self.assertEqual(sim.state["expr_intensity"], 2)
        self.assertEqual(sim.state["expr_modifier"], 1)

        # Out-of-range expression, intensity or modifier are ignored.
        before = dict(sim.state)
        for bad in (
            laptop_mind.build_expr_set(3, 36, 2, 0, 0),
            laptop_mind.build_expr_set(4, 3, 0, 0, 0),
            laptop_mind.build_expr_set(5, 3, 4, 0, 0),
            laptop_mind.build_expr_set(6, 3, 2, 5, 0),
        ):
            sim.handle_frame(_decode(bad), 20)
        self.assertEqual(sim.state, before)
        self.assertGreaterEqual(sim.rejected, 4)

        sim.handle_frame(_decode(laptop_mind.build_gaze_set(7, 99, -99)), 30)
        self.assertEqual((sim.state["gaze_x"], sim.state["gaze_y"]), (10, -10))
        sim.handle_frame(_decode(laptop_mind.build_brightness(8, 150)), 40)
        self.assertEqual(sim.state["brightness_val"], 100)
        self.assertNotIn("brightness_mode", sim.state)

        # Invalid STATE_SYNC expression keeps existing expression but clamps rest.
        sim.handle_frame(_decode(laptop_mind.build_state_sync(
            9, expr_base=99, expr_intensity=9, expr_modifier=9,
            gaze_x=-50, gaze_y=50, brightness_val=180, speaking=0,
            sleep_mode=proto.SleepMode.SOFT_SLEEP,
        )), 50)
        self.assertEqual(sim.state["expr_base"], 5)
        self.assertEqual(sim.state["expr_intensity"], 2)
        self.assertEqual(sim.state["expr_modifier"], 1)
        self.assertEqual((sim.state["gaze_x"], sim.state["gaze_y"]), (-10, 10))
        self.assertEqual(sim.state["brightness_val"], 100)
        self.assertEqual(sim.state["sleep_mode"], proto.SleepMode.SOFT_SLEEP)

        # Explicit SLEEP_CMD updates the soft-sleep state; invalid modes rejected.
        sim.handle_frame(_decode(laptop_mind.build_sleep_cmd(10, proto.SleepMode.AWAKE)), 60)
        self.assertEqual(sim.state["sleep_mode"], proto.SleepMode.AWAKE)
        before_rejected = sim.rejected
        sim.handle_frame(_decode(laptop_mind.build_sleep_cmd(11, proto.SleepMode.COUNT)), 70)
        self.assertEqual(sim.rejected, before_rejected + 1)
        self.assertEqual(sim.state["sleep_mode"], proto.SleepMode.AWAKE)

    def test_body_sim_30hz_lipsync_and_stale_drop(self) -> None:
        sim = fake_body.BodySim()
        sim.handle_frame(_decode(laptop_mind.build_state_sync(
            1, expr_base=proto.ExprBase.LISTENING, expr_intensity=2,
            expr_modifier=proto.ExprModifier.TALKING, speaking=1,
        )), 0)
        self.assertEqual(sim.state["speaking"], 1)

        last_ts = 0
        last_level = 0
        for i in range(30):
            ts = (i * 33) & 0xFFFF
            level = (i * 7) % 101
            sim.handle_frame(_decode(laptop_mind.build_mouth_level(10 + i, level, ts)), i * 33)
            last_ts = i * 33
            last_level = level
            self.assertEqual(sim.current_mouth_level(i * 33), last_level)
        self.assertEqual(sim.accepted_mouth_frames, 30)

        # Stale after >100 ms without a fresh frame.
        self.assertEqual(sim.current_mouth_level(last_ts + 100), last_level)
        self.assertEqual(sim.current_mouth_level(last_ts + 101), 0)

        # Out-of-order/duplicate sender timestamp is dropped.
        now = last_ts + 33
        before = sim.accepted_mouth_frames
        sim.handle_frame(_decode(laptop_mind.build_mouth_level(100, 50, last_ts)), now)
        self.assertEqual(sim.accepted_mouth_frames, before)
        self.assertEqual(sim.current_mouth_level(now), last_level)

        # Delayed/stale frame (sender ts barely advanced while 400 ms passed).
        sim.handle_frame(_decode(laptop_mind.build_mouth_level(101, 90, (last_ts + 10) & 0xFFFF)),
                         last_ts + 433)
        self.assertEqual(sim.accepted_mouth_frames, before)

        # Fresh frame revives the mouth, speaking=0 closes it.
        sim.handle_frame(_decode(laptop_mind.build_mouth_level(102, 64, (last_ts + 466) & 0xFFFF)),
                         last_ts + 466)
        self.assertEqual(sim.current_mouth_level(last_ts + 466), 64)
        sim.handle_frame(_decode(laptop_mind.build_speaking_state(103, False)), last_ts + 500)
        self.assertEqual(sim.current_mouth_level(last_ts + 500), 0)
        self.assertEqual(sim.state["speaking"], 0)


if __name__ == "__main__":
    unittest.main()
