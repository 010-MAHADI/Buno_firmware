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
#include "expression.h"
#include "protocol_gen.h"

#define BUNO_LCD_W          240
#define BUNO_LCD_H          240
#define BUNO_LCD_SPI_HZ     (40 * 1000 * 1000)
#define BUNO_STRIP_LINES    24

#define FACE_CX     120
#define EYE_Y       96
#define EYE_DX      42
#define MOUTH_Y     170
#define STATUS_Y    226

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

static void fb_fill_circle(int cx, int cy, int r, uint16_t color_be) {
    if (!s_fb || r <= 0) {
        return;
    }
    int y0 = cy - r < 0 ? 0 : cy - r;
    int y1 = cy + r + 1 > BUNO_LCD_H ? BUNO_LCD_H : cy + r + 1;
    int x0 = cx - r < 0 ? 0 : cx - r;
    int x1 = cx + r + 1 > BUNO_LCD_W ? BUNO_LCD_W : cx + r + 1;
    int r2 = r * r;
    for (int yy = y0; yy < y1; ++yy) {
        int dy = yy - cy;
        uint16_t *row = &s_fb[yy * BUNO_LCD_W];
        for (int xx = x0; xx < x1; ++xx) {
            int dx = xx - cx;
            if (dx * dx + dy * dy <= r2) {
                row[xx] = color_be;
            }
        }
    }
}

/* Ellipse with optional vertical shear: x' = dx - (shear * dy) / 100.
 * shear in -100..100 gives a clean slanted eye without trigonometry. */
static void fb_fill_ellipse_shear(
    int cx, int cy, int rx, int ry, int shear, uint16_t color_be
) {
    if (!s_fb || rx <= 0 || ry <= 0) {
        return;
    }
    int y0 = cy - ry < 0 ? 0 : cy - ry;
    int y1 = cy + ry + 1 > BUNO_LCD_H ? BUNO_LCD_H : cy + ry + 1;
    int rx2 = rx * rx;
    int ry2 = ry * ry;
    int limit = rx2 * ry2;
    int max_shift = (abs(shear) * ry) / 100 + 2;
    for (int yy = y0; yy < y1; ++yy) {
        int dy = yy - cy;
        int shift = (shear * dy) / 100;
        int x0 = cx - rx + shift - max_shift;
        int x1 = cx + rx + shift + max_shift;
        if (x0 < 0) x0 = 0;
        if (x1 > BUNO_LCD_W) x1 = BUNO_LCD_W;
        uint16_t *row = &s_fb[yy * BUNO_LCD_W];
        for (int xx = x0; xx < x1; ++xx) {
            int dx = xx - cx - shift;
            if (dx * dx * ry2 + dy * dy * rx2 <= limit) {
                row[xx] = color_be;
            }
        }
    }
}

static void fb_fill_ellipse(int cx, int cy, int rx, int ry, uint16_t color_be) {
    fb_fill_ellipse_shear(cx, cy, rx, ry, 0, color_be);
}

/* Half ellipse starting at flat edge y=top_y and extending down (bottom=true)
 * or up (bottom=false). */
static void fb_fill_ellipse_half(
    int cx, int top_y, int rx, int ry, bool bottom, uint16_t color_be
) {
    if (!s_fb || rx <= 0 || ry <= 0) {
        return;
    }
    int y_start = bottom ? top_y : top_y - ry;
    int y_end = bottom ? top_y + ry : top_y;
    if (y_start < 0) y_start = 0;
    if (y_end > BUNO_LCD_H - 1) y_end = BUNO_LCD_H - 1;
    int rx2 = rx * rx;
    int ry2 = ry * ry;
    int limit = rx2 * ry2;
    int x0 = cx - rx < 0 ? 0 : cx - rx;
    int x1 = cx + rx + 1 > BUNO_LCD_W ? BUNO_LCD_W : cx + rx + 1;
    for (int yy = y_start; yy <= y_end; ++yy) {
        int dy = bottom ? (yy - top_y) : (top_y - yy);
        if (dy < 0 || dy > ry) {
            continue;
        }
        uint16_t *row = &s_fb[yy * BUNO_LCD_W];
        for (int xx = x0; xx < x1; ++xx) {
            int dx = xx - cx;
            if (dx * dx * ry2 + dy * dy * rx2 <= limit) {
                row[xx] = color_be;
            }
        }
    }
}

