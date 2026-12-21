"""Host tests for the M5 ESP-A provider profile switch (CUSTOM <-> OFFICIAL)."""

from __future__ import annotations

import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MIND_BUNO = ROOT / "firmware_mind" / "main" / "buno"
MIND_BOARD = ROOT / "firmware_mind" / "main" / "boards" / "buno-mind"
KCONFIG = ROOT / "firmware_mind" / "main" / "Kconfig.projbuild"

PROVIDER_HARNESS = r"""
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "provider_logic.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

int main() {
    using namespace buno;

    ProviderProfile parsed = ProviderProfile::Custom;
    CHECK(ParseProviderProfile("custom", &parsed));
    CHECK(parsed == ProviderProfile::Custom);
    CHECK(ParseProviderProfile("official", &parsed));
    CHECK(parsed == ProviderProfile::Official);
    CHECK(!ParseProviderProfile("OFFICIAL", &parsed));
    CHECK(!ParseProviderProfile("xiaozhi", &parsed));
    CHECK(!ParseProviderProfile(nullptr, &parsed));
    CHECK(!ParseProviderProfile("custom", nullptr));
    CHECK(std::strcmp(ProviderProfileName(ProviderProfile::Custom), "custom") == 0);
    CHECK(std::strcmp(ProviderProfileName(ProviderProfile::Official), "official") == 0);

    CHECK(IsValidProviderOtaUrl("http://192.168.1.102:8003/xiaozhi/ota/"));
    CHECK(IsValidProviderOtaUrl("https://api.tenclass.net/xiaozhi/ota/"));
    CHECK(IsValidProviderOtaUrl("HTTPS://example.com/ota"));
    CHECK(!IsValidProviderOtaUrl(nullptr));
    CHECK(!IsValidProviderOtaUrl(""));
    CHECK(!IsValidProviderOtaUrl("ftp://example.com/ota"));
    CHECK(!IsValidProviderOtaUrl("http://"));
    CHECK(!IsValidProviderOtaUrl("http:///ota"));
    CHECK(!IsValidProviderOtaUrl("http://example.com/ota with space"));
    CHECK(!IsValidProviderOtaUrl("http://example.com/ota\"evil"));
    CHECK(!IsValidProviderOtaUrl("http://example.com\\ota"));

    char long_url[300];
    std::memset(long_url, 'a', sizeof(long_url));
    std::memcpy(long_url, "http://", 7);
    long_url[7 + 255] = '\0';
    CHECK(!IsValidProviderOtaUrl(long_url));
    long_url[7 + 248] = '\0';
    CHECK(IsValidProviderOtaUrl(long_url));

    CHECK(IsOfficialProviderUrl("https://api.tenclass.net/xiaozhi/ota/"));
    CHECK(IsOfficialProviderUrl("HTTPS://API.TENCLASS.NET/xiaozhi/ota/"));
    CHECK(IsOfficialProviderUrl("http://api.tenclass.net/ota"));
    CHECK(!IsOfficialProviderUrl("https://api.tenclass.net.evil.example/ota"));
    CHECK(!IsOfficialProviderUrl("https://evilapi.tenclass.net/ota"));
    CHECK(!IsOfficialProviderUrl("http://192.168.1.102:8003/xiaozhi/ota/"));
    CHECK(!IsOfficialProviderUrl(nullptr));
    CHECK(!IsOfficialProviderUrl(""));

    CHECK(ProviderProfileFromOtaUrl("https://api.tenclass.net/xiaozhi/ota/") ==
          ProviderProfile::Official);
    CHECK(ProviderProfileFromOtaUrl("http://192.168.1.102:8003/xiaozhi/ota/") ==
          ProviderProfile::Custom);

    /* Explicit valid URL wins over the saved profile label. */
    CHECK(ResolveEffectiveProviderProfile("official",
          "http://192.168.1.102:8003/xiaozhi/ota/") == ProviderProfile::Custom);
    CHECK(ResolveEffectiveProviderProfile("custom",
          "https://api.tenclass.net/xiaozhi/ota/") == ProviderProfile::Official);
    /* Invalid/missing URL falls back to saved profile, default CUSTOM. */
    CHECK(ResolveEffectiveProviderProfile("official", "") == ProviderProfile::Official);
    CHECK(ResolveEffectiveProviderProfile("official", nullptr) == ProviderProfile::Official);
    CHECK(ResolveEffectiveProviderProfile("custom", "not-a-url") == ProviderProfile::Custom);
    CHECK(ResolveEffectiveProviderProfile("bogus", "") == ProviderProfile::Custom);
    CHECK(ResolveEffectiveProviderProfile(nullptr, "") == ProviderProfile::Custom);

    CHECK(!ProviderOtaUrlChanged("", "http://192.168.1.102:8003/xiaozhi/ota/"));
    CHECK(!ProviderOtaUrlChanged(nullptr, "http://192.168.1.102:8003/xiaozhi/ota/"));
    CHECK(!ProviderOtaUrlChanged("https://api.tenclass.net/xiaozhi/ota/",
                                 "https://api.tenclass.net/xiaozhi/ota/"));
    CHECK(ProviderOtaUrlChanged("https://api.tenclass.net/xiaozhi/ota/",
                                "http://192.168.1.102:8003/xiaozhi/ota/"));

    return fails == 0 ? 0 : 1;
}
"""


