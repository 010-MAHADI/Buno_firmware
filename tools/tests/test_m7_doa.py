import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
DOA_DIR = ROOT / "firmware_mind" / "main" / "buno"

DOA_HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
#include "doa_logic.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

static uint32_t FillNoise(int16_t* out, size_t count, uint32_t state) {
    for (size_t i = 0; i < count; ++i) {
        state = state * 1664525u + 1013904223u;
        out[i] = (int16_t)((state >> 16) & 0x7FFFu) - 16384;
    }
    return state;
}

static void TestDelayedStereo() {
    constexpr size_t kSamples = 320;
    constexpr int kDelay = 3;
    int16_t source[kSamples];
    int16_t left[kSamples];
    int16_t right[kSamples];
    FillNoise(source, kSamples, 0x12345678u);

    for (size_t i = 0; i < kSamples; ++i) {
        left[i] = source[i];
        right[i] = i >= kDelay ? source[i - kDelay] : 0;
    }
    buno::DirectionEstimate estimate =
        buno::EstimateDirection(left, right, kSamples);
    CHECK(estimate.direction == buno::Direction::kLeft);
    CHECK(estimate.delay_samples == kDelay);
    CHECK(estimate.confidence > 0.9f);

    for (size_t i = 0; i < kSamples; ++i) {
        left[i] = i >= kDelay ? source[i - kDelay] : 0;
        right[i] = source[i];
    }
    estimate = buno::EstimateDirection(left, right, kSamples);
    CHECK(estimate.direction == buno::Direction::kRight);
    CHECK(estimate.delay_samples == -kDelay);

    for (size_t i = 0; i < kSamples; ++i) {
        left[i] = source[i];
        right[i] = source[i];
    }
    estimate = buno::EstimateDirection(left, right, kSamples);
    CHECK(estimate.direction == buno::Direction::kCenter);
    CHECK(estimate.delay_samples == 0);
}

static void TestUnknownInputs() {
    constexpr size_t kSamples = 320;
    int16_t left[kSamples]{};
    int16_t right[kSamples]{};
    CHECK(buno::EstimateDirection(left, right, kSamples).direction ==
          buno::Direction::kUnknown);
    CHECK(buno::EstimateDirection(nullptr, right, kSamples).direction ==
          buno::Direction::kUnknown);
    CHECK(buno::EstimateDirection(left, right, 16).direction ==
          buno::Direction::kUnknown);

    FillNoise(left, kSamples, 0x11111111u);
    FillNoise(right, kSamples, 0x98765432u);
    CHECK(buno::EstimateDirection(left, right, kSamples).direction ==
          buno::Direction::kUnknown);

    int16_t source[kSamples];
    FillNoise(source, kSamples, 0xabcdef01u);
    for (size_t i = 0; i < kSamples; ++i) {
        left[i] = source[i];
        right[i] = i >= buno::kDoaMaxLagSamples
                       ? source[i - buno::kDoaMaxLagSamples]
                       : 0;
    }
    CHECK(buno::EstimateDirection(left, right, kSamples).direction ==
          buno::Direction::kUnknown);
}

static void TestDirectionHysteresisAndGaze() {
    buno::DirectionTracker tracker;
    buno::Direction changed = buno::Direction::kUnknown;
    CHECK(!tracker.Update(buno::Direction::kLeft, &changed));
    CHECK(!tracker.Update(buno::Direction::kUnknown, &changed));
    CHECK(!tracker.Update(buno::Direction::kLeft, &changed));
    CHECK(tracker.Update(buno::Direction::kLeft, &changed));
    CHECK(changed == buno::Direction::kLeft);
    CHECK(buno::GazeXForDirection(changed) == -10);

    CHECK(!tracker.Update(buno::Direction::kRight, &changed));
    CHECK(tracker.Update(buno::Direction::kRight, &changed));
    CHECK(changed == buno::Direction::kRight);
    CHECK(buno::GazeXForDirection(changed) == 10);

    CHECK(!tracker.Update(buno::Direction::kCenter, &changed));
    CHECK(tracker.Update(buno::Direction::kCenter, &changed));
    CHECK(buno::GazeXForDirection(changed) == 0);
    CHECK(!tracker.Update(buno::Direction::kCenter, nullptr));
}

int main() {
    TestDelayedStereo();
    TestUnknownInputs();
    TestDirectionHysteresisAndGaze();
    return fails ? 1 : 0;
}
"""


class M7DoaTests(unittest.TestCase):
    def test_synthetic_stereo_direction_estimator(self) -> None:
        compiler = shutil.which("g++")
        if not compiler:
            self.skipTest("g++ not available")
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = pathlib.Path(tmp)
            harness = tmp_path / "doa_harness.cpp"
            executable = tmp_path / ("doa_harness.exe" if sys.platform == "win32"
                                     else "doa_harness")
            harness.write_text(DOA_HARNESS, encoding="utf-8")
            build = subprocess.run(
                [
                    compiler,
                    "-std=c++17",
                    "-O1",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-I",
                    str(DOA_DIR),
                    str(harness),
                    "-o",
                    str(executable),
                ],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(
                build.returncode,
                0,
                f"compile failed:\n{build.stdout}\n{build.stderr}",
            )
            try:
                run = subprocess.run(
                    [str(executable)],
                    capture_output=True,
                    text=True,
                    check=False,
                )
            except OSError as exc:
                if sys.platform == "win32" and (
                    getattr(exc, "winerror", None) == 4551
                    or "blocked this file" in str(exc)
                    or "Application Control" in str(exc)
                ):
                    self.skipTest(
                        "Windows Application Control blocked the compiled harness; "
                        "CI Linux executes it"
                    )
                raise
            self.assertEqual(
                run.returncode,
                0,
                f"harness failed (rc={run.returncode}):\n{run.stdout}\n{run.stderr}",
            )


if __name__ == "__main__":
    unittest.main()
