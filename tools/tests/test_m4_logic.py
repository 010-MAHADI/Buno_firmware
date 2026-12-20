import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MIND_BUNO = ROOT / "firmware_mind" / "main" / "buno"
BODY_MAIN = ROOT / "firmware_body" / "main"
CLIP_JSON = BODY_MAIN / "buno_clips.json"
STATUS_MD = ROOT / "docs" / "STATUS.md"
sys.path.insert(0, str(ROOT / "tools"))
import buno_protocol as proto  # noqa: E402
import fake_body  # noqa: E402
import laptop_mind  # noqa: E402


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

MOOD_M4_HARNESS = r"""
#include <stdio.h>
#include "mood.h"
#include "protocol_gen.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

int main(void) {
    buno::MoodEngine mood;
    buno::MoodState state = mood.Snapshot(1000);
    CHECK(state.valence == 50 && state.arousal == 35 && state.energy == 75);
    mood.ObserveExpression(BUNO_EXPR_BASE_CRYING, 1100);
    state = mood.Snapshot(1100);
    CHECK(state.valence < 50 && state.arousal > 35);
    mood.ObserveTouch(BUNO_TOUCH_KIND_STROKE, 1200);
    state = mood.Snapshot(1200);
    CHECK(state.social > 35 && state.valence > 40);

    uint16_t first = mood.SelectClipId(BUNO_EXPR_BASE_HAPPY, 1300);
    uint16_t second = mood.SelectClipId(BUNO_EXPR_BASE_HAPPY, 1400);
    CHECK(first >= 6 && first <= 7);
    CHECK(second >= 6 && second <= 7);
    CHECK(first != second);
    CHECK(mood.SelectClipId(BUNO_EXPR_BASE_COUNT, 1500) == 0);

    mood.ObserveExpression(BUNO_EXPR_BASE_CRYING, 1500);
    const uint8_t before_decay = mood.Snapshot(1500).valence;
    state = mood.Snapshot(200000);
    CHECK(state.valence > before_decay && state.valence <= 50);
    CHECK(state.social < 53);
    return fails ? 1 : 0;
}
"""

