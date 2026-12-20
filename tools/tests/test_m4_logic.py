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


if __name__ == "__main__":
    unittest.main()
