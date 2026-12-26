import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
BODY_MAIN = ROOT / "firmware_body" / "main"


def _build_and_run(compiler: str, sources: list[pathlib.Path], includes: list[pathlib.Path],
                   harness_name: str, harness_source: str) -> None:
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = pathlib.Path(tmp)
        harness = tmp_path / harness_name
        harness.write_text(harness_source, encoding="utf-8")
        exe = tmp_path / ("test_prog.exe" if sys.platform == "win32" else "test_prog")
        cmd = [compiler, "-O1", "-Wall", "-Wextra", "-std=c11"]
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


OUTBOX_HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "link_outbox.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

#define MAX_REC 96
typedef struct {
    uint8_t type;
    uint8_t flags;
    uint16_t seq;
    uint16_t len;
    uint8_t payload[BUNO_OUTBOX_MAX_PAYLOAD];
} rec_t;

typedef struct {
    rec_t recs[MAX_REC];
    int count;
} tx_log_t;

static bool tx_cb(void *ctx, const buno_outbox_tx_t *f) {
    tx_log_t *log = (tx_log_t *)ctx;
    if (log->count < MAX_REC) {
        rec_t *r = &log->recs[log->count++];
        memset(r, 0, sizeof(*r));
        r->type = f->type;
        r->flags = f->flags;
        r->seq = f->seq;
        r->len = f->len;
        if (f->len > 0 && f->payload != NULL) {
            memcpy(r->payload, f->payload, f->len);
        }
    }
    return true;
}

