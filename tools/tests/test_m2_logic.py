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


EMOTION_HARNESS = r"""
#include <cstdio>
#include "emotion_map.h"
#include "protocol_gen.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

struct Case { const char* name; uint8_t base; uint8_t intensity; };

int main() {
    CHECK(BUNO_EXPR_BASE_COUNT == 36);
    CHECK(BUNO_EXPR_MODIFIER_COUNT == 5);

    const Case cases[] = {
        {"neutral", BUNO_EXPR_BASE_NEUTRAL, 2},
        {"happy", BUNO_EXPR_BASE_HAPPY, 2},
        {"laughing", BUNO_EXPR_BASE_LAUGHING, 2},
        {"funny", BUNO_EXPR_BASE_MISCHIEVOUS, 2},
        {"sad", BUNO_EXPR_BASE_SAD, 2},
        {"angry", BUNO_EXPR_BASE_ANGRY, 2},
        {"crying", BUNO_EXPR_BASE_CRYING, 2},
        {"loving", BUNO_EXPR_BASE_LOVE, 2},
        {"sleepy", BUNO_EXPR_BASE_SLEEPY, 2},
        {"delicious", BUNO_EXPR_BASE_JOY, 1},
        {"kissy", BUNO_EXPR_BASE_LOVE, 1},
        {"silly", BUNO_EXPR_BASE_MISCHIEVOUS, 2},
        {"embarrassed", BUNO_EXPR_BASE_EMBARRASSED, 2},
        {"surprised", BUNO_EXPR_BASE_SURPRISED, 2},
        {"shocked", BUNO_EXPR_BASE_SHOCKED, 2},
        {"thinking", BUNO_EXPR_BASE_THINKING, 2},
        {"winking", BUNO_EXPR_BASE_WINK, 2},
        {"cool", BUNO_EXPR_BASE_SMUG, 2},
        {"relaxed", BUNO_EXPR_BASE_JOY, 1},
        {"confident", BUNO_EXPR_BASE_PROUD, 2},
        {"confused", BUNO_EXPR_BASE_CONFUSED, 2},
    };
    for (const auto& c : cases) {
        buno::ExpressionMapping m;
        CHECK(buno::MapXiaoZhiEmotion(c.name, &m));
        CHECK(m.base == c.base);
        CHECK(m.intensity == c.intensity);
        CHECK(m.modifier == BUNO_EXPR_MODIFIER_NONE);
        CHECK(m.base < BUNO_EXPR_BASE_COUNT);
    }

    const Case extras[] = {
        {"robot_2", BUNO_EXPR_BASE_NEUTRAL, 2},
        {"warning", BUNO_EXPR_BASE_ALERT, 2},
        {"cancel", BUNO_EXPR_BASE_ALERT, 2},
        {"cloud_off", BUNO_EXPR_BASE_ALERT, 2},
        {"link", BUNO_EXPR_BASE_ALERT, 2},
        {"download", BUNO_EXPR_BASE_THINKING, 2},
        {"cloud_download", BUNO_EXPR_BASE_THINKING, 2},
        {"offline", BUNO_EXPR_BASE_OFFLINE, 2},
    };
    for (const auto& c : extras) {
        buno::ExpressionMapping m;
        CHECK(buno::MapXiaoZhiEmotion(c.name, &m));
        CHECK(m.base == c.base);
    }

    buno::ExpressionMapping untouched;
    untouched.base = 99;
    untouched.intensity = 99;
    untouched.modifier = 99;
    CHECK(!buno::MapXiaoZhiEmotion("not_a_real_emotion", &untouched));
    CHECK(untouched.base == 99 && untouched.intensity == 99 && untouched.modifier == 99);
    CHECK(!buno::MapXiaoZhiEmotion("", &untouched));
    CHECK(!buno::MapXiaoZhiEmotion(nullptr, &untouched));
    CHECK(!buno::MapXiaoZhiEmotion("neutral", nullptr));
    return fails ? 1 : 0;
}
"""