static void fb_fill_heart(int cx, int cy, int size, uint16_t color_be) {
    if (!s_fb || size <= 2) {
        return;
    }
    int r = size / 2 + 1;
    int lobe_cy = cy - size / 4;
    int lcx = cx - size / 4;
    int rcx = cx + size / 4;
    fb_fill_circle(lcx, lobe_cy, r, color_be);
    fb_fill_circle(rcx, lobe_cy, r, color_be);
    int bottom = cy + size;
    int top = lobe_cy;
    int total = bottom - top;
    if (total <= 0) {
        return;
    }
    int top_half = (size * 3) / 4;
    for (int yy = top; yy <= bottom; ++yy) {
        int t = yy - top;
        int half = (top_half * (total - t)) / total;
        if (half <= 0) {
            continue;
        }
        fb_fill_rect(cx - half, yy, half * 2 + 1, 1, color_be);
    }
}

/* Thick line drawn as a series of stamped circles along the segment. */
static void fb_stroke_line(
    int x0, int y0, int x1, int y1, int thickness, uint16_t color_be
) {
    int r = thickness / 2;
    if (r < 0) r = 0;
    int dx = x1 - x0;
    int dy = y1 - y0;
    int adx = abs(dx);
    int ady = abs(dy);
    int steps = adx > ady ? adx : ady;
    if (steps < 1) {
        fb_fill_circle(x0, y0, r, color_be);
        return;
    }
    for (int i = 0; i <= steps; ++i) {
        int xx = x0 + (dx * i) / steps;
        int yy = y0 + (dy * i) / steps;
        fb_fill_circle(xx, yy, r, color_be);
    }
}

