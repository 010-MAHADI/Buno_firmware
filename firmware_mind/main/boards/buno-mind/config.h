/* ===== buno-mind (ESP-A) — Authoritative Pin Map =====
 * Must remain 100% identical to:
 *   - Plans/Buno_Pin_Diagram.md (v1.4)
 *   - Plans/Buno_Pin_Diagram_Visual.pdf (v1.2, manual update pending)
 *   - Plans/Buno_Coding_Plan.md (§5.1, v2.4)
 */
#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>
#include <driver/uart.h>

/* Audio: I2S0 full-duplex (left INMP441 + MAX98357A); I2S1 slave captures right mic */
#define AUDIO_INPUT_SAMPLE_RATE   16000
#define AUDIO_OUTPUT_SAMPLE_RATE  16000
#define AUDIO_I2S_GPIO_BCLK       GPIO_NUM_5
#define AUDIO_I2S_GPIO_WS         GPIO_NUM_4
#define AUDIO_I2S_GPIO_DIN       GPIO_NUM_6   /* left mic (L/R=GND); mono AFE input */
#define AUDIO_I2S_GPIO_DOUT       GPIO_NUM_7   /* MAX98357A DIN */
#define BUNO_I2S1_GPIO_DIN        GPIO_NUM_15  /* M7: right mic (I2S1 slave RX for DOA) */
#define BUNO_AMP_SD_GPIO          GPIO_NUM_16  /* MAX98357A SD (high=on, low=mute) */

/* Inter-board UART1 Link (921,600 baud, 1k series resistors) & Partner Reset */
#define BUNO_LINK_UART            UART_NUM_1
#define BUNO_LINK_TX_GPIO         GPIO_NUM_17  /* -> ESP-B RX (18) */
#define BUNO_LINK_RX_GPIO         GPIO_NUM_18  /* <- ESP-B TX (17) */
#define BUNO_LINK_BAUD            921600
#define BUNO_B_RESET_GPIO         GPIO_NUM_2   /* open-drain -> ESP-B RST */

/* Privacy, LDR & I2C */
#define BUNO_MIC_MUTE_SENSE       GPIO_NUM_1   /* DPDT hardware mic-mute sense (pull-up) */
#define BUNO_LDR_GPIO             GPIO_NUM_10  /* bare LDR ADC1_CH9: 3.3V->LDR->node->10k->GND */
#define BUNO_I2C_SDA_GPIO         GPIO_NUM_8   /* optional DS3231 (I2C) */
#define BUNO_I2C_SCL_GPIO         GPIO_NUM_9

/* Camera: plugs directly into native 'USB' Type-C port (GPIO 19 D-, GPIO 20 D+).
 * USB-OTG pad CLOSED on ESP-A only; IN-OUT OPEN; powered via 'COM' port pigtail.
 * USB UVC only (DVP fallback dropped). GPIO 14 remains spare.
 */

/* Built-in BOOT button (DevKitC-1) for M0 Wi-Fi config / chat toggle */
#define BOOT_BUTTON_GPIO          GPIO_NUM_0

/* Forbidden GPIOs: 3/45/46 (strapping), 35-37 (octal PSRAM), 43/44 (UART0 COM), 48 (RGB LED) */

#endif  // _BOARD_CONFIG_H_