def _build_and_run(compiler: str, includes: list[pathlib.Path], harness_name: str,
                   harness_source: str) -> None:
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = pathlib.Path(tmp)
        harness = tmp_path / harness_name
        harness.write_text(harness_source, encoding="utf-8")
        exe = tmp_path / ("test_prog.exe" if sys.platform == "win32" else "test_prog")
        cmd = [compiler, "-O1", "-Wall", "-Wextra", "-Werror", "-std=c++17"]
        for inc in includes:
            cmd.extend(["-I", str(inc)])
        cmd.extend([str(harness), "-o", str(exe)])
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


class ProviderLogicTests(unittest.TestCase):
    def test_provider_logic_harness_compiles_and_runs(self) -> None:
        compiler = shutil.which("g++")
        if not compiler:
            self.skipTest("g++ not available")
        _build_and_run(compiler, [MIND_BUNO], "provider_m5_harness.cpp", PROVIDER_HARNESS)


class ProviderWiringTests(unittest.TestCase):
    def test_provider_module_files_exist_and_register_tools(self) -> None:
        header = (MIND_BUNO / "provider.h").read_text(encoding="utf-8")
        impl = (MIND_BUNO / "provider.cc").read_text(encoding="utf-8")
        board = (MIND_BOARD / "buno_mind_board.cc").read_text(encoding="utf-8")

        self.assertIn("class Provider", header)
        self.assertIn("ApplyOnBoot", header)
        self.assertIn("self.buno.get_provider", impl)
        self.assertIn("self.buno.set_provider", impl)
        self.assertIn('Settings provider_settings(kProviderNamespace, true)', impl)
        self.assertIn('kProviderNamespace = "buno_provider"', impl)
        self.assertIn('kWifiNamespace = "wifi"', impl)
        self.assertIn('kOtaUrlKey = "ota_url"', impl)
        self.assertIn('Settings websocket("websocket", true)', impl)
        self.assertIn('Settings mqtt("mqtt", true)', impl)
        self.assertIn("EraseAll()", impl)
        self.assertIn("Application::GetInstance().Schedule", impl)
        self.assertIn("Reboot()", impl)
        self.assertIn("kProviderOfficialOtaUrl", impl)

        self.assertIn('#include "buno/provider.h"', board)
        self.assertRegex(board, r"Provider::GetInstance\(\)\.ApplyOnBoot\(\)")
        self.assertRegex(board, r"Provider::GetInstance\(\)\.RegisterMcpTools\(\)")

    def test_provider_urls_match_config_and_upstream_default(self) -> None:
        config_json = (MIND_BOARD / "config.json").read_text(encoding="utf-8")
        kconfig = KCONFIG.read_text(encoding="utf-8")
        impl = (MIND_BUNO / "provider.cc").read_text(encoding="utf-8")
        logic = (MIND_BUNO / "provider_logic.h").read_text(encoding="utf-8")

        self.assertIn('CONFIG_OTA_URL=\\"http://192.168.1.102:8003/xiaozhi/ota/\\"', config_json)
        self.assertIn('http://192.168.1.102:8003/xiaozhi/ota/', impl)
        self.assertIn("https://api.tenclass.net/xiaozhi/ota/", logic)
        self.assertIn('default "https://api.tenclass.net/xiaozhi/ota/"', kconfig)


if __name__ == "__main__":
    unittest.main()