/* Quadratic bezier stroke with fixed-point integer math. */
static void fb_stroke_bezier(
    int x0, int y0, int x1, int y1, int x2, int y2, int thickness, uint16_t color_be
) {
    const int steps = 32;
    int px = x0;
    int py = y0;
    int r = thickness / 2;
    if (r < 1) r = 1;
    for (int i = 1; i <= steps; ++i) {
        int j = steps - i;
        int w0 = j * j;
        int w1 = 2 * i * j;
        int w2 = i * i;
        int den = steps * steps;
        int xx = (w0 * x0 + w1 * x1 + w2 * x2) / den;
        int yy = (w0 * y0 + w1 * y1 + w2 * y2) / den;
        fb_stroke_line(px, py, xx, yy, thickness, color_be);
        px = xx;
        py = yy;
    }
    (void)r;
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

/* Clean-room vector spiral used by DIZZY eyes and swirl accent. */
static void draw_spiral_icon(int cx, int cy, int r, int thickness, uint16_t color) {
    static const int16_t kPts[][2] = {
        {0, -100}, {58, -80}, {94, -38}, {100, 15}, {73, 67}, {30, 94},
        {-18, 100}, {-62, 79}, {-92, 40}, {-100, -8}, {-80, -52}, {-48, -72},
        {-12, -66}, {12, -44}, {25, -18}, {18, 10}, {-2, 25}, {-22, 15},
        {-25, -4}, {-12, -18}, {2, -14}, {10, -2}, {4, 8}, {-8, 5},
    };
    int count = (int)(sizeof(kPts) / sizeof(kPts[0]));
    for (int i = 1; i < count; ++i) {
        int x0 = cx + (kPts[i - 1][0] * r) / 100;
        int y0 = cy + (kPts[i - 1][1] * r) / 100;
        int x1 = cx + (kPts[i][0] * r) / 100;
        int y1 = cy + (kPts[i][1] * r) / 100;
        fb_stroke_line(x0, y0, x1, y1, thickness, color);
    }
}

static void draw_eye(
    int cx, int cy, int side, const buno_expr_params_t *p,
    uint16_t eye_color, uint16_t highlight, bool blink_closed
) {
    int w = p->eye_w;
    int h = p->eye_h;
    if (blink_closed) {
        fb_fill_round_rect(cx - w / 2, cy - 5, w, 10, 5, eye_color);
        return;
    }

    switch (p->eye_shape) {
        case BUNO_EYE_ROUND: {
            int r = (w > h ? w : h) / 2;
            fb_fill_circle(cx, cy, r, eye_color);
            fb_fill_circle(cx - r / 3, cy - r / 3, r / 5 + 2, highlight);
            break;
        }
        case BUNO_EYE_HAPPY_ARC:
            fb_stroke_bezier(cx - w / 2, cy + h / 3, cx, cy - h, cx + w / 2, cy + h / 3,
                             10, eye_color);
            break;
        case BUNO_EYE_WIDE:
            fb_fill_ellipse(cx, cy, w / 2, h / 2, eye_color);
            fb_fill_circle(cx - w / 5, cy - h / 5, w / 6 + 2, highlight);
            fb_fill_circle(cx + w / 6, cy + h / 6, 4, highlight);
            break;
        case BUNO_EYE_SQUINT:
            fb_fill_ellipse(cx, cy, w / 2, h / 2, eye_color);
            break;
        case BUNO_EYE_HEART:
            fb_fill_heart(cx, cy - h / 5, (w < h ? w : h), eye_color);
            break;
        case BUNO_EYE_HALF_LID:
            fb_fill_ellipse_half(cx, cy, w / 2, h / 2, true, eye_color);
            fb_fill_round_rect(cx - w / 2 - 2, cy - 3, w + 4, 6, 3, eye_color);
            break;
        case BUNO_EYE_WINK:
            if (side < 0) {
                fb_fill_ellipse(cx, cy, w / 2, h / 2, eye_color);
                fb_fill_circle(cx - w / 6, cy - h / 5, w / 6 + 2, highlight);
            } else {
                fb_fill_round_rect(cx - w / 2, cy - 5, w, 10, 5, eye_color);
            }
            break;
        case BUNO_EYE_SAD: {
            int shear = side < 0 ? -45 : 45;
            fb_fill_ellipse_shear(cx, cy, w / 2, h / 2, shear, eye_color);
            fb_fill_circle(cx - w / 5, cy - h / 5, w / 7 + 2, highlight);
            break;
        }
        case BUNO_EYE_ANGRY: {
            int s = abs(p->eye_slant) > 20 ? abs(p->eye_slant) : 55;
            int shear = side < 0 ? s : -s;
            fb_fill_ellipse_shear(cx, cy, w / 2, h / 2, shear, eye_color);
            break;
        }
        case BUNO_EYE_DOT:
            fb_fill_circle(cx, cy, (w > h ? w : h) / 2, eye_color);
            break;
        case BUNO_EYE_SLEEP_ARC:
            fb_stroke_bezier(cx - w / 2, cy, cx, cy + h, cx + w / 2, cy, 9, eye_color);
            break;
        case BUNO_EYE_SPIRAL: {
            int r = (w < h ? w : h) / 2;
            if (r < 10) r = 10;
            draw_spiral_icon(cx, cy, r, 6, eye_color);
            break;
        }
        case BUNO_EYE_OVAL:
        default:
            fb_fill_ellipse(cx, cy, w / 2, h / 2, eye_color);
            fb_fill_circle(cx - w / 6, cy - h / 5, w / 7 + 2, highlight);
            break;
    }
}

static void draw_brows(int left_x, int right_x, int eye_y,
                       const buno_expr_params_t *p, uint16_t color) {
    if (p->brow == 0) {
        return;
    }
    int w = p->eye_w;
    int y = eye_y - p->eye_h / 2 - 12;
    if (p->brow == 1) {
        fb_stroke_bezier(left_x - w / 2, y + 3, left_x, y - 4, left_x + w / 2, y + 3, 6, color);
        fb_stroke_bezier(right_x - w / 2, y + 3, right_x, y - 4, right_x + w / 2, y + 3, 6, color);
    } else {
        int tilt = (p->brow_angle * w) / 200;
        if (tilt == 0) tilt = 6;
        fb_stroke_line(left_x - w / 2, y + tilt, left_x + w / 2, y - tilt, 6, color);
        fb_stroke_line(right_x - w / 2, y - tilt, right_x + w / 2, y + tilt, 6, color);
    }
}

static void draw_talk_mouth(int mx, int my, int w, int h,
                            uint16_t mouth_color, uint16_t inner, uint16_t tongue) {
    if (w < 8) w = 8;
    if (h < 6) h = 6;
    fb_fill_ellipse(mx, my, w / 2, h / 2, mouth_color);
    if (h >= 14) {
        int irx = w / 2 - 4;
        int iry = h / 2 - 4;
        if (irx < 1) irx = 1;
        if (iry < 1) iry = 1;
        fb_fill_ellipse(mx, my, irx, iry, inner);
        if (h >= 20) {
            fb_fill_ellipse(mx, my + iry / 3, irx * 2 / 3, iry / 2, tongue);
        }
    }
}

static void draw_mouth(const buno_expr_params_t *p, int mx, int my,
                       bool talking, uint8_t mouth_level,
                       uint16_t mouth_color, uint16_t inner, uint16_t tongue) {
    int w = p->mouth_w;
    int h = p->mouth_h;
    int curve = p->mouth_curve;
    int cpx = curve * 2;

    if (talking && mouth_level > 3) {
        int tw = w + (mouth_level * 10) / 100;
        int th = 6 + (mouth_level * 36) / 100;
        draw_talk_mouth(mx, my, tw, th, mouth_color, inner, tongue);
        return;
    }

    switch (p->mouth_type) {
        case BUNO_MOUTH_SMILE:
        case BUNO_MOUTH_TINY_SMILE:
            fb_stroke_bezier(mx - w / 2, my - cpx, mx, my + cpx * 2,
                             mx + w / 2, my - cpx, (h > 7 ? h : 7), mouth_color);
            break;
        case BUNO_MOUTH_OPEN_SMILE:
            fb_fill_ellipse_half(mx, my - 4, w / 2, h + 6, true, mouth_color);
            if (h >= 12) {
                fb_fill_ellipse_half(mx, my, w / 2 - 5, h - 1, true, inner);
                fb_fill_ellipse(mx, my + h / 2, w / 5, h / 5 + 1, tongue);
            }
            break;
        case BUNO_MOUTH_FROWN:
            fb_stroke_bezier(mx - w / 2, my - cpx, mx, my + cpx * 2,
                             mx + w / 2, my - cpx, (h > 7 ? h : 7), mouth_color);
            break;
        case BUNO_MOUTH_O_SHAPE:
            fb_fill_ellipse(mx, my, w / 2, h / 2, mouth_color);
            if (w >= 16 && h >= 12) {
                fb_fill_ellipse(mx, my, w / 2 - 4, h / 2 - 4, inner);
            }
            break;
        case BUNO_MOUTH_WAVY:
            fb_stroke_bezier(mx - w / 2, my, mx - w / 4, my - (h + 6),
                             mx, my, 7, mouth_color);
            fb_stroke_bezier(mx, my, mx + w / 4, my + (h + 6),
                             mx + w / 2, my, 7, mouth_color);
            break;
        case BUNO_MOUTH_SMIRK:
            fb_stroke_bezier(mx - w / 2, my + 3, mx + w / 6, my + cpx + h / 2,
                             mx + w / 2, my - 5, (h > 6 ? h : 7), mouth_color);
            break;
        case BUNO_MOUTH_OPEN_FROWN:
            fb_fill_ellipse_half(mx, my + 4, w / 2, h + 4, false, mouth_color);
            if (h >= 12) {
                fb_fill_ellipse_half(mx, my, w / 2 - 5, h - 1, false, inner);
            }
            break;
        case BUNO_MOUTH_WIDE_OPEN:
            fb_fill_ellipse(mx, my, w / 2, h / 2, mouth_color);
            fb_fill_ellipse(mx, my + 2, w / 2 - 5, h / 2 - 5, inner);
            fb_fill_ellipse(mx, my + h / 4, w / 5, h / 5, tongue);
            break;
        case BUNO_MOUTH_YAWN: {
            int ry = h / 2 + 4;
            fb_fill_ellipse(mx, my, w / 2 + 2, ry, mouth_color);
            if (w >= 16 && h >= 14) {
                fb_fill_ellipse(mx, my, w / 2 - 3, ry - 3, inner);
                fb_fill_ellipse(mx, my + ry / 3, w / 5, ry / 3, tongue);
            }
            break;
        }
        case BUNO_MOUTH_FLAT:
        case BUNO_MOUTH_LINE:
        default:
            fb_fill_round_rect(mx - w / 2, my - h / 2, w, (h < 6 ? 6 : h), 3, mouth_color);
            break;
    }
}

static void draw_accents(const buno_expr_params_t *p, int shift_x, int shift_y,
                         uint16_t eye_color) {
    uint16_t tear = rgb565_be(120, 205, 255);
    uint16_t pink = rgb565_be(255, 120, 170);
    uint16_t yellow = rgb565_be(255, 240, 150);
    uint16_t red = rgb565_be(255, 70, 70);

    if (p->accent_flags & BUNO_ACCENT_BLUSH) {
        uint16_t blush = rgb565_be(255, 120, 160);
        fb_fill_ellipse(60 + shift_x / 2, 138 + shift_y / 2, 18, 9, blush);
        fb_fill_ellipse(180 + shift_x / 2, 138 + shift_y / 2, 18, 9, blush);
    }

    if (p->accent_flags & BUNO_ACCENT_TEAR) {
        int lx = FACE_CX - EYE_DX + shift_x - p->eye_w / 2 + 6;
        int rx = FACE_CX + EYE_DX + shift_x + p->eye_w / 2 - 6;
        int ty = EYE_Y + shift_y + p->eye_h / 2 + 8;
        fb_fill_circle(lx, ty, 7, tear);
        fb_fill_circle(rx, ty + 6, 6, tear);
        fb_fill_circle(lx - 2, ty - 2, 2, rgb565_be(230, 250, 255));
    }

    if (p->accent_flags & BUNO_ACCENT_HEART) {
        fb_fill_heart(184, 52, 18, pink);
        fb_fill_heart(54, 48, 13, pink);
    }

    if (p->accent_flags & BUNO_ACCENT_ZZZ) {
        for (int i = 0; i < 3; ++i) {
            int size = 18 - i * 4;
            int x = 158 + i * 22;
            int y = 62 - i * 20;
            fb_stroke_line(x, y, x + size, y, 5, eye_color);
            fb_stroke_line(x + size, y, x, y + size, 5, eye_color);
            fb_stroke_line(x, y + size, x + size, y + size, 5, eye_color);
        }
    }

    if (p->accent_flags & BUNO_ACCENT_SWEAT) {
        int x = 198;
        int y = 62;
        fb_fill_circle(x, y, 8, tear);
        fb_fill_circle(x - 2, y - 2, 2, rgb565_be(230, 250, 255));
        fb_stroke_line(x, y - 8, x + 3, y - 16, 6, tear);
    }

    if (p->accent_flags & BUNO_ACCENT_SPARKLE) {
        const int pts[3][2] = {{38, 54}, {202, 48}, {192, 136}};
        for (int i = 0; i < 3; ++i) {
            int x = pts[i][0];
            int y = pts[i][1];
            int r = (i == 0) ? 8 : 6;
            fb_fill_round_rect(x - r, y - 2, r * 2, 4, 2, yellow);
            fb_fill_round_rect(x - 2, y - r, 4, r * 2, 2, yellow);
        }
    }

    if (p->accent_flags & BUNO_ACCENT_ANGER) {
        int x = 192;
        int y = 48;
        fb_stroke_line(x - 10, y - 4, x + 8, y + 4, 6, red);
        fb_stroke_line(x - 8, y + 8, x + 8, y - 8, 6, red);
    }

    if (p->accent_flags & BUNO_ACCENT_QUESTION) {
        int x = 190;
        int y = 46;
        fb_stroke_bezier(x - 7, y, x, y - 10, x + 7, y, 6, eye_color);
        fb_stroke_line(x + 5, y + 2, x + 1, y + 10, 6, eye_color);
        fb_fill_circle(x + 1, y + 19, 4, eye_color);
    }

    if (p->accent_flags & BUNO_ACCENT_ALERT) {
        int x = 196;
        int y = 42;
        fb_fill_round_rect(x - 3, y, 6, 20, 3, rgb565_be(255, 190, 60));
        fb_fill_circle(x, y + 28, 4, rgb565_be(255, 190, 60));
    }

    if (p->accent_flags & BUNO_ACCENT_TONGUE) {
        fb_fill_ellipse(128, MOUTH_Y + 8, 10, 8, pink);
    }

    if (p->accent_flags & BUNO_ACCENT_SPIRAL) {
        draw_spiral_icon(202, 48, 14, 5, yellow);
        fb_fill_circle(52, 48, 4, yellow);
    }

    if (p->accent_flags & BUNO_ACCENT_BATTERY_LOW) {
        int x = 178, y = 34, w = 34, h = 18;
        uint16_t frame = rgb565_be(230, 80, 70);
        uint16_t dark = rgb565_be(10, 12, 18);
        fb_fill_round_rect(x, y, w, h, 4, frame);
        fb_fill_round_rect(x + w, y + h / 2 - 4, 4, 8, 2, frame);
        fb_fill_round_rect(x + 3, y + 3, w - 6, h - 6, 2, dark);
        fb_fill_round_rect(x + 6, y + 6, 6, h - 12, 1, rgb565_be(255, 150, 50));
    }

    if (p->accent_flags & BUNO_ACCENT_BATTERY_CHARGE) {
        int x = 176, y = 34, w = 38, h = 20;
        uint16_t frame = rgb565_be(70, 225, 130);
        uint16_t dark = rgb565_be(10, 12, 18);
        fb_fill_round_rect(x, y, w, h, 4, frame);
        fb_fill_round_rect(x + w, y + h / 2 - 4, 4, 8, 2, frame);
        fb_fill_round_rect(x + 3, y + 3, w - 6, h - 6, 2, dark);
        fb_fill_round_rect(x + 6, y + 6, (w - 12) * 2 / 3, h - 12, 1, frame);
        fb_stroke_line(x + 18, y - 7, x + 13, y + 3, 4, yellow);
        fb_stroke_line(x + 13, y + 3, x + 22, y + 3, 4, yellow);
        fb_stroke_line(x + 22, y + 3, x + 17, y + 14, 4, yellow);
    }
}

void buno_display_render_expression(
    uint8_t expr_base,
    uint8_t intensity,
    uint8_t modifier,
    int8_t gaze_x,
    int8_t gaze_y,
    bool blink_closed,
    uint8_t mouth_level,
    int8_t idle_dx,
    int8_t idle_dy,
    buno_disp_link_state_t link_state
) {
    if (!s_ready) {
        return;
    }

    buno_expr_params_t p;
    if (!buno_expr_resolve_mod(expr_base, intensity, modifier, &p)) {
        buno_expr_resolve_mod(BUNO_EXPR_BASE_NEUTRAL, 2, BUNO_EXPR_MODIFIER_NONE, &p);
    }

    uint8_t er = p.eye_r;
    uint8_t eg = p.eye_g;
    uint8_t eb = p.eye_b;
    if (link_state == BUNO_DISP_LINK_LOST) {
        er = 255; eg = 175; eb = 50;
    } else if (link_state == BUNO_DISP_LINK_PROTO_MISMATCH) {
        er = 255; eg = 70; eb = 70;
    }

    const uint16_t bg = rgb565_be(10, 12, 18);
    const uint16_t eye_color = rgb565_be(er, eg, eb);
    const uint16_t highlight = rgb565_be(
        (uint8_t)((er * 3 + 255) / 4),
        (uint8_t)((eg * 3 + 255) / 4),
        (uint8_t)((eb * 3 + 255) / 4));
    const uint16_t inner = rgb565_be(26, 10, 20);
    const uint16_t tongue = rgb565_be(255, 120, 150);

    fb_fill(bg);

    int gx = gaze_x;
    int gy = gaze_y;
    if (gx < -10) gx = -10;
    if (gx > 10) gx = 10;
    if (gy < -10) gy = -10;
    if (gy > 10) gy = 10;
    int shift_x = gx + (gx >= 0 ? gx / 5 : -((-gx) / 5)) + idle_dx;
    int shift_y = (gy * 3) / 5 + idle_dy;

    int left_x = FACE_CX - EYE_DX + shift_x;
    int right_x = FACE_CX + EYE_DX + shift_x;
    int eye_y = EYE_Y + shift_y;

    draw_accents(&p, shift_x, shift_y, eye_color);
    draw_brows(left_x, right_x, eye_y, &p, eye_color);
    draw_eye(left_x, eye_y, -1, &p, eye_color, highlight, blink_closed);
    draw_eye(right_x, eye_y, 1, &p, eye_color, highlight, blink_closed);
    draw_mouth(&p, FACE_CX + shift_x / 2, MOUTH_Y + shift_y / 2,
               modifier == BUNO_EXPR_MODIFIER_TALKING, mouth_level,
               eye_color, inner, tongue);

    /* Link indicator bar at bottom: green=OK, yellow=waiting, orange=lost, red=mismatch */
    uint16_t status_color = rgb565_be(240, 200, 40);
    if (link_state == BUNO_DISP_LINK_OK) {
        status_color = rgb565_be(40, 230, 120);
    } else if (link_state == BUNO_DISP_LINK_LOST) {
        status_color = rgb565_be(255, 110, 40);
    } else if (link_state == BUNO_DISP_LINK_PROTO_MISMATCH) {
        status_color = rgb565_be(255, 45, 45);
    }
    fb_fill_round_rect(FACE_CX - 32, STATUS_Y, 64, 6, 3, status_color);

    fb_flush();
}
