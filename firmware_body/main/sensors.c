#include "sensors.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "vl53l0x.h"

#include "board_pins.h"
#include "sensor_math.h"
#include "tick_utils.h"

static const char *TAG = "buno_sensors";

#define I2C_BUS_HZ 400000
#define MPU6050_ADDR 0x68
#define BH1750_ADDR 0x23
#define BMP280_ADDR 0x76
#define VL53L0X_ADDR 0x29

#define MPU6050_REG_SMPLRT_DIV 0x19
#define MPU6050_REG_CONFIG 0x1A
#define MPU6050_REG_ACCEL_CONFIG 0x1C
#define MPU6050_REG_ACCEL_XOUT_H 0x3B
#define MPU6050_REG_PWR_MGMT_1 0x6B
#define MPU6050_REG_PWR_MGMT_2 0x6C
#define MPU6050_REG_WHO_AM_I 0x75

#define BH1750_CMD_POWER_ON 0x01
#define BH1750_CMD_CONT_H_RES 0x10

#define BMP280_REG_CALIB 0x88
#define BMP280_REG_CHIP_ID 0xD0
#define BMP280_REG_CTRL_MEAS 0xF4
#define BMP280_REG_DATA 0xF7
#define BMP280_CHIP_ID 0x58
#define BMP280_CTRL_FORCED_TEMP_X1_PRESS_X1 0x25

#define I2C_TIMEOUT_MS 100

static i2c_master_bus_handle_t s_bus = NULL;
static i2c_master_dev_handle_t s_mpu_dev = NULL;
static i2c_master_dev_handle_t s_bh_dev = NULL;
static i2c_master_dev_handle_t s_bmp_dev = NULL;
static vl53l0x_handle_t s_tof = NULL;

static buno_bmp280_calib_t s_bmp_calib;
static bool s_bmp_calib_ok = false;
static SemaphoreHandle_t s_bmp_mutex = NULL;

static portMUX_TYPE s_snap_mux = portMUX_INITIALIZER_UNLOCKED;
static buno_sensors_snapshot_t s_snap;
static bool s_initialized = false;

static uint32_t uptime_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000LL);
}

static esp_err_t read_regs(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *buf, size_t len) {
    return i2c_master_transmit_receive(dev, &reg, 1, buf, len, I2C_TIMEOUT_MS);
}

static esp_err_t write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val) {
    uint8_t payload[2] = {reg, val};
    return i2c_master_transmit(dev, payload, sizeof(payload), I2C_TIMEOUT_MS);
}

static esp_err_t write_cmd(i2c_master_dev_handle_t dev, uint8_t cmd) {
    return i2c_master_transmit(dev, &cmd, 1, I2C_TIMEOUT_MS);
}

static bool add_i2c_device(uint8_t address, i2c_master_dev_handle_t *out) {
    esp_err_t err = i2c_master_probe(s_bus, address, 50);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "I2C device 0x%02X not found (%s)", address, esp_err_to_name(err));
        return false;
    }

    i2c_device_config_t cfg = {0};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = address;
    cfg.scl_speed_hz = I2C_BUS_HZ;
    cfg.scl_wait_us = 0;
    cfg.flags.disable_ack_check = 0;

    err = i2c_master_bus_add_device(s_bus, &cfg, out);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Add I2C device 0x%02X failed: %s", address, esp_err_to_name(err));
        return false;
    }
    return true;
}

static bool mpu6050_init(void) {
    if (!add_i2c_device(MPU6050_ADDR, &s_mpu_dev)) {
        return false;
    }

    uint8_t who = 0;
    esp_err_t err = read_regs(s_mpu_dev, MPU6050_REG_WHO_AM_I, &who, 1);
    if (err != ESP_OK || who != 0x68) {
        ESP_LOGW(TAG, "MPU6050 unexpected WHO_AM_I=0x%02X (%s)", who, esp_err_to_name(err));
        i2c_master_bus_rm_device(s_mpu_dev);
        s_mpu_dev = NULL;
        return false;
    }

    /* Wake, 100 Hz sample rate, 44 Hz DLPF, +/-2g full scale. */
    if (write_reg(s_mpu_dev, MPU6050_REG_PWR_MGMT_1, 0x01) != ESP_OK ||
        write_reg(s_mpu_dev, MPU6050_REG_PWR_MGMT_2, 0x00) != ESP_OK ||
        write_reg(s_mpu_dev, MPU6050_REG_SMPLRT_DIV, 0x09) != ESP_OK ||
        write_reg(s_mpu_dev, MPU6050_REG_CONFIG, 0x03) != ESP_OK ||
        write_reg(s_mpu_dev, MPU6050_REG_ACCEL_CONFIG, 0x00) != ESP_OK) {
        ESP_LOGW(TAG, "MPU6050 configuration failed");
        i2c_master_bus_rm_device(s_mpu_dev);
        s_mpu_dev = NULL;
        return false;
    }
    vTaskDelay((TickType_t)buno_ms_to_ticks(10u, configTICK_RATE_HZ));
    return true;
}

