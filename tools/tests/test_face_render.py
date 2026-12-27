import pathlib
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


FACE_HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "face_render.h"
#include "protocol_gen.h"

#define W 240
#define H 240
#define MAX_PIX (320 * 240)
static uint16_t fb[MAX_PIX];
static uint16_t fb2[MAX_PIX];

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fails++; \
    } \
} while (0)

#define CHECK_MSG(cond, ...) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s :: ", __FILE__, __LINE__, #cond); \
        fprintf(stderr, __VA_ARGS__); \
        fprintf(stderr, "\n"); \
        fails++; \
    } \
} while (0)

static int r5(uint16_t c) { return (int)((c >> 11) & 31u); }
static int g6(uint16_t c) { return (int)((c >> 5) & 63u); }
static int b5(uint16_t c) { return (int)(c & 31u); }
static double px(int32_t q4) { return (double)q4 / 16.0; }
static double dabs(double v) { return v < 0.0 ? -v : v; }

static int is_cyan_family(uint16_t c) {
    int r = r5(c);
    int g = g6(c);
    int b = b5(c);
    if (c == 0u) return 1;
    if (r > 20) return 0;
    /* Ignore the green/blue ratio on very dark AA/glow pixels: RGB565 blue
     * has one fewer bit and drops below one LSB first when faint layers
     * overlap. */
    if (g < 16 && b < 16) return 1;
    return (b * 63 + 32) >= (g * 31);
}

static int count_nonblack(const uint16_t *p, int w, int h) {
    int n = 0;
    for (int i = 0; i < w * h; ++i) {
        if (p[i] != 0u) n++;
    }
    return n;
}

static int count_nonblack_rect(const uint16_t *p, int w,
                               int x0, int y0, int x1, int y1) {
    int n = 0;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            if (p[y * w + x] != 0u) n++;
        }
    }
    return n;
}

static int count_match(const uint16_t *p, int w, int h, int min_r5, int min_g6, int min_b5) {
    int n = 0;
    for (int i = 0; i < w * h; ++i) {
        uint16_t c = p[i];
        if (c != 0u && r5(c) >= min_r5 && g6(c) >= min_g6 && b5(c) >= min_b5) n++;
    }
    return n;
}

static void check_pure_black_frame(const uint16_t *p, int w, int h, int min_bottom_row) {
    CHECK(p[0] == 0u);
    CHECK(p[w - 1] == 0u);
    CHECK(p[(h - 1) * w] == 0u);
    CHECK(p[(h - 1) * w + (w - 1)] == 0u);
    int bottom = 0;
    for (int y = min_bottom_row; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (p[y * w + x] != 0u) bottom++;
        }
    }
    CHECK_MSG(bottom == 0, "non-black pixels below face: %d", bottom);
}

