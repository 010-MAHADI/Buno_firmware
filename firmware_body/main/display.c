#include "display.h"

#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"

#include "board_pins.h"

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

static inline uint16_t rgb565_be(uint8_t r, uint8_t g, uint8_t b) {
    uint16_t c = (uint16_t)(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
    return (uint16_t)((c >> 8) | (c << 8));
}

static void fb_fill(uint16_t color_be) {
    if (!s_fb) {
        return;
    }
    for (int i = 0; i < BUNO_LCD_W * BUNO_LCD_H; ++i) {
        s_fb[i] = color_be;
    }
}

static void fb_fill_rect(int x, int y, int w, int h, uint16_t color_be) {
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
            row[xx] = color_be;
        }
    }
}

static void fb_fill_round_rect(int x, int y, int w, int h, int r, uint16_t color_be) {
    if (!s_fb || w <= 0 || h <= 0) {
        return;
    }
    if (r <= 0) {
        fb_fill_rect(x, y, w, h, color_be);
        return;
    }
    if (r * 2 > w) {
        r = w / 2;
    }
    if (r * 2 > h) {
        r = h / 2;
    }

    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > BUNO_LCD_W ? BUNO_LCD_W : (x + w);
    int y1 = (y + h) > BUNO_LCD_H ? BUNO_LCD_H : (y + h);
    int r2 = r * r;

    for (int yy = y0; yy < y1; ++yy) {
        int dy = 0;
        if (yy < y + r) {
            dy = (y + r) - yy;
        } else if (yy >= y + h - r) {
            dy = yy - (y + h - r - 1);
        }
        uint16_t *row = &s_fb[yy * BUNO_LCD_W];
        for (int xx = x0; xx < x1; ++xx) {
            int dx = 0;
            if (xx < x + r) {
                dx = (x + r) - xx;
            } else if (xx >= x + w - r) {
                dx = xx - (x + w - r - 1);
            }
            if (dx == 0 || dy == 0 || (dx * dx + dy * dy) <= r2) {
                row[xx] = color_be;
            }
        }
    }
}

static void fb_flush(void) {
    if (!s_ready || !s_panel || !s_fb || !s_dma_strip) {
        return;
    }
    for (int y = 0; y < BUNO_LCD_H; y += BUNO_STRIP_LINES) {
        int lines = (y + BUNO_STRIP_LINES <= BUNO_LCD_H) ? BUNO_STRIP_LINES : (BUNO_LCD_H - y);
        memcpy(s_dma_strip, &s_fb[y * BUNO_LCD_W], (size_t)lines * BUNO_LCD_W * sizeof(uint16_t));
        esp_lcd_panel_draw_bitmap(s_panel, 0, y, BUNO_LCD_W, y + lines, s_dma_strip);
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

void buno_display_set_brightness(uint8_t pct) {
    if (pct > 100) {
        pct = 100;
    }
    uint32_t duty = (1023u * pct) / 100u;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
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

    s_fb = heap_caps_malloc(BUNO_LCD_W * BUNO_LCD_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_fb) {
        s_fb = malloc(BUNO_LCD_W * BUNO_LCD_H * sizeof(uint16_t));
    }
    s_dma_strip = heap_caps_malloc(BUNO_LCD_W * BUNO_STRIP_LINES * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);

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
        rgb565_be(255, 255, 255),
        rgb565_be(255, 255, 0),
        rgb565_be(0, 255, 255),
        rgb565_be(0, 255, 0),
        rgb565_be(255, 0, 255),
        rgb565_be(255, 0, 0),
        rgb565_be(0, 0, 255),
        rgb565_be(16, 16, 20),
    };
    int bar_w = BUNO_LCD_W / 8;
    for (int i = 0; i < 8; ++i) {
        fb_fill_rect(i * bar_w, 0, bar_w, BUNO_LCD_H - 28, bars[i]);
    }
    fb_fill_rect(0, BUNO_LCD_H - 28, BUNO_LCD_W, 28, rgb565_be(15, 20, 30));
    fb_fill_rect(12, BUNO_LCD_H - 18, 216, 8, rgb565_be(0, 210, 255));
    fb_flush();
}

void buno_display_render_face(
    uint8_t expr_base,
    int8_t gaze_x,
    int8_t gaze_y,
    bool blink_closed,
    buno_disp_link_state_t link_state
) {
    if (!s_ready) {
        return;
    }

    const uint16_t bg = rgb565_be(10, 12, 18);
    uint16_t eye_color = rgb565_be(40, 215, 255);
    if (link_state == BUNO_DISP_LINK_LOST) {
        eye_color = rgb565_be(255, 175, 50);
    } else if (link_state == BUNO_DISP_LINK_PROTO_MISMATCH) {
        eye_color = rgb565_be(255, 70, 70);
    } else if (expr_base == 1) {
        eye_color = rgb565_be(75, 245, 180);
    }

    const uint16_t pupil_highlight = rgb565_be(220, 250, 255);
    fb_fill(bg);

    int gx = gaze_x;
    int gy = gaze_y;
    if (gx < -10) gx = -10;
    if (gx > 10) gx = 10;
    if (gy < -10) gy = -10;
    if (gy > 10) gy = 10;

    const int eye_w = 56;
    const int eye_h = (link_state == BUNO_DISP_LINK_LOST) ? 46 : 74;
    const int left_x = 46 + gx;
    const int right_x = 138 + gx;
    const int eye_y = 66 + gy + ((74 - eye_h) / 2);

    if (blink_closed) {
        fb_fill_round_rect(left_x, 98 + gy, eye_w, 10, 5, eye_color);
        fb_fill_round_rect(right_x, 98 + gy, eye_w, 10, 5, eye_color);
    } else {
        fb_fill_round_rect(left_x, eye_y, eye_w, eye_h, 18, eye_color);
        fb_fill_round_rect(right_x, eye_y, eye_w, eye_h, 18, eye_color);
        /* Crisp specular highlights */
        fb_fill_round_rect(left_x + 12, eye_y + 12, 12, 14, 6, pupil_highlight);
        fb_fill_round_rect(right_x + 12, eye_y + 12, 12, 14, 6, pupil_highlight);
    }

    /* Simple clean mouth line/smile */
    if (link_state == BUNO_DISP_LINK_LOST) {
        fb_fill_round_rect(104, 174, 32, 6, 3, eye_color);
    } else {
        fb_fill_round_rect(96, 170, 48, 8, 4, eye_color);
        fb_fill_round_rect(92, 165, 10, 10, 4, eye_color);
        fb_fill_round_rect(138, 165, 10, 10, 4, eye_color);
    }

    /* Link indicator bar at bottom: green=OK, yellow=waiting, orange=lost, red=mismatch */
    uint16_t status_color = rgb565_be(240, 200, 40);
    if (link_state == BUNO_DISP_LINK_OK) {
        status_color = rgb565_be(40, 230, 120);
    } else if (link_state == BUNO_DISP_LINK_LOST) {
        status_color = rgb565_be(255, 110, 40);
    } else if (link_state == BUNO_DISP_LINK_PROTO_MISMATCH) {
        status_color = rgb565_be(255, 45, 45);
    }
    fb_fill_round_rect(80, 218, 80, 8, 4, status_color);

    fb_flush();
}