static bool bh1750_init(void) {
    if (!add_i2c_device(BH1750_ADDR, &s_bh_dev)) {
        return false;
    }
    if (write_cmd(s_bh_dev, BH1750_CMD_POWER_ON) != ESP_OK) {
        ESP_LOGW(TAG, "BH1750 power-on failed");
        i2c_master_bus_rm_device(s_bh_dev);
        s_bh_dev = NULL;
        return false;
    }
    vTaskDelay((TickType_t)buno_ms_to_ticks(10u, configTICK_RATE_HZ));
    if (write_cmd(s_bh_dev, BH1750_CMD_CONT_H_RES) != ESP_OK) {
        ESP_LOGW(TAG, "BH1750 continuous mode failed");
        i2c_master_bus_rm_device(s_bh_dev);
        s_bh_dev = NULL;
        return false;
    }
    vTaskDelay((TickType_t)buno_ms_to_ticks(180u, configTICK_RATE_HZ));
    return true;
}

static bool bmp280_init(void) {
    if (!add_i2c_device(BMP280_ADDR, &s_bmp_dev)) {
        return false;
    }

    uint8_t chip_id = 0;
    if (read_regs(s_bmp_dev, BMP280_REG_CHIP_ID, &chip_id, 1) != ESP_OK ||
        chip_id != BMP280_CHIP_ID) {
        ESP_LOGW(TAG, "BMP280 unexpected chip id=0x%02X", chip_id);
        i2c_master_bus_rm_device(s_bmp_dev);
        s_bmp_dev = NULL;
        return false;
    }

    uint8_t calib_raw[24] = {0};
    if (read_regs(s_bmp_dev, BMP280_REG_CALIB, calib_raw, sizeof(calib_raw)) != ESP_OK) {
        ESP_LOGW(TAG, "BMP280 calibration read failed");
        i2c_master_bus_rm_device(s_bmp_dev);
        s_bmp_dev = NULL;
        return false;
    }
    buno_bmp280_parse_calib(calib_raw, &s_bmp_calib);
    s_bmp_calib_ok = true;
    return true;
}

static bool vl53l0x_init_driver(void) {
    if (i2c_master_probe(s_bus, VL53L0X_ADDR, 50) != ESP_OK) {
        ESP_LOGW(TAG, "VL53L0X 0x%02X not found", VL53L0X_ADDR);
        return false;
    }
    esp_err_t err = vl53l0x_create(&s_tof, s_bus);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "VL53L0X create failed: %s", esp_err_to_name(err));
        s_tof = NULL;
        return false;
    }
    err = vl53l0x_init(s_tof);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "VL53L0X init failed: %s", esp_err_to_name(err));
        /* The wrapper only allows destroy after a successful init. */
        s_tof = NULL;
        return false;
    }
    return true;
}

static void update_imu(int32_t x_mg, int32_t y_mg, int32_t z_mg, uint32_t now) {
    portENTER_CRITICAL(&s_snap_mux);
    s_snap.imu.x_mg = x_mg;
    s_snap.imu.y_mg = y_mg;
    s_snap.imu.z_mg = z_mg;
    s_snap.imu.valid = true;
    s_snap.imu.updated_ms = now;
    s_snap.updated_ms = now;
    portEXIT_CRITICAL(&s_snap_mux);
}

static void update_tof(bool valid, uint16_t distance_mm, uint32_t now) {
    portENTER_CRITICAL(&s_snap_mux);
    s_snap.tof.valid = valid;
    s_snap.tof.distance_mm = distance_mm;
    s_snap.tof.updated_ms = now;
    s_snap.updated_ms = now;
    portEXIT_CRITICAL(&s_snap_mux);
}

static void update_light(uint32_t lux, uint32_t now) {
    portENTER_CRITICAL(&s_snap_mux);
    s_snap.light.valid = true;
    s_snap.light.lux = lux;
    s_snap.light.updated_ms = now;
    s_snap.updated_ms = now;
    portEXIT_CRITICAL(&s_snap_mux);
}

static void update_env_cache(const buno_env_sample_t *sample) {
    portENTER_CRITICAL(&s_snap_mux);
    s_snap.env = *sample;
    s_snap.updated_ms = uptime_ms();
    portEXIT_CRITICAL(&s_snap_mux);
}