EXPRESSION_HARNESS = r"""
#include <stdio.h>
#include "expression.h"
#include "protocol_gen.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

int main(void) {
    CHECK(BUNO_EXPR_BASE_COUNT == 36);
    CHECK(BUNO_EXPR_MODIFIER_COUNT == 5);
    CHECK(BUNO_MOUTH_LEVEL_HZ == 30);
    CHECK(BUNO_MOUTH_STALE_MS == 100);

    for (int i = 0; i < BUNO_EXPR_BASE_COUNT; ++i) {
        const buno_expr_params_t *p = buno_expr_get_params((uint8_t)i);
        CHECK(p != NULL);
        if (p == NULL) continue;
        CHECK(p->eye_w > 0 && p->eye_h > 0);
        CHECK(p->mouth_w > 0);
        CHECK(p->eye_shape < BUNO_EYE_COUNT);
        CHECK(p->mouth_type < BUNO_MOUTH_COUNT);
        CHECK(p->mouth_curve >= -10 && p->mouth_curve <= 10);
    }
    CHECK(buno_expr_get_params(BUNO_EXPR_BASE_COUNT) == NULL);
    CHECK(buno_expr_get_params(255) == NULL);
    CHECK(buno_expr_valid_base(0) && buno_expr_valid_base(20) &&
          buno_expr_valid_base(35) && !buno_expr_valid_base(36));
    CHECK(buno_expr_valid_intensity(1) && buno_expr_valid_intensity(2) && buno_expr_valid_intensity(3));
    CHECK(!buno_expr_valid_intensity(0) && !buno_expr_valid_intensity(4));
    CHECK(buno_expr_valid_modifier(0) && buno_expr_valid_modifier(1) &&
          buno_expr_valid_modifier(4) && !buno_expr_valid_modifier(5));

    const buno_expr_params_t *love = buno_expr_get_params(BUNO_EXPR_BASE_LOVE);
    CHECK(love != NULL && love->eye_shape == BUNO_EYE_HEART);
    CHECK((love->accent_flags & BUNO_ACCENT_HEART) != 0);
    const buno_expr_params_t *sleepy = buno_expr_get_params(BUNO_EXPR_BASE_SLEEPY);
    CHECK(sleepy != NULL && (sleepy->accent_flags & BUNO_ACCENT_ZZZ) != 0);
    const buno_expr_params_t *wink = buno_expr_get_params(BUNO_EXPR_BASE_WINK);
    CHECK(wink != NULL && wink->eye_shape == BUNO_EYE_WINK);

    buno_expr_params_t low, mid, high, out;
    CHECK(buno_expr_resolve(BUNO_EXPR_BASE_HAPPY, 1, &low));
    CHECK(buno_expr_resolve(BUNO_EXPR_BASE_HAPPY, 2, &mid));
    CHECK(buno_expr_resolve(BUNO_EXPR_BASE_HAPPY, 3, &high));
    CHECK(low.eye_w < mid.eye_w && mid.eye_w < high.eye_w);
    CHECK(low.eye_h < mid.eye_h && mid.eye_h < high.eye_h);
    CHECK(low.mouth_w < mid.mouth_w && mid.mouth_w < high.mouth_w);
    CHECK(low.mouth_curve < mid.mouth_curve && mid.mouth_curve < high.mouth_curve);
    CHECK(!buno_expr_resolve(36, 2, &out));
    CHECK(!buno_expr_resolve(BUNO_EXPR_BASE_HAPPY, 0, &out));
    CHECK(!buno_expr_resolve(BUNO_EXPR_BASE_HAPPY, 4, &out));
    CHECK(!buno_expr_resolve(BUNO_EXPR_BASE_HAPPY, 2, NULL));

    /* Idle animation: deterministic, in-range, and blinks periodically. */
    buno_idle_t a, b;
    buno_idle_init(&a, 1000, 0x42554E4Fu);
    buno_idle_init(&b, 1000, 0x42554E4Fu);
    bool saw_blink = false;
    uint32_t blink_start = 0;
    uint32_t max_blink_span = 0;
    bool prev_blink = false;
    for (uint32_t t = 1000; t <= 15000; t += 33) {
        bool blink_a = false, blink_b = false;
        int8_t dx_a = 0, dy_a = 0, dx_b = 0, dy_b = 0;
        buno_idle_update(&a, t, &blink_a, &dx_a, &dy_a);
        buno_idle_update(&b, t, &blink_b, &dx_b, &dy_b);
        CHECK(blink_a == blink_b && dx_a == dx_b && dy_a == dy_b);
        CHECK(dx_a >= -3 && dx_a <= 3);
        CHECK(dy_a >= -2 && dy_a <= 2);
        if (blink_a) {
            saw_blink = true;
            if (!prev_blink) blink_start = t;
            uint32_t span = t - blink_start;
            if (span > max_blink_span) max_blink_span = span;
        }
        prev_blink = blink_a;
    }
    CHECK(saw_blink);
    CHECK(max_blink_span <= 200);

    /* Lip-sync: fresh frames, timestamp validation, 100 ms staleness. */
    buno_lipsync_t ls;
    buno_lipsync_init(&ls);
    CHECK(buno_lipsync_current_level(&ls, 100) == 0);
    CHECK(buno_lipsync_on_frame(&ls, 42, 1000, 1000));
    CHECK(buno_lipsync_current_level(&ls, 1000) == 42);
    CHECK(buno_lipsync_current_level(&ls, 1100) == 42);
    CHECK(buno_lipsync_current_level(&ls, 1101) == 0);
    CHECK(!buno_lipsync_on_frame(&ls, 55, 1000, 1033));
    CHECK(!buno_lipsync_on_frame(&ls, 55, 900, 1033));
    CHECK(buno_lipsync_on_frame(&ls, 55, 1033, 1033));
    CHECK(buno_lipsync_current_level(&ls, 1033) == 55);
    CHECK(!buno_lipsync_on_frame(&ls, 77, 1040, 1500)); /* delayed >100 ms */
    CHECK(buno_lipsync_current_level(&ls, 1100) == 55);
    CHECK(buno_lipsync_on_frame(&ls, 250, 1066, 1066));
    CHECK(buno_lipsync_current_level(&ls, 1066) == 100);

    /* u16 timestamp wrap-around is accepted when progress is monotonic. */
    buno_lipsync_init(&ls);
    CHECK(buno_lipsync_on_frame(&ls, 30, 65500, 1000));
    CHECK(buno_lipsync_on_frame(&ls, 60, 30, 1066));
    CHECK(buno_lipsync_current_level(&ls, 1066) == 60);

    buno_lipsync_reset(&ls);
    CHECK(buno_lipsync_current_level(&ls, 1066) == 0);
    CHECK(!buno_lipsync_on_frame(NULL, 1, 1, 1));
    CHECK(buno_lipsync_current_level(NULL, 1) == 0);
    return fails ? 1 : 0;
}
"""