int main(void) {
    buno_outbox_t ob;
    tx_log_t log;
    buno_outbox_init(&ob);
    memset(&log, 0, sizeof(log));

    uint8_t p1 = 1;
    CHECK(buno_outbox_enqueue(&ob, BUNO_MSG_EVT_TOUCH, 10, &p1, 1, 1000u, tx_cb, &log));
    CHECK(ob.enqueued == 1 && ob.drops == 0);
    CHECK(buno_outbox_pending(&ob) == 1);
    CHECK(log.count == 1);
    CHECK(log.recs[0].type == BUNO_MSG_EVT_TOUCH);
    CHECK(log.recs[0].flags == BUNO_FLAG_ACK_REQ);
    CHECK(log.recs[0].seq == 10 && log.recs[0].len == 1 && log.recs[0].payload[0] == 1);

    /* Not due yet. */
    CHECK(!buno_outbox_process(&ob, 1149u, tx_cb, &log));
    CHECK(log.count == 1);
    /* Retry 1 at +150 ms: same seq, ACK_REQ|IS_RETRY. */
    CHECK(buno_outbox_process(&ob, 1150u, tx_cb, &log));
    CHECK(log.count == 2);
    CHECK(log.recs[1].flags == (BUNO_FLAG_ACK_REQ | BUNO_FLAG_IS_RETRY));
    CHECK(log.recs[1].seq == 10 && log.recs[1].len == 1 && log.recs[1].payload[0] == 1);
    CHECK(buno_outbox_pending(&ob) == 1);

    /* ACK removes it and stops retries. */
    CHECK(buno_outbox_ack(&ob, 10));
    CHECK(!buno_outbox_ack(&ob, 10));
    CHECK(ob.acked == 1);
    CHECK(buno_outbox_pending(&ob) == 0);
    CHECK(!buno_outbox_process(&ob, 1300u, tx_cb, &log));
    CHECK(log.count == 2);

    /* NACK drops immediately. */
    uint8_t p2 = 2;
    CHECK(buno_outbox_enqueue(&ob, BUNO_MSG_EVT_MOTION, 11, &p2, 1, 2000u, tx_cb, &log));
    CHECK(buno_outbox_nack(&ob, 11));
    CHECK(!buno_outbox_nack(&ob, 11));
    CHECK(ob.nacked == 1);
    CHECK(buno_outbox_pending(&ob) == 0);

    /* No ACK: initial + 3 retries, then drop. */
    uint8_t p3 = 3;
    int before = log.count;
    CHECK(buno_outbox_enqueue(&ob, BUNO_MSG_EVT_EDGE, 12, &p3, 1, 3000u, tx_cb, &log));
    CHECK(buno_outbox_process(&ob, 3150u, tx_cb, &log));
    CHECK(buno_outbox_process(&ob, 3300u, tx_cb, &log));
    CHECK(buno_outbox_process(&ob, 3450u, tx_cb, &log));
    CHECK(buno_outbox_pending(&ob) == 1);
    CHECK(log.count == before + 4);
    for (int i = 0; i < 4; ++i) {
        CHECK(log.recs[before + i].seq == 12);
        CHECK(log.recs[before + i].flags == (i == 0 ? BUNO_FLAG_ACK_REQ
                                                     : (BUNO_FLAG_ACK_REQ | BUNO_FLAG_IS_RETRY)));
    }
    CHECK(buno_outbox_process(&ob, 3600u, tx_cb, &log));
    CHECK(buno_outbox_pending(&ob) == 0);
    CHECK(ob.drops == 1);
    CHECK(log.count == before + 4);
    CHECK(!buno_outbox_process(&ob, 4000u, tx_cb, &log));

    /* Capacity 8, rejection on full, clear. */
    uint8_t payload[BUNO_OUTBOX_MAX_PAYLOAD + 1];
    memset(payload, 0xA5, sizeof(payload));
    CHECK(!buno_outbox_enqueue(&ob, BUNO_MSG_EVT_TOUCH, 20, payload,
                               BUNO_OUTBOX_MAX_PAYLOAD + 1, 5000u, tx_cb, &log));
    CHECK(ob.drops == 2);
    CHECK(!buno_outbox_enqueue(&ob, BUNO_MSG_EVT_TOUCH, 21, NULL, 1, 5000u, tx_cb, &log));
    CHECK(ob.drops == 3);
    for (uint16_t i = 0; i < BUNO_OUTBOX_CAPACITY; ++i) {
        payload[0] = (uint8_t)i;
        CHECK(buno_outbox_enqueue(&ob, BUNO_MSG_EVT_TOUCH, (uint16_t)(100 + i),
                                  payload, 1, 5000u, tx_cb, &log));
    }
    CHECK(buno_outbox_pending(&ob) == BUNO_OUTBOX_CAPACITY);
    CHECK(!buno_outbox_enqueue(&ob, BUNO_MSG_EVT_TOUCH, 999, payload, 1, 5000u, tx_cb, &log));
    CHECK(ob.drops == 4);
    CHECK(buno_outbox_ack(&ob, 100));
    CHECK(buno_outbox_pending(&ob) == BUNO_OUTBOX_CAPACITY - 1);
    CHECK(buno_outbox_enqueue(&ob, BUNO_MSG_EVT_TOUCH, 108, payload, 1, 5000u, tx_cb, &log));
    CHECK(buno_outbox_pending(&ob) == BUNO_OUTBOX_CAPACITY);
    buno_outbox_clear(&ob);
    CHECK(buno_outbox_pending(&ob) == 0);

    return fails ? 1 : 0;
}
"""

REFLEX_HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "reflex_logic.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

typedef struct {
    buno_reflex_fsm_t fsm;
    buno_reflex_input_t in;
    buno_reflex_outputs_t out;
    uint32_t now;
} sim_t;

static void sim_init(sim_t *s) {
    memset(s, 0, sizeof(*s));
    buno_reflex_logic_init(&s->fsm);
    s->now = 1000u;
    s->in.drop_reflect_mask = BUNO_DROP_ALL_MASK;
    s->in.imu_valid = true;
    s->in.accel_z_mg = 1000;
    s->in.tof_valid = false;
}

static void sim_step(sim_t *s) {
    s->now += 10u;
    s->in.now_ms = s->now;
    buno_reflex_logic_step(&s->fsm, &s->in, &s->out);
}

static void warm_surface(sim_t *s, int ticks) {
    for (int i = 0; i < ticks; ++i) {
        sim_step(s);
    }
}

static void short_tap(sim_t *s, buno_reflex_outputs_t *ev) {
    bool got = false;
    memset(ev, 0, sizeof(*ev));
    s->in.touch_pressed = true;
    for (int i = 0; i < 6; ++i) {
        sim_step(s);
        if (s->out.emit_touch) { *ev = s->out; got = true; }
    }
    s->in.touch_pressed = false;
    for (int i = 0; i < 6; ++i) {
        sim_step(s);
        if (s->out.emit_touch) { *ev = s->out; got = true; }
    }
    CHECK(got);
}

static void test_touch_tap_and_override_expiry(void) {
    sim_t s;
    sim_init(&s);
    warm_surface(&s, 25);
    CHECK(s.fsm.upright_calibrated);

    buno_reflex_outputs_t ev;
    short_tap(&s, &ev);
    CHECK(ev.emit_touch && ev.touch_kind == BUNO_TOUCH_KIND_TAP);
    CHECK(ev.has_override && ev.expr_base == BUNO_EXPR_BASE_HAPPY && ev.expr_intensity == 2);
    CHECK(ev.sound_req && ev.sound_id == BUNO_SOUND_ID_HAPPY_CHIRP && ev.sound_volume == 70);
    CHECK(!ev.emit_motion && !ev.emit_edge && !ev.emit_obstacle);

    /* Override expires after 800 ms. */
    for (int i = 0; i < 200; ++i) { sim_step(&s); }
    CHECK(!s.out.has_override);

    /* Release without a new press does not emit anything. */
    for (int i = 0; i < 20; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_touch);
    }
}

static void test_touch_long_and_sustained_love(void) {
    sim_t s;
    sim_init(&s);
    warm_surface(&s, 25);
    s.in.touch_pressed = true;

    int touch_events = 0;
    buno_reflex_outputs_t ev;
    memset(&ev, 0, sizeof(ev));
    for (int i = 0; i < 120; ++i) { /* 1200 ms */
        sim_step(&s);
        if (s.out.emit_touch) { ev = s.out; touch_events++; }
    }
    CHECK(touch_events == 1);
    CHECK(ev.touch_kind == BUNO_TOUCH_KIND_LONG);
    CHECK(ev.has_override && ev.expr_base == BUNO_EXPR_BASE_LOVE && ev.expr_intensity == 2);
    CHECK(ev.sound_req && ev.sound_id == BUNO_SOUND_ID_PURR_LOVE);

    /* Still held at 1100 ms: no duplicate event, Love stays active. */
    for (int i = 0; i < 100; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_touch);
    }
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_LOVE);

    s.in.touch_pressed = false;
    for (int i = 0; i < 6; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_touch);
    }
    for (int i = 0; i < 100; ++i) { sim_step(&s); }
    CHECK(!s.out.has_override);
}

static void test_touch_three_taps_is_stroke(void) {
    sim_t s;
    sim_init(&s);
    warm_surface(&s, 25);

    buno_reflex_outputs_t e1, e2, e3;
    short_tap(&s, &e1);
    short_tap(&s, &e2);
    short_tap(&s, &e3);
    CHECK(e1.emit_touch && e1.touch_kind == BUNO_TOUCH_KIND_TAP);
    CHECK(e2.emit_touch && e2.touch_kind == BUNO_TOUCH_KIND_TAP);
    CHECK(e3.emit_touch && e3.touch_kind == BUNO_TOUCH_KIND_STROKE);
    CHECK(e1.sound_id == BUNO_SOUND_ID_HAPPY_CHIRP);
    CHECK(e2.sound_id == BUNO_SOUND_ID_HAPPY_CHIRP);
    CHECK(e3.sound_id == BUNO_SOUND_ID_PURR_LOVE);
    CHECK(e3.has_override && e3.expr_base == BUNO_EXPR_BASE_LOVE && e3.expr_intensity == 2);
}

static void test_lift_and_set_down(void) {
    sim_t s;
    sim_init(&s);
    warm_surface(&s, 25);

    s.in.drop_reflect_mask = 0;
    sim_step(&s);
    CHECK(!s.out.emit_motion);
    sim_step(&s);
    CHECK(s.out.emit_motion && s.out.motion_kind == BUNO_MOTION_EVENT_LIFTED &&
          s.out.motion_param == 0);
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_THINKING &&
          s.out.expr_intensity == 2);
    CHECK(s.out.force_servo_off);
    CHECK(!s.out.sound_req);

    /* No duplicate lift while in the air. */
    for (int i = 0; i < 10; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_motion);
        CHECK(s.out.force_servo_off);
    }

    /* Back on all four feet, calm ~1g -> set down + Relieved/Joy. */
    s.in.drop_reflect_mask = BUNO_DROP_ALL_MASK;
    sim_step(&s);
    CHECK(!s.out.emit_motion);
    sim_step(&s);
    CHECK(s.out.emit_motion && s.out.motion_kind == BUNO_MOTION_EVENT_SET_DOWN);
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_JOY &&
          s.out.expr_intensity == 1);
    CHECK(!s.out.force_servo_off);
    for (int i = 0; i < 10; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_motion);
    }
}

static void test_freefall_and_landing(void) {
    sim_t s;
    sim_init(&s);
    warm_surface(&s, 25);

    s.in.accel_x_mg = 0;
    s.in.accel_y_mg = 0;
    s.in.accel_z_mg = 0;
    s.in.drop_reflect_mask = 0;
    sim_step(&s);
    CHECK(!s.out.emit_motion);
    sim_step(&s);
    CHECK(s.out.emit_motion && s.out.motion_kind == BUNO_MOTION_EVENT_FREE_FALL);
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_SHOCKED &&
          s.out.expr_intensity == 3);
    CHECK(s.out.sound_req && s.out.sound_id == BUNO_SOUND_ID_STARTLED);
    CHECK(s.out.force_servo_off);

    for (int i = 0; i < 5; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_motion);
        CHECK(s.out.force_servo_off);
    }

    s.in.accel_z_mg = 1000;
    s.in.drop_reflect_mask = BUNO_DROP_ALL_MASK;
    bool set_down = false;
    for (int i = 0; i < 5; ++i) {
        sim_step(&s);
        if (s.out.emit_motion && s.out.motion_kind == BUNO_MOTION_EVENT_SET_DOWN) {
            set_down = true;
            CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_JOY);
        }
    }
    CHECK(set_down);
}

static void test_upside_down_uses_calibrated_axis(void) {
    sim_t s;
    sim_init(&s);
    /* Mounted sideways: gravity toward -Y while upright. */
    s.in.accel_y_mg = -1000;
    s.in.accel_z_mg = 0;
    warm_surface(&s, 25);
    CHECK(s.fsm.upright_calibrated);
    CHECK(s.fsm.up_y_mg == -1000);

    s.in.accel_y_mg = 1000;
    sim_step(&s);
    CHECK(!s.out.emit_motion);
    sim_step(&s);
    CHECK(s.out.emit_motion && s.out.motion_kind == BUNO_MOTION_EVENT_UPSIDE_DOWN);
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_CONFUSED &&
          s.out.expr_intensity == 3);
    CHECK(s.out.sound_req && s.out.sound_id == BUNO_SOUND_ID_PUT_ME_DOWN);

    /* Persistent upside-down: no repeated sound, face stays Confused. */
    for (int i = 0; i < 5; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_motion);
        CHECK(!s.out.sound_req);
        CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_CONFUSED);
    }

    s.in.accel_y_mg = -1000;
    for (int i = 0; i < 100; ++i) { sim_step(&s); }
    CHECK(!s.out.has_override);
}

static void test_edge_detect_within_20ms(void) {
    sim_t s;
    sim_init(&s);
    warm_surface(&s, 25);

    s.in.drop_reflect_mask = 0x07u; /* BR lost -> lost mask 0x08 */
    uint32_t start = s.now;
    sim_step(&s);
    CHECK(!s.out.emit_edge);
    sim_step(&s);
    CHECK(s.out.emit_edge);
    CHECK((s.now - start) <= 20u);
    CHECK(s.out.edge_sensor_mask == 0x08u);
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_SURPRISED &&
          s.out.expr_intensity == 3);
    CHECK(s.out.force_servo_off);

    /* Condition persists: override and servo-off remain, no duplicate event. */
    for (int i = 0; i < 10; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_edge);
        CHECK(s.out.force_servo_off);
        CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_SURPRISED);
    }

    /* Restored: stop condition clears and face can expire. */
    s.in.drop_reflect_mask = BUNO_DROP_ALL_MASK;
    sim_step(&s);
    CHECK(!s.out.force_servo_off);
    for (int i = 0; i < 100; ++i) { sim_step(&s); }
    CHECK(!s.out.has_override);
}

static void test_obstacle_trigger_and_hysteresis(void) {
    sim_t s;
    sim_init(&s);
    warm_surface(&s, 25);

    s.in.tof_valid = true;
    s.in.tof_distance_mm = 150;
    sim_step(&s);
    CHECK(s.out.emit_obstacle && s.out.obstacle_mm == 150);
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_THINKING &&
          s.out.expr_intensity == 2);
    CHECK(s.out.force_servo_off);

    s.in.tof_distance_mm = 160; /* hysteresis band keeps active */
    for (int i = 0; i < 10; ++i) {
        sim_step(&s);
        CHECK(!s.out.emit_obstacle);
        CHECK(s.out.force_servo_off);
    }
    s.in.tof_distance_mm = 181; /* must stay clear for 4 ticks */
    for (int i = 0; i < 3; ++i) {
        sim_step(&s);
        CHECK(s.out.force_servo_off);
    }
    sim_step(&s);
    CHECK(!s.out.force_servo_off);
    for (int i = 0; i < 100; ++i) { sim_step(&s); }
    CHECK(!s.out.has_override);

    /* Re-arm after clearing. */
    s.in.tof_distance_mm = 100;
    sim_step(&s);
    CHECK(s.out.emit_obstacle && s.out.obstacle_mm == 100);
}

static void test_shake_annoyed_then_angry(void) {
    sim_t s;
    sim_init(&s);
    warm_surface(&s, 25);

    buno_reflex_outputs_t e1;
    s.in.accel_z_mg = 2000; /* 2 g impulse */
    sim_step(&s);
    e1 = s.out;
    CHECK(e1.emit_motion && e1.motion_kind == BUNO_MOTION_EVENT_SHAKE && e1.motion_param == 1);
    CHECK(e1.has_override && e1.expr_base == BUNO_EXPR_BASE_ANGRY && e1.expr_intensity == 1);

    s.in.accel_z_mg = 1000;
    for (int i = 0; i < 26; ++i) { sim_step(&s); } /* >120 ms cooldown */

    s.in.accel_z_mg = 2000;
    sim_step(&s);
    CHECK(s.out.emit_motion && s.out.motion_kind == BUNO_MOTION_EVENT_SHAKE &&
          s.out.motion_param == 2);
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_ANGRY &&
          s.out.expr_intensity == 1);

    s.in.accel_z_mg = 1000;
    for (int i = 0; i < 26; ++i) { sim_step(&s); }

    s.in.accel_z_mg = 2000;
    sim_step(&s);
    CHECK(s.out.emit_motion && s.out.motion_kind == BUNO_MOTION_EVENT_SHAKE &&
          s.out.motion_param == 3);
    CHECK(s.out.has_override && s.out.expr_base == BUNO_EXPR_BASE_ANGRY &&
          s.out.expr_intensity == 3);
}

static void test_auto_brightness(void) {
    CHECK(buno_reflex_auto_brightness(0) == 25);
    CHECK(buno_reflex_auto_brightness(19) == 25);
    CHECK(buno_reflex_auto_brightness(20) == 40);
    CHECK(buno_reflex_auto_brightness(99) == 40);
    CHECK(buno_reflex_auto_brightness(100) == 60);
    CHECK(buno_reflex_auto_brightness(299) == 60);
    CHECK(buno_reflex_auto_brightness(300) == 80);
    CHECK(buno_reflex_auto_brightness(799) == 80);
    CHECK(buno_reflex_auto_brightness(800) == 100);
    CHECK(buno_reflex_auto_brightness(50000) == 100);
}

int main(void) {
    test_touch_tap_and_override_expiry();
    test_touch_long_and_sustained_love();
    test_touch_three_taps_is_stroke();
    test_lift_and_set_down();
    test_freefall_and_landing();
    test_upside_down_uses_calibrated_axis();
    test_edge_detect_within_20ms();
    test_obstacle_trigger_and_hysteresis();
    test_shake_annoyed_then_angry();
    test_auto_brightness();
    return fails ? 1 : 0;
}
"""