static void test_static_layout(void) {
    static buno_face_t face;

    /* Bench geometry 240x240, neutral intensity 2. */
    buno_face_init(&face, W, H, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    CHECK(face.left_shape == BUNO_FACE_SHAPE_ROUND_RECT);
    CHECK(face.right_shape == BUNO_FACE_SHAPE_ROUND_RECT);
    /* Reference-matched layout: ~81.6x69.9 squircle eyes (aspect 400/342),
     * centre spacing 1.475 x eye width, slightly above vertical middle. */
    CHECK_MSG(dabs(px(face.left_cx_q4) - 59.875) < 0.6, "left_cx=%.2f", px(face.left_cx_q4));
    CHECK_MSG(dabs(px(face.right_cx_q4) - 180.125) < 0.6, "right_cx=%.2f", px(face.right_cx_q4));
    CHECK_MSG(dabs(px(face.eye_cy_q4) - 108.0) < 0.6, "eye_cy=%.2f", px(face.eye_cy_q4));
    CHECK_MSG(dabs(px(face.left_w_q4) - 81.5625) < 0.6, "left_w=%.2f", px(face.left_w_q4));
    CHECK_MSG(dabs(px(face.left_h_q4) - 69.875) < 0.6, "left_h=%.2f", px(face.left_h_q4));
    CHECK_MSG(dabs(px(face.left_radius_q4) - 27.1875) < 0.6, "left_r=%.2f", px(face.left_radius_q4));
    CHECK(face.left_w_q4 == face.right_w_q4);
    CHECK(face.left_h_q4 == face.right_h_q4);
    double aspect = (double)face.left_w_q4 / (double)face.left_h_q4;
    CHECK_MSG(aspect > 1.15 && aspect < 1.18, "eye aspect=%.3f", aspect);
    CHECK(face.color_r == 0 && face.color_g == 240 && face.color_b == 255);

    /* Solid cyan eye cores, pure black everywhere else. */
    const uint16_t cyan = (uint16_t)(((240u & 0xFCu) << 3) | (255u >> 3));
    CHECK_MSG(fb[108 * W + 60] == cyan, "left core=0x%04X", fb[108 * W + 60]);
    CHECK_MSG(fb[108 * W + 180] == cyan, "right core=0x%04X", fb[108 * W + 180]);
    CHECK(fb[108 * W + 120] == 0u); /* gap between eyes stays black */
    CHECK(fb[20 * W + 120] == 0u);
    check_pure_black_frame(fb, W, H, 215);

    /* Squircle contour: near-diagonal corner pixels stay filled (a plain
     * rounded rectangle with r~27 would cut them), while the far corner and
     * area outside the rim stay black (no broad halo like the old glow). */
    CHECK_MSG(fb[77 * W + 29] != 0u, "squircle corner should be filled");
    CHECK_MSG(fb[76 * W + 23] == 0u, "outside squircle corner should be black");
    CHECK_MSG(fb[108 * W + 17] == 0u, "no broad outer halo");
    CHECK(fb[108 * W + 19] != 0u);

    /* Reference inner rim gradient: edge is darker teal than the bright core,
     * still cyan-family, then ramps to full brightness inside. */
    uint16_t rim_px = fb[108 * W + 20];
    CHECK_MSG(g6(rim_px) < g6(cyan) - 8,
              "rim should be dimmer than core: rim g6=%d core g6=%d",
              g6(rim_px), g6(cyan));
    CHECK_MSG(g6(rim_px) > g6(cyan) / 2, "rim too dark: g6=%d", g6(rim_px));
    CHECK(is_cyan_family(rim_px));
    CHECK_MSG(g6(fb[108 * W + 27]) >= g6(cyan) - 2,
              "interior should be full brightness: g6=%d", g6(fb[108 * W + 27]));

    int total = 0;
    int bad_color = 0;
    int white = 0;
    for (int i = 0; i < W * H; ++i) {
        uint16_t c = fb[i];
        if (c == 0u) continue;
        total++;
        if (c == 0xFFFFu) white++;
        /* Neutral must stay in the cyan family: low red, blue >= green.
         * The +32 tolerance absorbs RGB565 5/6-bit truncation on faint glow. */
        if (!is_cyan_family(c)) bad_color++;
    }
    CHECK_MSG(total > 8000 && total < 26000, "nonblack=%d", total);
    CHECK_MSG(bad_color == 0, "non-cyan pixels=%d", bad_color);
    CHECK_MSG(white == 0, "white pixels=%d", white);
    /* No mouth/status pixels in the lower face area. */
    CHECK(count_nonblack_rect(fb, W, 40, 180, 200, 215) == 0);

    /* Parametric landscape layout 296x240 (final panel width). */
    const int LW = 296;
    buno_face_init(&face, (uint16_t)LW, H, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    CHECK_MSG(dabs(px(face.left_cx_q4) - 79.8125) < 0.6, "landscape left=%.2f",
              px(face.left_cx_q4));
    CHECK_MSG(dabs(px(face.right_cx_q4) - 216.1875) < 0.6, "landscape right=%.2f",
              px(face.right_cx_q4));
    CHECK_MSG(dabs(px(face.left_h_q4) - 79.25) < 0.6, "landscape h=%.2f", px(face.left_h_q4));
    CHECK_MSG(dabs(px(face.left_w_q4) - 92.5) < 0.6, "landscape w=%.2f", px(face.left_w_q4));
    CHECK(fb[108 * LW + 80] == cyan);
    CHECK(fb[108 * LW + 216] == cyan);
    CHECK(fb[108 * LW + 148] == 0u);
    double land_aspect = (double)face.left_w_q4 / (double)face.left_h_q4;
    CHECK_MSG(land_aspect > 1.15 && land_aspect < 1.18, "landscape aspect=%.3f", land_aspect);
    check_pure_black_frame(fb, LW, H, 215);
}

static void test_all_expressions(void) {
    static buno_face_t face;
    static const uint8_t expected_shape[BUNO_EXPR_BASE_COUNT] = {
        [BUNO_EXPR_BASE_NEUTRAL] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_HAPPY] = BUNO_FACE_SHAPE_HAPPY_ARC,
        [BUNO_EXPR_BASE_JOY] = BUNO_FACE_SHAPE_HAPPY_ARC,
        [BUNO_EXPR_BASE_LAUGHING] = BUNO_FACE_SHAPE_HAPPY_ARC,
        [BUNO_EXPR_BASE_LOVE] = BUNO_FACE_SHAPE_HEART,
        [BUNO_EXPR_BASE_MISCHIEVOUS] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_EMBARRASSED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_SURPRISED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_SHOCKED] = BUNO_FACE_SHAPE_X,
        [BUNO_EXPR_BASE_THINKING] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_WINK] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_SMUG] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_PROUD] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_CONFUSED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_LISTENING] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_SAD] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_CRYING] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_SLEEPY] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_ANGRY] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_ALERT] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_OFFLINE] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_EXCITED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_SHY] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_CURIOUS] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_SUSPICIOUS] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_DISAPPOINTED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_WORRIED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_SCARED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_ANNOYED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_BORED] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_YAWN] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_ASLEEP] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_WAKING] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_DIZZY] = BUNO_FACE_SHAPE_SPIRAL,
        [BUNO_EXPR_BASE_LOW_BATTERY] = BUNO_FACE_SHAPE_ROUND_RECT,
        [BUNO_EXPR_BASE_CHARGING] = BUNO_FACE_SHAPE_HAPPY_ARC,
    };

    /* Baseline geometry at t=0 (no breath/bounce offset yet). */
    buno_face_init(&face, W, H, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    int32_t n_left_w = face.left_w_q4;
    int32_t n_left_h = face.left_h_q4;
    int32_t n_eye_cy = face.eye_cy_q4;

    for (int base = 0; base < BUNO_EXPR_BASE_COUNT; ++base) {
        buno_face_init(&face, W, H, 0, 0x1234567u + (uint32_t)base);
        buno_face_render(&face, (uint8_t)base, 2, BUNO_EXPR_MODIFIER_NONE,
                         0, 0, false, 0, 0, fb);
        CHECK_MSG(face.left_shape == expected_shape[base], "base %d left_shape=%u", base, face.left_shape);
        CHECK(face.right_shape == expected_shape[base]);
        check_pure_black_frame(fb, W, H, 215);
        int total = count_nonblack(fb, W, H);
        CHECK_MSG(total > 400, "base %d nonblack=%d", base, total);
        int white = 0;
        for (int i = 0; i < W * H; ++i) {
            if (fb[i] == 0xFFFFu) white++;
        }
        CHECK_MSG(white == 0, "base %d white=%d", base, white);

        int special_cyan = (base == BUNO_EXPR_BASE_LOVE || base == BUNO_EXPR_BASE_SHOCKED ||
                            base == BUNO_EXPR_BASE_ANGRY || base == BUNO_EXPR_BASE_ANNOYED);
        if (!special_cyan) {
            int bad = 0;
            for (int i = 0; i < W * H; ++i) {
                if (!is_cyan_family(fb[i])) bad++;
            }
            CHECK_MSG(bad == 0, "base %d non-cyan=%d", base, bad);
        }

        if (base == BUNO_EXPR_BASE_LOVE) {
            int pink = 0;
            for (int i = 0; i < W * H; ++i) {
                uint16_t c = fb[i];
                if (c != 0u && r5(c) >= 24 && b5(c) >= 12) pink++;
            }
            CHECK_MSG(pink > 500, "love pink=%d", pink);
        }
        if (base == BUNO_EXPR_BASE_SHOCKED) {
            int yellow = 0;
            for (int i = 0; i < W * H; ++i) {
                uint16_t c = fb[i];
                if (c != 0u && r5(c) >= 24 && g6(c) >= 45 && b5(c) <= 16) yellow++;
            }
            CHECK_MSG(yellow > 500, "shock yellow=%d", yellow);
        }
        if (base == BUNO_EXPR_BASE_WINK) {
            CHECK_MSG(face.right_h_q4 * 4 < face.left_h_q4,
                      "wink right_h=%d left_h=%d", face.right_h_q4, face.left_h_q4);
        }
        if (base == BUNO_EXPR_BASE_THINKING) {
            CHECK(face.right_w_q4 < face.left_w_q4);
            CHECK(face.right_h_q4 < face.left_h_q4);
            int dots = count_nonblack_rect(fb, W, 175, 0, W, 49);
            CHECK_MSG(dots > 8, "thinking dots=%d", dots);
        }
        if (base == BUNO_EXPR_BASE_SLEEPY) {
            CHECK(face.left_h_q4 < n_left_h * 7 / 10);
        }
        if (base == BUNO_EXPR_BASE_SURPRISED) {
            CHECK(face.left_h_q4 > n_left_h * 11 / 10);
        }
        if (base == BUNO_EXPR_BASE_LISTENING) {
            CHECK(face.left_w_q4 > n_left_w);
            CHECK(face.left_h_q4 > n_left_h);
        }
        if (base == BUNO_EXPR_BASE_ANGRY) {
            CHECK(face.left_tilt_q8 > 0);
            CHECK(face.right_tilt_q8 < 0);
            CHECK(face.left_h_q4 < n_left_h);
        }
        if (base == BUNO_EXPR_BASE_SAD) {
            CHECK(face.left_tilt_q8 > 0);
            CHECK(face.right_tilt_q8 < 0);
            CHECK(face.eye_cy_q4 >= n_eye_cy + 16); /* gaze down */
            CHECK(face.gaze_y_q4 >= 32);
        }
    }

    /* Neutral has no thought bubbles above the right eye. */
    buno_face_init(&face, W, H, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    CHECK(count_nonblack_rect(fb, W, 175, 0, W, 49) == 0);

    /* Crying tears fall from outer corners; sad has no falling tears. */
    buno_face_init(&face, W, H, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_CRYING, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    buno_face_render(&face, BUNO_EXPR_BASE_CRYING, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 850, fb);
    int tears = count_nonblack_rect(fb, W, 0, 170, W, 232);
    CHECK_MSG(tears > 20, "crying tears=%d", tears);
    CHECK(count_nonblack_rect(fb, W, 0, 232, W, H) == 0);

    buno_face_init(&face, W, H, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_SAD, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    buno_face_render(&face, BUNO_EXPR_BASE_SAD, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 850, fb);
    CHECK(count_nonblack_rect(fb, W, 0, 170, W, 232) == 0);
}

static void test_transition(void) {
    static buno_face_t face;
    const uint32_t start = 120;
    buno_face_init(&face, W, H, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 100, fb);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, start, fb);
    double neutral_h = px(face.left_h_q4);

    double max_h = 0.0;
    double min_h = 1e9;
    double final_h1 = 0.0;
    double final_h2 = 0.0;

    buno_face_render(&face, BUNO_EXPR_BASE_SLEEPY, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, start, fb);
    CHECK_MSG(face.trans_dur_ms >= 150 && face.trans_dur_ms <= 300,
              "transition dur=%u", face.trans_dur_ms);
    CHECK(face.has_prev);
    for (uint32_t t = start + 10; t <= start + 440; t += 10) {
        buno_face_render(&face, BUNO_EXPR_BASE_SLEEPY, 2, BUNO_EXPR_MODIFIER_NONE,
                         0, 0, false, 0, t, fb);
        double h = px(face.left_h_q4);
        int32_t rel = (int32_t)(t - start);
        if (rel >= 20 && rel <= 80 && h > max_h) max_h = h;
        if (rel >= 120 && rel <= 190 && h < min_h) min_h = h;
        if (rel == 300) final_h1 = h;
        if (rel == 320) final_h2 = h;
    }
    CHECK(!face.has_prev);
    CHECK_MSG(max_h > neutral_h + 2.0, "anticipation max=%.2f neutral=%.2f", max_h, neutral_h);
    double final_h = (final_h1 + final_h2) / 2.0;
    double expected_h = 69.875 * 136.0 / 256.0;
    CHECK_MSG(min_h < final_h - 2.0, "overshoot min=%.2f final=%.2f", min_h, final_h);
    CHECK_MSG(dabs(final_h - expected_h) < 1.5, "final=%.2f expected=%.2f", final_h, expected_h);
}

static void test_blink(void) {
    static buno_face_t face;
    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);

    int triggered = 0;
    int finished = 0;
    uint32_t trig_t = 0;
    uint32_t full_close_t = 0;
    double open_h = 0.0;
    double h_min = 1e9;
    double h_max = 0.0;
    int32_t q_min = 0;
    int32_t q_max = -1000;

    for (uint32_t t = 0; t <= 6200; t += 16) {
        buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                         0, 0, false, 0, t, fb);
        if (!triggered) {
            if (face.blink_active) {
                triggered = 1;
                trig_t = face.blink_t0;
                open_h = px(face.left_h_q4);
                CHECK_MSG(face.blink_close_ms >= 80 && face.blink_close_ms <= 115,
                          "close=%u", face.blink_close_ms);
                CHECK_MSG(face.blink_hold_ms == 40, "hold=%u", face.blink_hold_ms);
                CHECK_MSG(face.blink_open_ms >= 100 && face.blink_open_ms <= 140,
                          "open=%u", face.blink_open_ms);
            }
            continue;
        }
        if (!face.blink_active && face.blink_q8 == 0) {
            finished = 1;
            break;
        }
        if (face.blink_q8 > q_max) q_max = face.blink_q8;
        if (face.blink_q8 < q_min) q_min = face.blink_q8;
        if (face.blink_q8 == 256 && full_close_t == 0) full_close_t = t;
        double h = px(face.left_h_q4);
        if (h < h_min) h_min = h;
        if (h > h_max) h_max = h;
    }
    CHECK(triggered);
    CHECK(finished);
    CHECK_MSG(trig_t >= 2500 && trig_t <= 5016, "first blink at %u ms", trig_t);
    CHECK_MSG(q_max == 256, "q_max=%d", q_max);
    CHECK_MSG(q_min <= -10, "reopen overshoot q_min=%d", q_min);
    CHECK_MSG(h_min <= open_h * 0.15, "closed h=%.2f open=%.2f", h_min, open_h);
    CHECK_MSG(h_max >= open_h * 1.05, "overshoot h=%.2f open=%.2f", h_max, open_h);
    uint32_t close_observed = full_close_t - trig_t;
    CHECK_MSG(close_observed + 2 >= face.blink_close_ms &&
              close_observed <= face.blink_close_ms + 20,
              "close observed=%u cfg=%u", close_observed, face.blink_close_ms);

    /* Find a deterministic seed with a double-blink and verify the gap. */
    int found = 0;
    for (uint32_t seed = 1; seed <= 80 && !found; ++seed) {
        buno_face_init(&face, 32, 32, 0, seed);
        int first_seen = 0;
        for (uint32_t t = 0; t <= 5200 && !first_seen; t += 20) {
            buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                             0, 0, false, 0, t, fb);
            if (!face.blink_active) continue;
            first_seen = 1;
            if (!face.double_pending) break;
            found = 1;
            int ended = 0;
            uint32_t first_end = 0;
            uint32_t second_start = 0;
            for (uint32_t u = t + 20; u <= t + 2500; u += 20) {
                buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                                 0, 0, false, 0, u, fb);
                if (!ended && !face.blink_active) {
                    ended = 1;
                    first_end = u;
                    CHECK(face.double_waiting);
                } else if (ended && face.blink_active && face.blink_second_cycle) {
                    second_start = u;
                    break;
                }
            }
            CHECK(ended);
            CHECK(second_start != 0);
            if (ended && second_start != 0) {
                uint32_t gap = second_start - first_end;
                CHECK_MSG(gap >= 80 && gap <= 140, "double-blink gap=%u", gap);
                CHECK_MSG(face.blink_close_ms == 70 && face.blink_hold_ms == 35 &&
                          face.blink_open_ms == 92,
                          "double cfg=%u/%u/%u", face.blink_close_ms,
                          face.blink_hold_ms, face.blink_open_ms);
            }
        }
    }
    CHECK_MSG(found, "no deterministic double-blink seed found");
}