SOUND_M4_HARNESS = r"""
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "protocol_gen.h"
#include "sound_synth.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

static uint32_t hash_samples(const int16_t *samples, size_t count) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < count; ++i) {
        hash = (hash ^ (uint16_t)samples[i]) * 16777619u;
    }
    return hash;
}

int main(void) {
    int16_t frame[320];
    for (uint16_t id = 1; id <= BUNO_SOUND_ID_COUNT; ++id) {
        CHECK(buno::SoundIdIsValid(id));
        const uint32_t samples = buno::SoundDurationSamples(id, 16000);
        CHECK(samples > 0 && samples <= 8000);
        CHECK(buno::RenderSoundFrame(id, 80, 16000, 0, frame, 320));
        int peak = 0;
        for (size_t i = 0; i < 320; ++i) {
            int sample = frame[i] < 0 ? -frame[i] : frame[i];
            if (sample > peak) peak = sample;
        }
        CHECK(peak > 0 && peak <= 5600);
    }
    CHECK(!buno::SoundIdIsValid(0));
    CHECK(!buno::SoundIdIsValid(BUNO_SOUND_ID_COUNT + 1));
    CHECK(!buno::RenderSoundFrame(1, 101, 16000, 0, frame, 320));

    int16_t giggle[320], cry[320], shock[320];
    CHECK(buno::RenderSoundFrame(BUNO_SOUND_ID_GIGGLE, 80, 16000, 0, giggle, 320));
    CHECK(buno::RenderSoundFrame(BUNO_SOUND_ID_CRYING_WAIL, 80, 16000, 0, cry, 320));
    CHECK(buno::RenderSoundFrame(BUNO_SOUND_ID_ELECTRIC_SHOCK, 80, 16000, 0, shock, 320));
    CHECK(hash_samples(giggle, 320) != hash_samples(cry, 320));
    CHECK(hash_samples(cry, 320) != hash_samples(shock, 320));
    CHECK(buno::RenderSoundFrame(1, 100, 16000, 9000, frame, 320));
    for (int16_t sample : frame) CHECK(sample == 0);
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

    def test_150_clip_json_sound_mappings(self) -> None:
        catalog = json.loads(CLIP_JSON.read_text(encoding="utf-8"))
        clips = catalog["clips"]
        status = STATUS_MD.read_text(encoding="utf-8")
        self.assertEqual(catalog["count"], 150)
        self.assertEqual([clip["id"] for clip in clips], list(range(1, 151)))
        self.assertTrue(all(1 <= clip["sound_id"] <= 34 for clip in clips))
        for base in range(36):
            ids = [clip["sound_id"] for clip in clips[base * 4 : base * 4 + 4]]
            self.assertEqual(len(set(ids)), 1)
        self.assertEqual(clips[3 * 4 + 1]["sound_id"], 11)  # LAUGHING -> GIGGLE
        self.assertEqual(clips[16 * 4 + 1]["sound_id"], 34)  # CRYING -> CRYING_WAIL
        self.assertEqual(clips[8 * 4 + 1]["sound_id"], 33)  # SHOCKED -> ELECTRIC_SHOCK
        rows = re.findall(
            r"^\| ([A-Z_]+) \| (\d+)–(\d+) \| (\d+) \| ([A-Z_]+) \|$",
            status,
            re.MULTILINE,
        )
        self.assertEqual(len(rows), 36)
        sound_names = {
            value: name
            for name, value in vars(proto.SoundId).items()
            if name.isupper() and isinstance(value, int) and name != "COUNT"
        }
        for base, first_id, last_id, sound_id, effect in rows:
            for clip_id in range(int(first_id), int(last_id) + 1):
                clip = clips[clip_id - 1]
                self.assertTrue(clip["name"].startswith(f"{base}_"))
                self.assertEqual(clip["sound_id"], int(sound_id), clip["name"])
            self.assertEqual(sound_names[int(sound_id)], effect)
        ambient_rows = re.findall(
            r"`(14[5-9]|150) (AMBIENT_[A-Z_]+) → (\d+) ([A-Z_]+)`",
            status,
        )
        self.assertEqual(len(ambient_rows), 6)
        for clip_id, name, sound_id, effect in ambient_rows:
            clip = clips[int(clip_id) - 1]
            self.assertEqual((clip["name"], clip["sound_id"]),
                             (name, int(sound_id)))
            self.assertEqual(sound_names[int(sound_id)], effect)

    def test_clip_play_routes_mapped_sound_req_to_mind(self) -> None:
        body = fake_body.BodySim()
        mind = laptop_mind.MindSim()
        clip_frame = proto.Frame.decode(
            laptop_mind.build_clip_play(1, 66, loop=0, intensity=3)[:-1]
        )
        self.assertTrue(body.handle_frame(clip_frame, 0))
        sound_frames = body.take_pending()
        self.assertEqual(len(sound_frames), 1)
        sound = sound_frames[0]
        self.assertEqual(sound.msg_type, proto.MsgId.SOUND_REQ)
        replies = mind.handle_frame(sound, 10)
        self.assertEqual(replies, [])
        self.assertEqual(mind.sound_requests, [(proto.SoundId.CRYING_WAIL, 75)])

        invalid_sound = proto.Frame(
            proto.MsgId.SOUND_REQ,
            0,
            2,
            proto.pack_payload(proto.MsgId.SOUND_REQ, proto.SoundId.COUNT + 1, 101),
        )
        self.assertEqual(mind.handle_frame(invalid_sound, 15), [])
        self.assertEqual(mind.sound_requests, [(proto.SoundId.CRYING_WAIL, 75)])
        self.assertEqual(mind.rejected, 1)

        invalid_clip = proto.Frame.decode(
            laptop_mind.build_clip_play(2, 151, loop=0, intensity=2)[:-1]
        )
        self.assertFalse(body.handle_frame(invalid_clip, 20))
        self.assertEqual(body.take_pending(), [])

    def test_mood_engine_real_source(self) -> None:
        cxx = shutil.which("g++")
        if not cxx:
            self.skipTest("g++ not available")
        _build_and_run(
            cxx,
            [MIND_BUNO / "mood.cc"],
            [MIND_BUNO],
            "mood_m4_harness.cpp",
            MOOD_M4_HARNESS,
        )

    def test_sound_synthesis_real_source(self) -> None:
        cxx = shutil.which("g++")
        if not cxx:
            self.skipTest("g++ not available")
        _build_and_run(
            cxx,
            [MIND_BUNO / "sound_synth.cc"],
            [MIND_BUNO],
            "sound_m4_harness.cpp",
            SOUND_M4_HARNESS,
        )


if __name__ == "__main__":
    unittest.main()