static void imu_task(void *arg) {
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    while (true) {
        uint8_t raw[6] = {0};
        if (s_mpu_dev != NULL && read_regs(s_mpu_dev, MPU6050_REG_ACCEL_XOUT_H, raw, sizeof(raw)) == ESP_OK) {
            int16_t ax = (int16_t)(((uint16_t)raw[0] << 8) | raw[1]);
            int16_t ay = (int16_t)(((uint16_t)raw[2] << 8) | raw[3]);
            int16_t az = (int16_t)(((uint16_t)raw[4] << 8) | raw[5]);
            update_imu(
                buno_mpu6050_raw_to_mg(ax),
                buno_mpu6050_raw_to_mg(ay),
                buno_mpu6050_raw_to_mg(az),
                uptime_ms());
        }
        vTaskDelayUntil(&last_wake, (TickType_t)buno_ms_to_ticks(10u, configTICK_RATE_HZ));
    }
}

static void tof_task(void *arg) {
    (void)arg;
    while (true) {
        vl53l0x_data_t data = {0};
        esp_err_t err = vl53l0x_single_measure(s_tof, &data);
        bool valid = (err == ESP_OK && data.valid && data.distance_mm > 0);
        update_tof(valid, valid ? data.distance_mm : 0, uptime_ms());
        /* Single-shot takes ~33 ms; 17 ms extra gives a nominal 20 Hz loop. */
        vTaskDelay((TickType_t)buno_ms_to_ticks(17u, configTICK_RATE_HZ));
    }
}

static void aux_task(void *arg) {
    (void)arg;
    uint32_t last_light_ms = 0;
    uint32_t last_env_ms = 0;
    bool first = true;

    while (true) {
        uint32_t now = uptime_ms();

        if (s_bh_dev != NULL && (first || (uint32_t)(now - last_light_ms) >= 1000u)) {
            uint8_t raw[2] = {0};
            if (i2c_master_receive(s_bh_dev, raw, sizeof(raw), I2C_TIMEOUT_MS) == ESP_OK) {
                uint16_t count = (uint16_t)(((uint16_t)raw[0] << 8) | raw[1]);
                update_light(buno_bh1750_raw_to_lux(count), uptime_ms());
            }
            last_light_ms = now;
        }

        if (s_bmp_dev != NULL && (first || (uint32_t)(now - last_env_ms) >= 2000u)) {
            buno_env_sample_t env;
            (void)buno_sensors_read_env(&env);
            last_env_ms = now;
        }

        first = false;
        vTaskDelay((TickType_t)buno_ms_to_ticks(50u, configTICK_RATE_HZ));
    }
}

void buno_sensors_init(void) {
    if (s_initialized) {
        return;
    }
    s_initialized = true;
    memset(&s_snap, 0, sizeof(s_snap));
    s_snap.updated_ms = uptime_ms();

    s_bmp_mutex = xSemaphoreCreateMutex();
    if (s_bmp_mutex == NULL) {
        ESP_LOGE(TAG, "Failed to create BMP280 mutex");
    }

    /* TTP223 OUT is active-high [VERIFY]; weak pulldown avoids a floating input. */
    gpio_config_t touch_cfg = {0};
    touch_cfg.pin_bit_mask = (1ULL << TOUCH_PIN);
    touch_cfg.mode = GPIO_MODE_INPUT;
    touch_cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    touch_cfg.pull_down_en = GPIO_PULLDOWN_ENABLE;
    touch_cfg.intr_type = GPIO_INTR_DISABLE;
    esp_err_t gpio_err = gpio_config(&touch_cfg);
    if (gpio_err != ESP_OK) {
        ESP_LOGE(TAG, "Touch GPIO config failed: %s", esp_err_to_name(gpio_err));
    }

    /* Bare TCRT5000L outputs are pulled up externally (10k) and go LOW on reflection. */
    gpio_config_t drop_cfg = {0};
    drop_cfg.pin_bit_mask = (1ULL << DROP_FL) | (1ULL << DROP_FR) |
                            (1ULL << DROP_BL) | (1ULL << DROP_BR);
    drop_cfg.mode = GPIO_MODE_INPUT;
    drop_cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    drop_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    drop_cfg.intr_type = GPIO_INTR_DISABLE;
    gpio_err = gpio_config(&drop_cfg);
    if (gpio_err != ESP_OK) {
        ESP_LOGE(TAG, "Drop GPIO config failed: %s", esp_err_to_name(gpio_err));
    }

    i2c_master_bus_config_t bus_cfg = {0};
    bus_cfg.i2c_port = I2C_NUM_0;
    bus_cfg.sda_io_num = I2C_SDA;
    bus_cfg.scl_io_num = I2C_SCL;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.intr_priority = 0;
    bus_cfg.trans_queue_depth = 0;
    /* External pull-ups are required for 400 kHz operation. */
    bus_cfg.flags.enable_internal_pullup = false;

    esp_err_t err = i2c_new_master_bus(&bus_cfg, &s_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus init failed on SDA=%d SCL=%d: %s",
                 (int)I2C_SDA, (int)I2C_SCL, esp_err_to_name(err));
        return;
    }

    bool imu_ok = mpu6050_init();
    bool bh_ok = bh1750_init();
    bool bmp_ok = bmp280_init();
    bool tof_ok = vl53l0x_init_driver();

    uint32_t present = 0;
    if (imu_ok) {
        present |= BUNO_SENSOR_PRESENT_IMU;
    }
    if (tof_ok) {
        present |= BUNO_SENSOR_PRESENT_TOF;
    }
    if (bh_ok) {
        present |= BUNO_SENSOR_PRESENT_LIGHT;
    }
    if (bmp_ok) {
        present |= BUNO_SENSOR_PRESENT_ENV;
    }

    portENTER_CRITICAL(&s_snap_mux);
    s_snap.present_mask = present;
    portEXIT_CRITICAL(&s_snap_mux);

    ESP_LOGI(TAG, "Sensors present: IMU=%d ToF=%d BH1750=%d BMP280=%d (mask=0x%02lX)",
             imu_ok ? 1 : 0, tof_ok ? 1 : 0, bh_ok ? 1 : 0, bmp_ok ? 1 : 0,
             (unsigned long)present);

    if (imu_ok) {
        xTaskCreate(imu_task, "buno_imu", 4096, NULL, 6, NULL);
    }
    if (tof_ok) {
        xTaskCreate(tof_task, "buno_tof", 6144, NULL, 5, NULL);
    }
    if (bh_ok || bmp_ok) {
        xTaskCreate(aux_task, "buno_aux", 4096, NULL, 4, NULL);
    }
}

