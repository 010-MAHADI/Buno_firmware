#include "sensor_math.h"

#include <stddef.h>

static uint16_t read_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int16_t read_le16_signed(const uint8_t *p) {
    return (int16_t)read_le16(p);
}

void buno_bmp280_parse_calib(const uint8_t raw[24], buno_bmp280_calib_t *out) {
    if (raw == NULL || out == NULL) {
        return;
    }
    out->dig_t1 = (int32_t)read_le16(raw + 0);
    out->dig_t2 = read_le16_signed(raw + 2);
    out->dig_t3 = read_le16_signed(raw + 4);
    out->dig_p1 = (int32_t)read_le16(raw + 6);
    out->dig_p2 = read_le16_signed(raw + 8);
    out->dig_p3 = read_le16_signed(raw + 10);
    out->dig_p4 = read_le16_signed(raw + 12);
    out->dig_p5 = read_le16_signed(raw + 14);
    out->dig_p6 = read_le16_signed(raw + 16);
    out->dig_p7 = read_le16_signed(raw + 18);
    out->dig_p8 = read_le16_signed(raw + 20);
    out->dig_p9 = read_le16_signed(raw + 22);
}

void buno_bmp280_parse_raw(const uint8_t raw[6], int32_t *adc_t, int32_t *adc_p) {
    if (raw == NULL) {
        return;
    }
    if (adc_p != NULL) {
        *adc_p = ((int32_t)raw[0] << 12) | ((int32_t)raw[1] << 4) | ((int32_t)raw[2] >> 4);
    }
    if (adc_t != NULL) {
        *adc_t = ((int32_t)raw[3] << 12) | ((int32_t)raw[4] << 4) | ((int32_t)raw[5] >> 4);
    }
}

bool buno_bmp280_compensate(const buno_bmp280_calib_t *calib,
                            int32_t adc_t,
                            int32_t adc_p,
                            int32_t *out_temp_c_x100,
                            uint32_t *out_pressure_pa) {
    if (calib == NULL) {
        return false;
    }

    const int64_t t = (int64_t)adc_t;
    const int64_t p_raw = (int64_t)adc_p;

    int64_t var1 = (((t >> 3) - ((int64_t)calib->dig_t1 << 1)) * (int64_t)calib->dig_t2) >> 11;
    int64_t var2 = ((((t >> 4) - (int64_t)calib->dig_t1) * ((t >> 4) - (int64_t)calib->dig_t1)) >> 12) *
                   (int64_t)calib->dig_t3 >> 14;
    const int64_t t_fine = var1 + var2;
    const int64_t temp_c_x100 = (t_fine * 5 + 128) >> 8;

    var1 = (t_fine >> 1) - (int64_t)64000;
    var2 = (((var1 >> 2) * (var1 >> 2)) >> 11) * (int64_t)calib->dig_p6;
    var2 = var2 + ((var1 * (int64_t)calib->dig_p5) << 1);
    var2 = (var2 >> 2) + ((int64_t)calib->dig_p4 << 16);
    var1 = ((((int64_t)calib->dig_p3 * (((var1 >> 2) * (var1 >> 2)) >> 13)) >> 3) +
            (((int64_t)calib->dig_p2 * var1) >> 1)) >> 18;
    var1 = ((((int64_t)32768 + var1) * (int64_t)calib->dig_p1) >> 15);

    uint32_t pressure_pa = 0;
    if (var1 != 0) {
        int64_t pressure = ((((int64_t)1048576 - p_raw) - (var2 >> 12)) * 3125);
        if (pressure < 0x80000000LL) {
            pressure = (pressure << 1) / var1;
        } else {
            pressure = (pressure / var1) * 2;
        }
        var1 = (((int64_t)calib->dig_p9 * (((pressure >> 3) * (pressure >> 3)) >> 13)) >> 12);
        var2 = (((pressure >> 2) * (int64_t)calib->dig_p8) >> 13);
        pressure = pressure + ((var1 + var2 + (int64_t)calib->dig_p7) >> 4);
        pressure_pa = (pressure > 0) ? (uint32_t)pressure : 0u;
    }

    if (out_temp_c_x100 != NULL) {
        *out_temp_c_x100 = (int32_t)temp_c_x100;
    }
    if (out_pressure_pa != NULL) {
        *out_pressure_pa = pressure_pa;
    }
    return true;
}

int32_t buno_mpu6050_raw_to_mg(int16_t raw) {
    return (int32_t)(((int64_t)raw * 1000) / 16384);
}

uint32_t buno_bh1750_raw_to_lux(uint16_t raw) {
    return ((uint32_t)raw * 5u) / 6u;
}
