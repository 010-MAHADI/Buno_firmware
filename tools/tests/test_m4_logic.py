import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MIND_BUNO = ROOT / "firmware_mind" / "main" / "buno"
BODY_MAIN = ROOT / "firmware_body" / "main"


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


EXPRESSION_M4_HARNESS = r"""
#include <stdio.h>
#include "expression.h"
#include "protocol_gen.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

static bool params_sane(const buno_expr_params_t *p) {
    return p->eye_shape < BUNO_EYE_COUNT &&
           p->mouth_type < BUNO_MOUTH_COUNT &&
           p->eye_w > 0 && p->eye_w <= 255 &&
           p->eye_h > 0 && p->eye_h <= 255 &&
           p->mouth_w > 0 && p->mouth_h > 0 &&
           p->mouth_curve >= -10 && p->mouth_curve <= 10 &&
           p->eye_r <= 255 && p->eye_g <= 255 && p->eye_b <= 255;
}

int main(void) {
    CHECK(BUNO_EXPR_BASE_COUNT == 36);
    CHECK(BUNO_EXPR_MODIFIER_COUNT == 5);
    CHECK(BUNO_EXPR_BASE_COUNT * 3 * BUNO_EXPR_MODIFIER_COUNT == 540);

    int combos = 0;
    for (uint8_t base = 0; base < BUNO_EXPR_BASE_COUNT; ++base) {
        const buno_expr_params_t *raw = buno_expr_get_params(base);
        CHECK(raw != NULL);
        if (raw == NULL) continue;
        CHECK(params_sane(raw));
        for (uint8_t intensity = 1; intensity <= 3; ++intensity) {
            for (uint8_t modifier = 0; modifier < BUNO_EXPR_MODIFIER_COUNT; ++modifier) {
                buno_expr_params_t out;
                CHECK(buno_expr_resolve_mod(base, intensity, modifier, &out));
                CHECK(params_sane(&out));
                combos++;
            }
        }
    }
    CHECK(combos == 540);

    /* Modifiers have visible, stable effects on resolved parameters. */
    buno_expr_params_t none, talking, tired, bouncy, bashful;
    CHECK(buno_expr_resolve_mod(BUNO_EXPR_BASE_HAPPY, 2, BUNO_EXPR_MODIFIER_NONE, &none));
    CHECK(buno_expr_resolve_mod(BUNO_EXPR_BASE_HAPPY, 2, BUNO_EXPR_MODIFIER_TALKING, &talking));
    CHECK(buno_expr_resolve_mod(BUNO_EXPR_BASE_HAPPY, 2, BUNO_EXPR_MODIFIER_TIRED, &tired));
    CHECK(buno_expr_resolve_mod(BUNO_EXPR_BASE_HAPPY, 2, BUNO_EXPR_MODIFIER_BOUNCY, &bouncy));
    CHECK(buno_expr_resolve_mod(BUNO_EXPR_BASE_HAPPY, 2, BUNO_EXPR_MODIFIER_BASHFUL, &bashful));
    CHECK(talking.eye_w == none.eye_w && talking.eye_h == none.eye_h);
    CHECK(tired.eye_h < none.eye_h);
    CHECK(tired.mouth_curve < none.mouth_curve);
    CHECK(bouncy.eye_w > none.eye_w && bouncy.eye_h > none.eye_h);
    CHECK(bouncy.mouth_curve > none.mouth_curve);
    CHECK((bashful.accent_flags & BUNO_ACCENT_BLUSH) != 0);
    CHECK(bashful.eye_h < none.eye_h);

    /* New M4 bases render with new vector shapes/accents. */
    const buno_expr_params_t *dizzy = buno_expr_get_params(BUNO_EXPR_BASE_DIZZY);
    CHECK(dizzy != NULL && dizzy->eye_shape == BUNO_EYE_SPIRAL);
    CHECK(dizzy != NULL && (dizzy->accent_flags & BUNO_ACCENT_SPIRAL) != 0);
    const buno_expr_params_t *yawn = buno_expr_get_params(BUNO_EXPR_BASE_YAWN);
    CHECK(yawn != NULL && yawn->mouth_type == BUNO_MOUTH_YAWN);
    const buno_expr_params_t *low = buno_expr_get_params(BUNO_EXPR_BASE_LOW_BATTERY);
    CHECK(low != NULL && (low->accent_flags & BUNO_ACCENT_BATTERY_LOW) != 0);
    const buno_expr_params_t *charge = buno_expr_get_params(BUNO_EXPR_BASE_CHARGING);
    CHECK(charge != NULL && (charge->accent_flags & BUNO_ACCENT_BATTERY_CHARGE) != 0);

    /* Invalid combinations fail without touching output when possible. */
    buno_expr_params_t out;
    CHECK(!buno_expr_resolve_mod(36, 2, 0, &out));
    CHECK(!buno_expr_resolve_mod(0, 0, 0, &out));
    CHECK(!buno_expr_resolve_mod(0, 4, 0, &out));
    CHECK(!buno_expr_resolve_mod(0, 2, 5, &out));
    CHECK(!buno_expr_resolve_mod(0, 2, 0, NULL));

    /* Idle breathing is deterministic, bounded to +/-1 px and periodic. */
    for (uint32_t t = 0; t < 40000; t += 137) {
        int8_t b = buno_idle_breathing(t);
        CHECK(b >= -1 && b <= 1);
        CHECK(b == buno_idle_breathing(t + 2800u));
    }
    CHECK(buno_idle_breathing(0) != buno_idle_breathing(700));
    return fails ? 1 : 0;
}
"""

