#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Pure sensor conversion/compensation helpers (host-testable, no IDF deps). */

typedef struct {
    int32_t dig_t1;
    int16_t dig_t2;
    int16_t dig_t3;
    int32_t dig_p1;
    int16_t dig_p2;
    int16_t dig_p3;
    int16_t dig_p4;
    int16_t dig_p5;
    int16_t dig_p6;
    int16_t dig_p7;
    int16_t dig_p8;
    int16_t dig_p9;
} buno_bmp280_calib_t;

/* Parse BMP280 calibration block from registers 0x88..0x9F (24 bytes LE). */
void buno_bmp280_parse_calib(const uint8_t raw[24], buno_bmp280_calib_t *out);

/* Parse forced-mode measurement block from registers 0xF7..0xFC (press then temp). */
void buno_bmp280_parse_raw(const uint8_t raw[6], int32_t *adc_t, int32_t *adc_p);

/* Bosch BMP280 compensation: temperature in 0.01 C, pressure in Pa. */
bool buno_bmp280_compensate(const buno_bmp280_calib_t *calib,
                            int32_t adc_t,
                            int32_t adc_p,
                            int32_t *out_temp_c_x100,
                            uint32_t *out_pressure_pa);

/* MPU6050 +/-2g accel raw LSB -> milli-g (16384 LSB/g). */
int32_t buno_mpu6050_raw_to_mg(int16_t raw);

/* BH1750 H-resolution raw count -> integer lux (raw / 1.2). */
uint32_t buno_bh1750_raw_to_lux(uint16_t raw);

#ifdef __cplusplus
}
#endif
