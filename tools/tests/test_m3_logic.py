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


SENSOR_MATH_HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
#include "sensor_math.h"

static int fails = 0;
#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
} while (0)

static void put_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

int main(void) {
    /* MPU6050 +/-2g conversion (16384 LSB/g). */
    CHECK(buno_mpu6050_raw_to_mg(0) == 0);
    CHECK(buno_mpu6050_raw_to_mg(16384) == 1000);
    CHECK(buno_mpu6050_raw_to_mg(-16384) == -1000);
    CHECK(buno_mpu6050_raw_to_mg(8192) == 500);
    CHECK(buno_mpu6050_raw_to_mg(-8192) == -500);
    CHECK(buno_mpu6050_raw_to_mg(16383) == 999);
    CHECK(buno_mpu6050_raw_to_mg(-16383) == -999);

    /* BH1750 H-resolution raw count / 1.2. */
    CHECK(buno_bh1750_raw_to_lux(0) == 0);
    CHECK(buno_bh1750_raw_to_lux(120) == 100);
    CHECK(buno_bh1750_raw_to_lux(1000) == 833);
    CHECK(buno_bh1750_raw_to_lux(65535) == 54612);

    /* BMP280 calibration block parse (registers 0x88..0x9F, little-endian). */
    uint8_t calib_raw[24];
    put_le16(calib_raw + 0, 27504u);
    put_le16(calib_raw + 2, (uint16_t)(int16_t)26435);
    put_le16(calib_raw + 4, (uint16_t)(int16_t)-1000);
    put_le16(calib_raw + 6, 36477u);
    put_le16(calib_raw + 8, (uint16_t)(int16_t)-10685);
    put_le16(calib_raw + 10, (uint16_t)(int16_t)3024);
    put_le16(calib_raw + 12, (uint16_t)(int16_t)2855);
    put_le16(calib_raw + 14, (uint16_t)(int16_t)1404);
    put_le16(calib_raw + 16, (uint16_t)(int16_t)-120);
    put_le16(calib_raw + 18, (uint16_t)(int16_t)6530);
    put_le16(calib_raw + 20, (uint16_t)(int16_t)6000);
    put_le16(calib_raw + 22, (uint16_t)(int16_t)12000);

    buno_bmp280_calib_t cal;
    buno_bmp280_parse_calib(calib_raw, &cal);
    CHECK(cal.dig_t1 == 27504);
    CHECK(cal.dig_t2 == 26435);
    CHECK(cal.dig_t3 == -1000);
    CHECK(cal.dig_p1 == 36477);
    CHECK(cal.dig_p2 == -10685);
    CHECK(cal.dig_p3 == 3024);
    CHECK(cal.dig_p4 == 2855);
    CHECK(cal.dig_p5 == 1404);
    CHECK(cal.dig_p6 == -120);
    CHECK(cal.dig_p7 == 6530);
    CHECK(cal.dig_p8 == 6000);
    CHECK(cal.dig_p9 == 12000);

    /* Measurement block parse (registers 0xF7..0xFC, press then temp). */
    const uint8_t data_raw[6] = {101, 90, 192, 126, 237, 0};
    int32_t adc_t = 0;
    int32_t adc_p = 0;
    buno_bmp280_parse_raw(data_raw, &adc_t, &adc_p);
    CHECK(adc_p == 415148);
    CHECK(adc_t == 519888);

    int32_t temp_x100 = 0;
    uint32_t pressure_pa = 0;
    CHECK(buno_bmp280_compensate(&cal, adc_t, adc_p, &temp_x100, &pressure_pa));
    CHECK(temp_x100 == 2508);
    CHECK(pressure_pa == 105817u);

    /* Zero dig_P1 must guard pressure division and still yield temperature. */
    cal.dig_p1 = 0;
    CHECK(buno_bmp280_compensate(&cal, adc_t, adc_p, &temp_x100, &pressure_pa));
    CHECK(temp_x100 == 2508);
    CHECK(pressure_pa == 0u);

    /* Null handling must not crash. */
    CHECK(!buno_bmp280_compensate(NULL, adc_t, adc_p, &temp_x100, &pressure_pa));
    buno_bmp280_parse_calib(NULL, &cal);
    buno_bmp280_parse_raw(NULL, &adc_t, &adc_p);
    return fails ? 1 : 0;
}
"""


class M3SensorMathTests(unittest.TestCase):
    def test_sensor_math_real_source(self) -> None:
        cc = shutil.which("gcc")
        if not cc:
            self.skipTest("gcc not available")
        _build_and_run(
            cc,
            [BODY_MAIN / "sensor_math.c"],
            [BODY_MAIN],
            "sensor_math_harness.c",
            SENSOR_MATH_HARNESS,
        )


if __name__ == "__main__":
    unittest.main()