class M2LogicTests(unittest.TestCase):
    def test_emotion_map_real_source(self) -> None:
        cxx = shutil.which("g++")
        if not cxx:
            self.skipTest("g++ not available")
        _build_and_run(
            cxx,
            [MIND_BUNO / "emotion_map.cc"],
            [MIND_BUNO],
            "emotion_harness.cpp",
            EMOTION_HARNESS,
        )

    def test_mind_mcp_set_emotion_uses_shared_emotion_map(self) -> None:
        link_cc = (MIND_BUNO / "link.cc").read_text(encoding="utf-8")
        link_h = (MIND_BUNO / "link.h").read_text(encoding="utf-8")

        self.assertIn("bool SetEmotion(const char* emotion);", link_h)

        tool_start = link_cc.index('"self.buno.set_emotion"')
        tool_end = link_cc.index("});", tool_start)
        tool = link_cc[tool_start:tool_end]
        self.assertIn('Property("emotion", kPropertyTypeString)', tool)
        self.assertIn('emotion must not be empty', tool)
        self.assertIn('Unknown emotion: ', tool)
        self.assertIn("SetEmotion(emotion.c_str())", tool)

        set_emotion_start = link_cc.index("bool Link::SetEmotion(const char* emotion)")
        set_emotion_end = link_cc.index("\n}\n", set_emotion_start)
        body = link_cc[set_emotion_start:set_emotion_end]
        self.assertIn("MapXiaoZhiEmotion(emotion, &mapped)", body)
        self.assertIn(
            "SetExpression(mapped.base, mapped.intensity, mapped.modifier, 0)",
            body,
        )
        self.assertIn("return false;", body)
        self.assertIn("return true;", body)

    def test_expression_and_lipsync_real_source(self) -> None:
        cc = shutil.which("gcc")
        if not cc:
            self.skipTest("gcc not available")
        _build_and_run(
            cc,
            [BODY_MAIN / "expression.c"],
            [BODY_MAIN],
            "expression_harness.c",
            EXPRESSION_HARNESS,
        )


if __name__ == "__main__":
    unittest.main()
