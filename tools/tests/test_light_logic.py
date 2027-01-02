import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MIND_BUNO = ROOT / "firmware_mind" / "main" / "buno"


def _build_and_run(compiler: str, sources: list[pathlib.Path], includes: list[pathlib.Path],
                   harness_name: str, harness_source: str) -> None:
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = pathlib.Path(tmp)
        harness = tmp_path / harness_name
        harness.write_text(harness_source, encoding="utf-8")
        exe = tmp_path / ("test_prog.exe" if sys.platform == "win32" else "test_prog")
        cmd = [compiler, "-O1", "-Wall", "-Wextra", "-std=c++17"]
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


LIGHT_LOGIC_HARNESS = r"""
#include <cstdint>
#include <cstdio>

#include "light_logic.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

using namespace buno;

static void feed(LightLogic& logic, uint32_t now, uint16_t raw, LightActions* out = nullptr) {
    LightActions local{};
    logic.FeedSample(now, raw, out != nullptr ? out : &local);
}

static void init_dark(LightLogic& logic, uint32_t now) {
    for (int i = 0; i < kLdrFilterSamples; ++i) {
        feed(logic, now, 200);
    }
}

static void init_bright(LightLogic& logic, uint32_t now) {
    for (int i = 0; i < kLdrFilterSamples; ++i) {
        feed(logic, now, 3000);
    }
}

static bool make_bright(LightLogic& logic, uint32_t now) {
    bool any_startle = false;
    for (int i = 0; i < kLdrFilterSamples; ++i) {
        LightActions a{};
        feed(logic, now, 3000, &a);
        any_startle = any_startle || a.startle;
    }
    return any_startle;
}

static bool make_dark(LightLogic& logic, uint32_t now) {
    bool any_startle = false;
    for (int i = 0; i < kLdrFilterSamples; ++i) {
        LightActions a{};
        feed(logic, now, 200, &a);
        any_startle = any_startle || a.startle;
    }
    return any_startle;
}

static void test_filter_average(void) {
    LdrFilter f;
    f.Reset();
    for (int i = 0; i < kLdrFilterSamples; ++i) {
        f.Add(100);
    }
    CHECK(f.Average() == 100);
    f.Add(900);
    CHECK(f.Average() == 200); /* (7*100 + 900) / 8 = 200 */
    LdrFilter f2;
    f2.Reset();
    CHECK(f2.Add(4095) == 4095);
    CHECK(f2.Add(9999) == 4095); /* clamped */
}

static void test_hysteresis_and_startle_cooldown(void) {
    LightLogic logic;
    init_dark(logic, 0);
    CHECK(logic.LevelKnown() && logic.IsDark());

    feed(logic, 100, 2000);
    CHECK(logic.IsDark()); /* filtered 425 still <= 600 */

    CHECK(make_bright(logic, 200)); /* first transition triggers startle */
    CHECK(!logic.IsDark());

    /* Dark transition inside 15 s cooldown must not startle again. */
    CHECK(!make_dark(logic, 300));
    CHECK(logic.IsDark());

    /* After 15 s cooldown a fresh transition startles again. */
    LightLogic logic2;
    init_dark(logic2, 0);
    CHECK(make_bright(logic2, 1000));
    CHECK(!make_dark(logic2, 2000));
    CHECK(make_bright(logic2, 1000 + kLightStartleCooldownMs + 100));
}

static void test_dark_stages_and_soft_sleep(void) {
    CHECK(kDarkYawnMs == 3u * 60u * 1000u);
    CHECK(kDarkSleepMs == 5u * 60u * 1000u);
    CHECK(kLightStartleCooldownMs == 15000u);
    CHECK(kIdleSleepTimeoutMs >= 10u * 60u * 1000u);
    CHECK(kIdleSleepTimeoutMs <= 15u * 60u * 1000u);

    LightLogic logic;
    init_dark(logic, 0);

    LightActions a{};
    feed(logic, kDarkYawnMs - 100u, 200, &a);
    CHECK(!a.yawn && !a.sleepy && !a.fall_asleep);

    a = LightActions{};
    feed(logic, kDarkYawnMs, 200, &a);
    CHECK(a.yawn && !a.sleepy && !a.fall_asleep);

    a = LightActions{};
    feed(logic, kDarkYawnMs + kDarkSleepySettleMs, 200, &a);
    CHECK(a.sleepy && !a.fall_asleep);

    a = LightActions{};
    feed(logic, kDarkSleepMs, 200, &a);
    CHECK(a.fall_asleep && !a.enter_soft_sleep);

    a = LightActions{};
    feed(logic, kDarkSleepMs + kDarkSleepEnterDelayMs, 200, &a);
    CHECK(a.enter_soft_sleep);
    CHECK(a.sleep_reason == SoftSleepReason::kDarkness);
    CHECK(logic.IsSoftSleep());

    /* Activity wakes even in darkness and resets dark timers. */
    LightActions wake{};
    logic.NotifyActivity(kDarkSleepMs + kDarkSleepEnterDelayMs + 1000u, &wake);
    CHECK(wake.wake);
    CHECK(!logic.IsSoftSleep());

    LightActions after{};
    feed(logic, kDarkSleepMs + kDarkSleepEnterDelayMs + 1000u + kDarkYawnMs - 100u, 200, &after);
    CHECK(!after.yawn);
    after = LightActions{};
    feed(logic, kDarkSleepMs + kDarkSleepEnterDelayMs + 1000u + kDarkYawnMs, 200, &after);
    CHECK(after.yawn);
}

static void test_light_change_wakes_soft_sleep(void) {
    LightLogic logic;
    init_dark(logic, 0);
    LightActions a{};
    feed(logic, kDarkSleepMs, 200, &a);
    CHECK(a.fall_asleep);
    a = LightActions{};
    feed(logic, kDarkSleepMs + kDarkSleepEnterDelayMs, 200, &a);
    CHECK(a.enter_soft_sleep && a.sleep_reason == SoftSleepReason::kDarkness);
    CHECK(logic.IsSoftSleep());

    make_bright(logic, kDarkSleepMs + kDarkSleepEnterDelayMs + 1000u);
    CHECK(!logic.IsSoftSleep());
    CHECK(!logic.IsDark());
}

static void test_idle_soft_sleep_and_activity_reset(void) {
    LightLogic logic;
    init_bright(logic, 0);
    CHECK(!logic.IsDark());

    LightActions a{};
    feed(logic, kIdleSleepTimeoutMs - 100u, 3000, &a);
    CHECK(!a.enter_soft_sleep);

    a = LightActions{};
    feed(logic, kIdleSleepTimeoutMs, 3000, &a);
    CHECK(a.enter_soft_sleep);
    CHECK(a.sleep_reason == SoftSleepReason::kIdle);
    CHECK(logic.IsSoftSleep());

    LightLogic logic2;
    init_bright(logic2, 0);
    LightActions act{};
    logic2.NotifyActivity(600000u, &act);
    CHECK(!act.wake);
    LightActions b{};
    feed(logic2, kIdleSleepTimeoutMs + 60000u, 3000, &b);
    CHECK(!b.enter_soft_sleep);
    b = LightActions{};
    feed(logic2, 600000u + kIdleSleepTimeoutMs, 3000, &b);
    CHECK(b.enter_soft_sleep && b.sleep_reason == SoftSleepReason::kIdle);
}

int main() {
    test_filter_average();
    test_hysteresis_and_startle_cooldown();
    test_dark_stages_and_soft_sleep();
    test_light_change_wakes_soft_sleep();
    test_idle_soft_sleep_and_activity_reset();
    return fails ? 1 : 0;
}
"""


class LightLogicTests(unittest.TestCase):
    def test_light_logic_real_source(self) -> None:
        compiler = shutil.which("g++")
        if not compiler:
            self.skipTest("g++ not available")
        _build_and_run(
            compiler,
            [MIND_BUNO / "light_logic.cc"],
            [MIND_BUNO],
            "light_logic_harness.cpp",
            LIGHT_LOGIC_HARNESS,
        )


if __name__ == "__main__":
    unittest.main()