void buno_sensors_get_snapshot(buno_sensors_snapshot_t *out) {
    if (out == NULL) {
        return;
    }
    portENTER_CRITICAL(&s_snap_mux);
    *out = s_snap;
    portEXIT_CRITICAL(&s_snap_mux);
}

bool buno_sensors_read_env(buno_env_sample_t *out) {
    buno_env_sample_t sample;
    memset(&sample, 0, sizeof(sample));
    sample.humidity_x100 = 0xFFFFu;
    sample.updated_ms = uptime_ms();

    bool ok = false;
    if (s_bmp_mutex != NULL) {
        xSemaphoreTake(s_bmp_mutex, portMAX_DELAY);
    }

    if (s_bmp_dev != NULL && s_bmp_calib_ok) {
        if (write_reg(s_bmp_dev, BMP280_REG_CTRL_MEAS, BMP280_CTRL_FORCED_TEMP_X1_PRESS_X1) == ESP_OK) {
            vTaskDelay((TickType_t)buno_ms_to_ticks(15u, configTICK_RATE_HZ));
            uint8_t raw[6] = {0};
            if (read_regs(s_bmp_dev, BMP280_REG_DATA, raw, sizeof(raw)) == ESP_OK) {
                int32_t adc_t = 0;
                int32_t adc_p = 0;
                buno_bmp280_parse_raw(raw, &adc_t, &adc_p);
                int32_t temp_c_x100 = 0;
                uint32_t pressure_pa = 0;
                if (buno_bmp280_compensate(&s_bmp_calib, adc_t, adc_p, &temp_c_x100, &pressure_pa)) {
                    sample.valid = true;
                    sample.temp_c_x100 = temp_c_x100;
                    sample.pressure_pa = pressure_pa;
                    sample.updated_ms = uptime_ms();
                    ok = true;
                }
            }
        }
        if (!ok) {
            ESP_LOGW(TAG, "BMP280 forced read failed");
        }
    }

    if (s_bmp_mutex != NULL) {
        xSemaphoreGive(s_bmp_mutex);
    }

    update_env_cache(&sample);
    if (out != NULL) {
        *out = sample;
    }
    return ok;
}

bool buno_sensors_touch_pressed(void) {
    return gpio_get_level(TOUCH_PIN) != 0;
}

uint8_t buno_sensors_drop_reflect_mask(void) {
    uint8_t mask = 0;
    if (gpio_get_level(DROP_FL) == 0) {
        mask |= BUNO_DROP_FL_BIT;
    }
    if (gpio_get_level(DROP_FR) == 0) {
        mask |= BUNO_DROP_FR_BIT;
    }
    if (gpio_get_level(DROP_BL) == 0) {
        mask |= BUNO_DROP_BL_BIT;
    }
    if (gpio_get_level(DROP_BR) == 0) {
        mask |= BUNO_DROP_BR_BIT;
    }
    return mask;
}