TICK_UTILS_HARNESS = r"""
#include "tick_utils.h"

int main(void) {
    if (buno_ms_to_ticks(5u, 100u) != 1u) return 1;
    if (buno_ms_to_ticks(10u, 100u) != 1u) return 2;
    if (buno_ms_to_ticks(20u, 100u) != 2u) return 3;
    if (buno_ms_to_ticks(33u, 100u) != 3u) return 4;
    if (buno_ms_to_ticks(5u, 1000u) != 5u) return 5;
    return 0;
}
"""


class M3ReflexTests(unittest.TestCase):
    def test_outbox_real_source(self) -> None:
        cc = shutil.which("gcc")
        if not cc:
            self.skipTest("gcc not available")
        _build_and_run(
            cc,
            [BODY_MAIN / "link_outbox.c"],
            [BODY_MAIN],
            "outbox_harness.c",
            OUTBOX_HARNESS,
        )

    def test_reflex_logic_real_source(self) -> None:
        cc = shutil.which("gcc")
        if not cc:
            self.skipTest("gcc not available")
        _build_and_run(
            cc,
            [BODY_MAIN / "reflex_logic.c"],
            [BODY_MAIN],
            "reflex_harness.c",
            REFLEX_HARNESS,
        )

    def test_tick_conversion_never_returns_zero(self) -> None:
        cc = shutil.which("gcc")
        if not cc:
            self.skipTest("gcc not available")
        _build_and_run(
            cc,
            [],
            [BODY_MAIN],
            "tick_utils_harness.c",
            TICK_UTILS_HARNESS,
        )


if __name__ == "__main__":
    unittest.main()
