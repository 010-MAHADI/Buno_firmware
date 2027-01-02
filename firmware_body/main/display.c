#include "display.h"

#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/ledc.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"

#include "board_pins.h"
#include "face_render.h"

#define BUNO_LCD_W          240
#define BUNO_LCD_H          240
#define BUNO_LCD_SPI_HZ     (40 * 1000 * 1000)
#define BUNO_STRIP_LINES    24

static const char *TAG = "buno_display";

static esp_lcd_panel_io_handle_t s_panel_io = NULL;
static esp_lcd_panel_handle_t s_panel = NULL;
static uint16_t *s_fb = NULL;
static uint16_t *s_dma_strip = NULL;
static bool s_ready = false;
static bool s_power_on = true;
static uint8_t s_brightness_pct = 80;
static buno_face_t s_face;

static inline uint16_t rgb565_native(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((uint16_t)(r & 0xF8u) << 8) |
                      ((uint16_t)(g & 0xFCu) << 3) |
                      ((uint16_t)b >> 3));
}

static void fb_fill_rect(int x, int y, int w, int h, uint16_t color) {
    if (!s_fb || w <= 0 || h <= 0) {
        return;
    }
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > BUNO_LCD_W ? BUNO_LCD_W : (x + w);
    int y1 = (y + h) > BUNO_LCD_H ? BUNO_LCD_H : (y + h);
    for (int yy = y0; yy < y1; ++yy) {
        uint16_t *row = &s_fb[yy * BUNO_LCD_W];
        for (int xx = x0; xx < x1; ++xx) {
            row[xx] = color;
        }
    }
}

/* Flush the native RGB565 framebuffer, byte-swapping each strip for the
 * ST7789 SPI big-endian pixel stream (same wire order as the old renderer). */
static void fb_flush(void) {
    if (!s_ready || !s_panel || !s_fb || !s_dma_strip) {
        return;
    }
    for (int y = 0; y < BUNO_LCD_H; y += BUNO_STRIP_LINES) {
        int lines = (y + BUNO_STRIP_LINES <= BUNO_LCD_H)
            ? BUNO_STRIP_LINES : (BUNO_LCD_H - y);
        int count = lines * BUNO_LCD_W;
        const uint16_t *src = &s_fb[y * BUNO_LCD_W];
        for (int i = 0; i < count; ++i) {
            uint16_t c = src[i];
            s_dma_strip[i] = (uint16_t)((c >> 8) | (c << 8));
        }
        esp_lcd_panel_draw_bitmap(s_panel, 0, y, BUNO_LCD_W, y + lines,
                                  s_dma_strip);
    }
}

static void init_backlight_pwm(void) {
    const ledc_timer_config_t timer_cfg = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 20000,
        .clk_cfg = LEDC_AUTO_CLK,
        .deconfigure = false,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    const ledc_channel_config_t ch_cfg = {
        .gpio_num = DISP_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
        .flags = {
            .output_invert = 0,  /* NPN transistor high-side/low-side switch: high = ON */
        },
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
}

static void apply_backlight_duty(uint8_t pct) {
    if (pct > 100) {
        pct = 100;
    }
    uint32_t duty = (1023u * pct) / 100u;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void buno_display_set_brightness(uint8_t pct) {
    if (pct > 100) {
        pct = 100;
    }
    s_brightness_pct = pct;
    if (s_power_on) {
        apply_backlight_duty(pct);
    }
}

void buno_display_set_power(bool on) {
    if (s_power_on == on) {
        return;
    }
    s_power_on = on;
    apply_backlight_duty(on ? s_brightness_pct : 0);
}

bool buno_display_is_powered(void) {
    return s_power_on;
}

void buno_display_init(void) {
    init_backlight_pwm();

    spi_bus_config_t bus_cfg = {
        .mosi_io_num = DISP_MOSI,
        .miso_io_num = GPIO_NUM_NC,
        .sclk_io_num = DISP_SCK,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = BUNO_LCD_W * BUNO_STRIP_LINES * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(DISP_SPI_HOST, &bus_cfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = DISP_CS,
        .dc_gpio_num = DISP_DC,
        .spi_mode = 0,
        .pclk_hz = BUNO_LCD_SPI_HZ,
        .trans_queue_depth = 8,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(DISP_SPI_HOST, &io_cfg, &s_panel_io));

    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = DISP_RES,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(s_panel_io, &panel_cfg, &s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    if (esp_lcd_panel_init(s_panel) != ESP_OK) {
        ESP_LOGE(TAG, "ST7789 init failed (check display wiring)");
        return;
    }
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(s_panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));

    s_fb = heap_caps_malloc(BUNO_LCD_W * BUNO_LCD_H * sizeof(uint16_t),
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_fb) {
        s_fb = malloc(BUNO_LCD_W * BUNO_LCD_H * sizeof(uint16_t));
    }
    s_dma_strip = heap_caps_malloc(BUNO_LCD_W * BUNO_STRIP_LINES * sizeof(uint16_t),
                                   MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);

    if (!s_fb || !s_dma_strip) {
        ESP_LOGE(TAG, "Failed to allocate display buffers");
        return;
    }

    s_ready = true;
    buno_display_set_brightness(80);
    ESP_LOGI(TAG, "ST7789 240x240 display initialized (SPI=%d MHz, RES=GPIO%d, BL=GPIO%d)",
             BUNO_LCD_SPI_HZ / 1000000, DISP_RES, DISP_BL);
}

void buno_display_show_color_bars(void) {
    if (!s_ready) {
        return;
    }
    const uint16_t bars[8] = {
        rgb565_native(255, 255, 255),
        rgb565_native(255, 255, 0),
        rgb565_native(0, 255, 255),
        rgb565_native(0, 255, 0),
        rgb565_native(255, 0, 255),
        rgb565_native(255, 0, 0),
        rgb565_native(0, 0, 255),
        rgb565_native(16, 16, 20),
    };
    memset(s_fb, 0, BUNO_LCD_W * BUNO_LCD_H * sizeof(uint16_t));
    int bar_w = BUNO_LCD_W / 8;
    for (int i = 0; i < 8; ++i) {
        fb_fill_rect(i * bar_w, 0, bar_w, BUNO_LCD_H - 28, bars[i]);
    }
    fb_fill_rect(0, BUNO_LCD_H - 28, BUNO_LCD_W, 28, rgb565_native(15, 20, 30));
    fb_fill_rect(12, BUNO_LCD_H - 18, 216, 8, rgb565_native(0, 210, 255));
    fb_flush();
}

void buno_display_render_expression(
    uint8_t expr_base,
    uint8_t intensity,
    uint8_t modifier,
    int8_t gaze_x,
    int8_t gaze_y,
    bool blink_pulse,
    uint8_t mouth_level,
    uint32_t now_ms
) {
    if (!s_ready || !s_fb) {
        return;
    }
    if (!s_face.initialized) {
        buno_face_init(&s_face, BUNO_LCD_W, BUNO_LCD_H, now_ms, 0x42554E4Fu);
    }
    buno_face_render(&s_face, expr_base, intensity, modifier,
                     gaze_x, gaze_y, blink_pulse, mouth_level,
                     now_ms, s_fb);
    fb_flush();
}
