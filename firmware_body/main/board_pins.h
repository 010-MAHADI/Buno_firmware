/* ===== buno-body (ESP-B) — Authoritative Pin Map =====
 * Must remain 100% identical to:
 *   - Plans/Buno_Pin_Diagram.md (v1.4)
 *   - Plans/Buno_Pin_Diagram_Visual.pdf (v1.2, manual update pending)
 *   - Plans/Buno_Coding_Plan.md (§6.1, v2.4)
 */
#pragma once

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/uart.h"

/* Display (bench 240x240 ST7789 prototype; final bare 2.01" 240x296 ST7789P3 landscape, FPC [VERIFY]) */
#define DISP_SPI_HOST   SPI2_HOST
#define DISP_CS         GPIO_NUM_10   /* leave unconnected if module lacks CS */
#define DISP_MOSI       GPIO_NUM_11
#define DISP_SCK        GPIO_NUM_12
#define DISP_DC         GPIO_NUM_13
#define DISP_RES        GPIO_NUM_14
#define DISP_BL         GPIO_NUM_21   /* PWM via NPN transistor (BC547) */

/* Shared I2C bus (400 kHz): IMU 0x68, ToF 0x29, BMP280 0x76, INA226 0x40 (BH1750 dropped) */
#define I2C_SDA         GPIO_NUM_8
#define I2C_SCL         GPIO_NUM_9

/* Touch & Drop Sensors */
#define TOUCH_PIN       GPIO_NUM_16   /* TTP223 OUT */
#define DROP_FL         GPIO_NUM_39   /* bare TCRT5000L + 220R/10k */
#define DROP_FR         GPIO_NUM_40
#define DROP_BL         GPIO_NUM_41
#define DROP_BR         GPIO_NUM_42

/* 4x MG90S Servos (direct LEDC PWM, 10k pull-down each) + Rail Switch */
#define SERVO_1         GPIO_NUM_15   /* Hip Left */
#define SERVO_2         GPIO_NUM_7    /* Hip Right */
#define SERVO_3         GPIO_NUM_6    /* Ankle Left */
#define SERVO_4         GPIO_NUM_5    /* Ankle Right */
#define SERVO_EN        GPIO_NUM_2    /* Active high; 100k pull-down */

/* Inter-board UART1 Link (921,600 baud, 1k series resistors) & Partner Reset */
#define LINK_UART       UART_NUM_1
#define LINK_TX         GPIO_NUM_17   /* -> ESP-A RX (18) */
#define LINK_RX         GPIO_NUM_18   /* <- ESP-A TX (17) */
#define LINK_BAUD       921600
#define A_RESET         GPIO_NUM_4    /* open-drain -> ESP-A RST */

/* ESP-B GPIO1 is reserved for headset sense (design unconfirmed; never LDR).
 * Spare GPIOs on ESP-B: 38, 47
 * Forbidden GPIOs: 0 (BOOT), 3/45/46 (strapping), 35-37 (PSRAM), 43/44 (UART0 COM), 48 (RGB LED)
 * Buzzer & MQ-2 removed (no pins); bare LDR lives on ESP-A GPIO10 (ADC1_CH9).
 */