CLIPS_M4_HARNESS = r"""
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "buno_clips_data.h"
#include "clips.h"
#include "protocol_gen.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

int main(void) {
    static const uint16_t expected_sound[BUNO_EXPR_BASE_COUNT] = {
        BUNO_SOUND_ID_GREETING_CHIRP, BUNO_SOUND_ID_HAPPY_CHIRP,
        BUNO_SOUND_ID_CONTENT_PURR, BUNO_SOUND_ID_GIGGLE,
        BUNO_SOUND_ID_PURR_LOVE, BUNO_SOUND_ID_BOUNCY_BOING,
        BUNO_SOUND_ID_BASHFUL_PEEP, BUNO_SOUND_ID_SURPRISED_POP,
        BUNO_SOUND_ID_ELECTRIC_SHOCK, BUNO_SOUND_ID_THINKING_TICK,
        BUNO_SOUND_ID_CURIOUS_UP, BUNO_SOUND_ID_RELIEVED,
        BUNO_SOUND_ID_HAPPY_CHIRP, BUNO_SOUND_ID_CURIOUS,
        BUNO_SOUND_ID_CURIOUS_UP, BUNO_SOUND_ID_SAD_TONE,
        BUNO_SOUND_ID_CRYING_WAIL, BUNO_SOUND_ID_SLEEPY_SIGH,
        BUNO_SOUND_ID_ANGRY_GROWL, BUNO_SOUND_ID_ALERT_BEEP,
        BUNO_SOUND_ID_OFFLINE_TONE, BUNO_SOUND_ID_BOUNCY_BOING,
        BUNO_SOUND_ID_BASHFUL_PEEP, BUNO_SOUND_ID_CURIOUS,
        BUNO_SOUND_ID_THINKING_TICK, BUNO_SOUND_ID_SAD_TONE,
        BUNO_SOUND_ID_CURIOUS_DOWN, BUNO_SOUND_ID_STARTLED,
        BUNO_SOUND_ID_ANNOYED, BUNO_SOUND_ID_SLEEPY_SIGH,
        BUNO_SOUND_ID_YAWN, BUNO_SOUND_ID_NIGHT_LULLABY,
        BUNO_SOUND_ID_WAKING_CHIRP, BUNO_SOUND_ID_DIZZY_WOBBLE,
        BUNO_SOUND_ID_LOW_BATTERY_BEEP, BUNO_SOUND_ID_CHARGING_HUM,
    };
    CHECK(BUNO_EXPR_BASE_COUNT == 36);
    CHECK(buno_clips_init(buno_clips_json, buno_clips_json_len));
    CHECK(buno_clips_count() == 150);

    for (uint8_t base = 0; base < BUNO_EXPR_BASE_COUNT; ++base) {
        for (uint8_t variant = 0; variant < 4; ++variant) {
            uint16_t clip_id = (uint16_t)(base * 4u + variant + 1u);
            const buno_clip_t *clip = buno_clips_find(clip_id);
            CHECK(clip != NULL);
            if (clip != NULL) {
                CHECK(clip->sound_id == expected_sound[base]);
                CHECK(clip->keyframe_count >= 1u);
            }
        }
    }

    for (uint16_t id = 145; id <= 150; ++id) {
        const buno_clip_t *clip = buno_clips_find(id);
        CHECK(clip != NULL && clip->sound_id > 0u &&
              clip->sound_id <= BUNO_SOUND_ID_COUNT);
    }

    buno_clip_play_state_t play = {
        .active = true, .clip_id = 6, .loop = 0, .intensity = 2, .start_ms = 1000,
    };
    buno_clip_frame_t frame;
    CHECK(buno_clips_eval_current(&play, 1240, &frame));
    CHECK(frame.base == BUNO_EXPR_BASE_HAPPY && frame.gaze_x == -3);
    CHECK(!buno_clips_eval_current(&play, 1900, &frame));

    play.clip_id = 5;
    play.loop = 1;
    play.start_ms = UINT32_MAX - 100u;
    CHECK(buno_clips_eval_current(&play, 50u, &frame));

    buno_clip_catalog_t invalid;
    const char *missing_sound =
        "{\"clips\":[{\"id\":1,\"name\":\"x\",\"duration_ms\":1,"
        "\"keyframes\":[{\"t\":0,\"base\":0,\"intensity\":1,\"modifier\":0}]}]}";
    const char *bad_sound =
        "{\"clips\":[{\"id\":1,\"name\":\"x\",\"sound_id\":35,\"duration_ms\":1,"
        "\"keyframes\":[{\"t\":0,\"base\":0,\"intensity\":1,\"modifier\":0}]}]}";
    CHECK(!buno_clips_parse_json(missing_sound, (uint32_t)strlen(missing_sound), &invalid));
    CHECK(!buno_clips_parse_json(bad_sound, (uint32_t)strlen(bad_sound), &invalid));
    return fails ? 1 : 0;
}
"""


class M4LogicTests(unittest.TestCase):
    def test_expression_36x3x5_and_modifiers(self) -> None:
        cc = shutil.which("gcc")
        if not cc:
            self.skipTest("gcc not available")
        _build_and_run(
            cc,
            [BODY_MAIN / "expression.c"],
            [BODY_MAIN],
            "expression_m4_harness.c",
            EXPRESSION_M4_HARNESS,
        )

    def test_150_clips_have_valid_sound_mappings_and_timelines(self) -> None:
        cc = shutil.which("gcc")
        if not cc:
            self.skipTest("gcc not available")
        _build_and_run(
            cc,
            [
                BODY_MAIN / "clips.c",
                BODY_MAIN / "expression.c",
                BODY_MAIN / "buno_clips_data.c",
            ],
            [BODY_MAIN],
            "clips_m4_harness.c",
            CLIPS_M4_HARNESS,
        )


if __name__ == "__main__":
    unittest.main()