static void test_saccades_and_gaze(void) {
    static buno_face_t face;
    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);

    int32_t base_diff = -1;
    int starts = 0;
    int saw_nonzero = 0;
    int saw_activity = 0;
    int returned = 0;
    uint32_t first_nonzero_t = 0;
    uint32_t first_start_t = 0;
    uint8_t prev_phase = 0;

    for (uint32_t t = 0; t <= 12000; t += 16) {
        buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                         0, 0, false, 0, t, fb);
        int32_t diff = face.right_cx_q4 - face.left_cx_q4;
        if (base_diff < 0) base_diff = diff;
        CHECK_MSG(diff == base_diff, "eyes moved independently at %u: %d vs %d",
                  t, diff, base_diff);
        CHECK(face.left_h_q4 == face.right_h_q4);
        CHECK(face.left_w_q4 == face.right_w_q4);
        if (face.saccade_phase == 1 && prev_phase == 0) {
            starts++;
            if (first_start_t == 0) first_start_t = t;
        }
        if (face.gaze_x_q4 != 0 || face.gaze_y_q4 != 0) {
            saw_nonzero = 1;
            if (first_nonzero_t == 0) first_nonzero_t = t;
        }
        if (face.sacc_activity_q8 > 100) saw_activity = 1;
        if (saw_nonzero && face.saccade_phase == 0 &&
            face.gaze_x_q4 == 0 && face.gaze_y_q4 == 0) {
            returned = 1;
        }
        prev_phase = face.saccade_phase;
    }
    CHECK_MSG(saw_nonzero, "no idle saccade observed");
    CHECK_MSG(saw_activity, "no squash/stretch activity observed");
    CHECK_MSG(returned, "eyes did not return to centre");
    CHECK_MSG(first_start_t >= 1100 && first_start_t <= 3050, "first saccade at %u", first_start_t);
    CHECK_MSG(first_nonzero_t <= 3300, "first eye movement at %u", first_nonzero_t);
    CHECK_MSG(starts >= 2, "saccade starts=%d", starts);

    /* Eased protocol gaze: both eyes shift together, no instant jump. */
    buno_face_init(&face, W, H, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    int32_t base_left = face.left_cx_q4;
    int32_t base_right = face.right_cx_q4;
    int32_t base_gap = base_right - base_left;

    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     10, 0, false, 0, 33, fb);
    CHECK(face.proto_gaze_x > 0);
    CHECK(face.proto_gaze_x < 192);
    CHECK(face.left_cx_q4 == base_left + face.proto_gaze_x);
    CHECK(face.right_cx_q4 == base_right + face.proto_gaze_x);
    CHECK(face.right_cx_q4 - face.left_cx_q4 == base_gap);

    for (uint32_t t = 63; t <= 933; t += 30) {
        buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                         10, 0, false, 0, t, fb);
    }
    CHECK_MSG(face.proto_gaze_x >= 180, "gaze did not reach target: %d", face.proto_gaze_x);
    int32_t before_release = face.left_cx_q4;
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 963, fb);
    CHECK(face.proto_gaze_x > 0);
    CHECK(face.proto_gaze_x < 192);
    CHECK(face.left_cx_q4 < before_release);
    CHECK(face.left_cx_q4 > base_left);
    CHECK(face.right_cx_q4 - face.left_cx_q4 == base_gap);
}

