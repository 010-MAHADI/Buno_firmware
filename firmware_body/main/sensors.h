#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Presence bits reported by buno_sensors_get_snapshot().present_mask. */
#define BUNO_SENSOR_PRESENT_IMU   0x01u
#define BUNO_SENSOR_PRESENT_TOF   0x02u
#define BUNO_SENSOR_PRESENT_LIGHT 0x04u
#define BUNO_SENSOR_PRESENT_ENV   0x08u

/* Drop sensor reflection bits: 1 = surface reflected (bare TCRT5000L LOW). */
#define BUNO_DROP_FL_BIT  0x01u
#define BUNO_DROP_FR_BIT  0x02u
#define BUNO_DROP_BL_BIT  0x04u
#define BUNO_DROP_BR_BIT  0x08u
#define BUNO_DROP_ALL_MASK (BUNO_DROP_FL_BIT | BUNO_DROP_FR_BIT | BUNO_DROP_BL_BIT | BUNO_DROP_BR_BIT)

typedef struct {
    int32_t x_mg;
    int32_t y_mg;
    int32_t z_mg;
    bool valid;
    uint32_t updated_ms;
} buno_imu_sample_t;

typedef struct {
    bool valid;
    int32_t temp_c_x100;
    uint32_t pressure_pa;
    /* BMP280 has no humidity channel; ENV_DATA sends 0xFFFF (unavailable). */
    uint16_t humidity_x100;
    uint32_t updated_ms;
} buno_env_sample_t;

typedef struct {
    bool valid;
    uint16_t distance_mm;
    uint32_t updated_ms;
} buno_tof_sample_t;

typedef struct {
    bool valid;
    uint32_t lux;
    uint32_t updated_ms;
} buno_light_sample_t;

typedef struct {
    buno_imu_sample_t imu;
    buno_env_sample_t env;
    buno_tof_sample_t tof;
    buno_light_sample_t light;
    uint32_t present_mask;
    uint32_t updated_ms;
} buno_sensors_snapshot_t;

/* Initialize shared I2C bus, probes, GPIO inputs, and sensor tasks. */
void buno_sensors_init(void);

/* Thread-safe cached snapshot of the latest sensor readings. */
void buno_sensors_get_snapshot(buno_sensors_snapshot_t *out);

/* Force one BMP280 temperature+pressure conversion and update the cache. */
bool buno_sensors_read_env(buno_env_sample_t *out);

/* Direct GPIO reads (safe for the 10 ms reflex loop). */
bool buno_sensors_touch_pressed(void);
uint8_t buno_sensors_drop_reflect_mask(void);

#ifdef __cplusplus
}
#endif