static void test_speaking_and_modifiers(void) {
    static buno_face_t face;

    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    double h0 = px(face.left_h_q4);
    double w0 = px(face.left_w_q4);

    double first_h = 0.0;
    double max_h = 0.0;
    int32_t min_w_q4 = face.left_w_q4;
    for (uint32_t t = 30; t <= 900; t += 30) {
        buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                         0, 0, false, 100, t, fb);
        double h = px(face.left_h_q4);
        if (t == 30) first_h = h;
        if (h > max_h) max_h = h;
        if (face.left_w_q4 < min_w_q4) min_w_q4 = face.left_w_q4;
        CHECK(face.left_h_q4 == face.right_h_q4);
    }
    CHECK_MSG(first_h < h0 + 1.5, "speak attack too fast: first=%.2f h0=%.2f", first_h, h0);
    CHECK_MSG(max_h > h0 + 2.5, "speak pulse too weak: max=%.2f h0=%.2f", max_h, h0);
    CHECK_MSG(max_h < h0 + 5.0, "speak pulse too strong: max=%.2f h0=%.2f", max_h, h0);
    CHECK_MSG(min_w_q4 < (int32_t)(w0 * 16.0) - 4,
              "speak width didn't narrow: min_w_q4=%d w0_q4=%.1f", min_w_q4, w0 * 16.0);

    for (uint32_t t = 930; t <= 1900; t += 30) {
        buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                         0, 0, false, 0, t, fb);
        CHECK(face.left_h_q4 == face.right_h_q4);
    }
    CHECK_MSG(dabs(px(face.left_h_q4) - h0) < 1.5,
              "speak release h=%.2f h0=%.2f", px(face.left_h_q4), h0);

    /* Modifiers reshape animation/style but TALKING is visual no-op. */
    double h_neutral;
    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    h_neutral = px(face.left_h_q4);

    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_TIRED,
                     0, 0, false, 0, 0, fb);
    CHECK(px(face.left_h_q4) < h_neutral - 2.0);

    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_BOUNCY,
                     0, 0, false, 0, 0, fb);
    CHECK(px(face.left_h_q4) > h_neutral + 1.0);

    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_BASHFUL,
                     0, 0, false, 0, 0, fb);
    CHECK(px(face.left_h_q4) < h_neutral - 2.0);

    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb);
    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_TALKING,
                     0, 0, false, 0, 0, fb2);
    CHECK(memcmp(fb, fb2, 120u * 120u * sizeof(uint16_t)) == 0);

    /* Invalid base/intensity/modifier clamp/fallback to neutral 1/none. */
    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, 255, 0, 99, 0, 0, false, 0, 0, fb);
    buno_face_init(&face, 120, 120, 0, 0x42554E4Fu);
    buno_face_render(&face, BUNO_EXPR_BASE_NEUTRAL, 1, BUNO_EXPR_MODIFIER_NONE,
                     0, 0, false, 0, 0, fb2);
    CHECK(memcmp(fb, fb2, 120u * 120u * sizeof(uint16_t)) == 0);

    /* NULL safety. */
    buno_face_init(NULL, W, H, 0, 1);
    buno_face_render(NULL, 0, 2, 0, 0, 0, false, 0, 0, fb);
    buno_face_build_style((uint8_t)BUNO_EXPR_BASE_NEUTRAL, 2, 0, NULL);
    buno_face_init(&face, W, H, 0, 1);
    buno_face_render(&face, 0, 2, 0, 0, 0, false, 0, 0, NULL);
}

int main(void) {
    test_static_layout();
    test_all_expressions();
    test_transition();
    test_blink();
    test_saccades_and_gaze();
    test_speaking_and_modifiers();
    if (fails != 0) {
        fprintf(stderr, "%d face_render check(s) failed\n", fails);
        return 1;
    }
    printf("face_render: all checks passed\n");
    return 0;
}
"""


class FaceRenderTests(unittest.TestCase):
    def test_renderer_harness(self) -> None:
        compiler = "gcc" if subprocess.run(
            ["gcc", "--version"], capture_output=True, check=False
        ).returncode == 0 else "cc"
        _build_and_run(
            compiler,
            [BODY_MAIN / "face_render.c"],
            [BODY_MAIN],
            "face_harness.c",
            FACE_HARNESS,
        )

    def test_face_wiring_and_cleanup(self) -> None:
        display_c = (BODY_MAIN / "display.c").read_text(encoding="utf-8")
        display_h = (BODY_MAIN / "display.h").read_text(encoding="utf-8")
        app_c = (BODY_MAIN / "app_main.c").read_text(encoding="utf-8")
        face_c = (BODY_MAIN / "face_render.c").read_text(encoding="utf-8")
        cmake = (BODY_MAIN / "CMakeLists.txt").read_text(encoding="utf-8")

        self.assertIn('#include "face_render.h"', display_c)
        self.assertIn("buno_face_render(", display_c)
        self.assertNotIn("STATUS_Y", display_c)
        self.assertNotIn("link_state", display_c)
        self.assertNotIn("rgb565_be", display_c)
        self.assertNotIn("draw_accents", display_c)
        self.assertIn('"face_render.c"', cmake)

        self.assertIn("now_ms", display_h)
        self.assertIn("bool blink_pulse", display_h)
        self.assertNotIn("buno_idle_update", app_c)
        self.assertIn("clip_blink", app_c)
        self.assertIn("30u", app_c)

        # Portable renderer: no ESP-IDF or libm dependencies.
        self.assertNotIn("#include \"esp_", face_c)
        self.assertNotIn("#include <math.h>", face_c)
        self.assertIn("memset(fb, 0,", face_c)
        self.assertIn("BUNO_FACE_SHAPE_HEART", face_c)


if __name__ == "__main__":
    unittest.main()
