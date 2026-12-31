/*
 Copyright (C) 2025  Greg Smith

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

*/
// Panel register sequence from Builty/TonexOneController, platform_jc3248w.c.
// Modified for Tone Launcher X1: scale the logical 800x480 UI during rotation.
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"
#include "esp_lcd_axs15231b.h"
#include "esp_heap_caps.h"
#include "display.h"
#include "display_knob_zoom.h"
#include "display_widgets.h"
#include "fonts/ui_fonts.h"
#include "control.h"
#include "platform_common.h"
#include "platform_lcd.h"

#if CONFIG_BOARD_WS349
#include "main.h"
enum { LCD_CLK = 10, LCD_D0 = 11, LCD_D1 = 12, LCD_D2 = 13, LCD_D3 = 14, LCD_CS = 9 };
// V1 routes the TCA9554 interrupt (10k pull-up) to IO42, V2 to IO8.
// The other pin feeds LCD_BL through a resistor. Sample with weak pull-downs
// before driving either pin. Reading the input register clears a pending IRQ.
static gpio_num_t ws349_backlight(i2c_master_dev_handle_t io)
{
    const gpio_config_t inputs = {
        .pin_bit_mask = (1ULL << GPIO_NUM_8) | (1ULL << GPIO_NUM_42),
        .mode = GPIO_MODE_INPUT, .pull_down_en = GPIO_PULLDOWN_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&inputs));
    vTaskDelay(pdMS_TO_TICKS(30));
    uint8_t reg = 0, pins;
    for (int i = 0; i < 10; i++)
    {
        ESP_ERROR_CHECK(i2c_master_transmit_receive(io, &reg, 1, &pins, 1, 100));
        vTaskDelay(pdMS_TO_TICKS(10));
        int int8 = gpio_get_level(GPIO_NUM_8);
        int int42 = gpio_get_level(GPIO_NUM_42);
        if (int8 != int42)
        {
            ESP_ERROR_CHECK(gpio_set_pull_mode(GPIO_NUM_8, GPIO_FLOATING));
            ESP_ERROR_CHECK(gpio_set_pull_mode(GPIO_NUM_42, GPIO_FLOATING));
            return int8 ? GPIO_NUM_42 : GPIO_NUM_8;
        }
    }
    return GPIO_NUM_NC;
}

// Touch uses a separate bus. Keep the power latch and audio pins untouched.
static void reset_ws349_panel(void)
{
    enum { BL_EN = 1 << 1, RESET = 1 << 5 };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_master_get_bus_handle(I2C_MASTER_NUM_2, &bus));
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x20, .scl_speed_hz = 300000,
    };
    i2c_master_dev_handle_t io;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &cfg, &io));
    uint8_t out[] = {1, 0}, dir[] = {3, 0};
    ESP_ERROR_CHECK(i2c_master_transmit_receive(io, out, 1, out + 1, 1, 100));
    ESP_ERROR_CHECK(i2c_master_transmit_receive(io, dir, 1, dir + 1, 1, 100));
    gpio_num_t bl = ws349_backlight(io);
    ESP_ERROR_CHECK(bl == GPIO_NUM_NC ? ESP_ERR_NOT_FOUND : ESP_OK);
    const bool v1 = bl == GPIO_NUM_8;
    // BL_EN enables the converter. LCD_BL is inverted: 0% duty gives full brightness.
    ESP_ERROR_CHECK(gpio_set_level(bl, 0));
    ESP_ERROR_CHECK(gpio_set_direction(bl, GPIO_MODE_OUTPUT));
    out[1] |= BL_EN;
    dir[1] &= ~BL_EN;
    if (v1)
    {
        ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_21, 1));
        ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_21, GPIO_MODE_OUTPUT));
    }
    else
    {
        out[1] |= RESET;
        dir[1] &= ~RESET;
    }
    ESP_ERROR_CHECK(i2c_master_transmit(io, out, sizeof(out), 100));
    ESP_ERROR_CHECK(i2c_master_transmit(io, dir, sizeof(dir), 100));
    vTaskDelay(pdMS_TO_TICKS(30));
    for (int level = 0; level <= 1; level++)
    {
        if (v1)
            ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_21, level));
        else
        {
            out[1] = (out[1] & ~RESET) | (level ? RESET : 0);
            ESP_ERROR_CHECK(i2c_master_transmit(io, out, sizeof(out), 100));
        }
        vTaskDelay(pdMS_TO_TICKS(level ? 30 : 250));
    }
    ESP_ERROR_CHECK(i2c_master_bus_rm_device(io));
}
#elif CONFIG_BOARD_WS35B
// Waveshare ESP32-S3-Touch-LCD-3.5B, ESP-IDF demo 05_lvgl_example.
// The AXS15231B register sequence matches the JC3248W535 panel.
enum { LCD_CLK = 5, LCD_D0 = 1, LCD_D1 = 2, LCD_D2 = 3, LCD_D3 = 4, LCD_CS = 12 };
#define LCD_BACKLIGHT GPIO_NUM_6

static void reset_ws35b_panel(i2c_master_bus_handle_t bus)
{
    // TCA9554 P1 drives LCD_RST. Preserve the other peripheral pins.
    enum { OUTPUT = 1, CONFIG = 3, RESET_BIT = 1 << 1 };
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x20, .scl_speed_hz = 400000,
    };
    i2c_master_dev_handle_t io;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &cfg, &io));
    uint8_t output[] = {OUTPUT, 0};
    uint8_t config[] = {CONFIG, 0};
    ESP_ERROR_CHECK(i2c_master_transmit_receive(io, output, 1, output + 1, 1, 100));
    ESP_ERROR_CHECK(i2c_master_transmit_receive(io, config, 1, config + 1, 1, 100));
    output[1] &= ~RESET_BIT;
    config[1] &= ~RESET_BIT;
    ESP_ERROR_CHECK(i2c_master_transmit(io, output, sizeof(output), 100));
    ESP_ERROR_CHECK(i2c_master_transmit(io, config, sizeof(config), 100));
    vTaskDelay(pdMS_TO_TICKS(100));
    output[1] |= RESET_BIT;
    ESP_ERROR_CHECK(i2c_master_transmit(io, output, sizeof(output), 100));
    vTaskDelay(pdMS_TO_TICKS(200));
    ESP_ERROR_CHECK(i2c_master_bus_rm_device(io));
}
#else
enum { LCD_CLK = 47, LCD_D0 = 21, LCD_D1 = 48, LCD_D2 = 40, LCD_D3 = 39, LCD_CS = 45 };
#define LCD_BACKLIGHT GPIO_NUM_1
#endif

enum { UI_W = 800, UI_H = 480, ROWS = 16 };
#if CONFIG_BOARD_WS349
enum { PANEL_W = 172, PANEL_H = 640 };
#else
enum { PANEL_W = 320, PANEL_H = 480 };
#endif
_Static_assert(PANEL_H % ROWS == 0, "DMA stripes must cover complete panel rows");
_Static_assert(sizeof(lv_color_t) == 2 && !LV_COLOR_16_SWAP, "Expected native RGB565");
static SemaphoreHandle_t sent;
static uint16_t *stripe;
static uint16_t *panel_cache;
static bool flipped;

static const axs15231b_lcd_init_cmd_t lcd_init_cmds[] = {
#if CONFIG_BOARD_WS349
    // This panel has its own factory settings. Only exit sleep and enable display.
    {0x11, NULL, 0, 100},
    {0x29, NULL, 0, 100},
#else
    {0xBB, (uint8_t[]){0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5A, 0xA5}, 8, 0},
    {0xA0, (uint8_t[]){0xC0, 0x10, 0x00, 0x02, 0x00, 0x00, 0x04, 0x3F, 0x20, 0x05, 0x3F, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00}, 17, 0},
    {0xA2, (uint8_t[]){0x30, 0x3C, 0x24, 0x14, 0xD0, 0x20, 0xFF, 0xE0, 0x40, 0x19, 0x80, 0x80, 0x80, 0x20, 0xf9, 0x10, 0x02, 0xff, 0xff, 0xF0, 0x90, 0x01, 0x32, 0xA0, 0x91, 0xE0, 0x20, 0x7F, 0xFF, 0x00, 0x5A}, 31, 0},
    {0xD0, (uint8_t[]){0xE0, 0x40, 0x51, 0x24, 0x08, 0x05, 0x10, 0x01, 0x20, 0x15, 0x42, 0xC2, 0x22, 0x22, 0xAA, 0x03, 0x10, 0x12, 0x60, 0x14, 0x1E, 0x51, 0x15, 0x00, 0x8A, 0x20, 0x00, 0x03, 0x3A, 0x12}, 30, 0},
    {0xA3, (uint8_t[]){0xA0, 0x06, 0xAa, 0x00, 0x08, 0x02, 0x0A, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x55, 0x55}, 22, 0},
    {0xC1, (uint8_t[]){0x31, 0x04, 0x02, 0x02, 0x71, 0x05, 0x24, 0x55, 0x02, 0x00, 0x41, 0x00, 0x53, 0xFF, 0xFF, 0xFF, 0x4F, 0x52, 0x00, 0x4F, 0x52, 0x00, 0x45, 0x3B, 0x0B, 0x02, 0x0d, 0x00, 0xFF, 0x40}, 30, 0},
    {0xC3, (uint8_t[]){0x00, 0x00, 0x00, 0x50, 0x03, 0x00, 0x00, 0x00, 0x01, 0x80, 0x01}, 11, 0},
    {0xC4, (uint8_t[]){0x00, 0x24, 0x33, 0x80, 0x00, 0xea, 0x64, 0x32, 0xC8, 0x64, 0xC8, 0x32, 0x90, 0x90, 0x11, 0x06, 0xDC, 0xFA, 0x00, 0x00, 0x80, 0xFE, 0x10, 0x10, 0x00, 0x0A, 0x0A, 0x44, 0x50}, 29, 0},
    {0xC5, (uint8_t[]){0x18, 0x00, 0x00, 0x03, 0xFE, 0x3A, 0x4A, 0x20, 0x30, 0x10, 0x88, 0xDE, 0x0D, 0x08, 0x0F, 0x0F, 0x01, 0x3A, 0x4A, 0x20, 0x10, 0x10, 0x00}, 23, 0},
    {0xC6, (uint8_t[]){0x05, 0x0A, 0x05, 0x0A, 0x00, 0xE0, 0x2E, 0x0B, 0x12, 0x22, 0x12, 0x22, 0x01, 0x03, 0x00, 0x3F, 0x6A, 0x18, 0xC8, 0x22}, 20, 0},
    {0xC7, (uint8_t[]){0x50, 0x32, 0x28, 0x00, 0xa2, 0x80, 0x8f, 0x00, 0x80, 0xff, 0x07, 0x11, 0x9c, 0x67, 0xff, 0x24, 0x0c, 0x0d, 0x0e, 0x0f}, 20, 0},
    {0xC9, (uint8_t[]){0x33, 0x44, 0x44, 0x01}, 4, 0},
    {0xCF, (uint8_t[]){0x2C, 0x1E, 0x88, 0x58, 0x13, 0x18, 0x56, 0x18, 0x1E, 0x68, 0x88, 0x00, 0x65, 0x09, 0x22, 0xC4, 0x0C, 0x77, 0x22, 0x44, 0xAA, 0x55, 0x08, 0x08, 0x12, 0xA0, 0x08}, 27, 0},
    {0xD5, (uint8_t[]){0x40, 0x8E, 0x8D, 0x01, 0x35, 0x04, 0x92, 0x74, 0x04, 0x92, 0x74, 0x04, 0x08, 0x6A, 0x04, 0x46, 0x03, 0x03, 0x03, 0x03, 0x82, 0x01, 0x03, 0x00, 0xE0, 0x51, 0xA1, 0x00, 0x00, 0x00}, 30, 0},
    {0xD6, (uint8_t[]){0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE, 0x93, 0x00, 0x01, 0x83, 0x07, 0x07, 0x00, 0x07, 0x07, 0x00, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x00, 0x84, 0x00, 0x20, 0x01, 0x00}, 30, 0},
    {0xD7, (uint8_t[]){0x03, 0x01, 0x0b, 0x09, 0x0f, 0x0d, 0x1E, 0x1F, 0x18, 0x1d, 0x1f, 0x19, 0x40, 0x8E, 0x04, 0x00, 0x20, 0xA0, 0x1F}, 19, 0},
    {0xD8, (uint8_t[]){0x02, 0x00, 0x0a, 0x08, 0x0e, 0x0c, 0x1E, 0x1F, 0x18, 0x1d, 0x1f, 0x19}, 12, 0},
    {0xD9, (uint8_t[]){0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F}, 12, 0},
    {0xDD, (uint8_t[]){0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F}, 12, 0},
    {0xDF, (uint8_t[]){0x44, 0x73, 0x4B, 0x69, 0x00, 0x0A, 0x02, 0x90}, 8, 0},
    {0xE0, (uint8_t[]){0x3B, 0x28, 0x10, 0x16, 0x0c, 0x06, 0x11, 0x28, 0x5c, 0x21, 0x0D, 0x35, 0x13, 0x2C, 0x33, 0x28, 0x0D}, 17, 0},
    {0xE1, (uint8_t[]){0x37, 0x28, 0x10, 0x16, 0x0b, 0x06, 0x11, 0x28, 0x5C, 0x21, 0x0D, 0x35, 0x14, 0x2C, 0x33, 0x28, 0x0F}, 17, 0},
    {0xE2, (uint8_t[]){0x3B, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x35, 0x44, 0x32, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0D}, 17, 0},
    {0xE3, (uint8_t[]){0x37, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x35, 0x44, 0x32, 0x0C, 0x14, 0x14, 0x36, 0x32, 0x2F, 0x0F}, 17, 0},
    {0xE4, (uint8_t[]){0x3B, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x39, 0x44, 0x2E, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0D}, 17, 0},
    {0xE5, (uint8_t[]){0x37, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x39, 0x44, 0x2E, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0F}, 17, 0},
    {0xA4, (uint8_t[]){0x85, 0x85, 0x95, 0x82, 0xAF, 0xAA, 0xAA, 0x80, 0x10, 0x30, 0x40, 0x40, 0x20, 0xFF, 0x60, 0x30}, 16, 0},
    {0xA4, (uint8_t[]){0x85, 0x85, 0x95, 0x85}, 4, 0},
    {0xBB, (uint8_t[]){0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, 8, 0},
    {0x13, (uint8_t[]){0x00}, 0, 0},
    {0x11, (uint8_t[]){0x00}, 0, 120},
    {0x2C, (uint8_t[]){0x00, 0x00, 0x00, 0x00}, 4, 0},
#endif
};

static bool IRAM_ATTR transfer_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *ctx)
{
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(sent, &wake);
    return wake == pdTRUE;
}

static inline int scale_x(int row) { return (2 * row + 1) * UI_W / (2 * PANEL_H); }
static inline int scale_y(int col) { return (2 * col + 1) * UI_H / (2 * PANEL_W); }

void platform_adjust_touch_coords(lv_coord_t *x, lv_coord_t *y)
{
#if CONFIG_BOARD_WS349
    // The strip reports touch in landscape, opposite the default display orientation.
    int row = LV_CLAMP(0, *x, PANEL_H - 1);
    int col = LV_CLAMP(0, *y, PANEL_W - 1);
    *x = scale_x(flipped ? row : PANEL_H - 1 - row);
    *y = scale_y(flipped ? col : PANEL_W - 1 - col);
#else
    int col = LV_CLAMP(0, *x, PANEL_W - 1);
    int row = LV_CLAMP(0, *y, PANEL_H - 1);
    *x = scale_x(flipped ? PANEL_H - 1 - row : row);
    *y = scale_y(flipped ? col : PANEL_W - 1 - col);
#endif
}

// Interpolate in RGB565 without bleeding between channels. The three lanes
// have room for the four extra bits of the combined horizontal/vertical weights.
static inline uint32_t lanes(uint32_t v)
{
    return ((v << 16) | v) & 0x07e0f81fU;
}

static inline uint32_t blend_x(const lv_color_t *src, int x, int weight)
{
    return lanes(src[x].full) * (4 - weight) + lanes(src[x + 1].full) * weight;
}


static void scale_area(const lv_area_t *area, const lv_color_t *pixels)
{
#if CONFIG_BOARD_WS349
    // Include both neighbors of each dirty edge for bilinear sampling.
    int left = LV_MAX(0, area->x1 * PANEL_H / UI_W - 1);
    int right = LV_MIN(PANEL_H, area->x2 * PANEL_H / UI_W + 2);
    int top = LV_MAX(0, area->y1 * PANEL_W / UI_H - 1);
    int bottom = LV_MIN(PANEL_W, area->y2 * PANEL_W / UI_H + 2);
#else
    // Each 5x3 source block maps to an independent 3x2 group of panel pixels.
    int left = area->x1 / 5 * 3;
    int right = (area->x2 / 5 + 1) * 3;
    int top = area->y1 / 3 * 2;
    int bottom = (area->y2 / 3 + 1) * 2;
#endif
    for (int row = left; row < right; row += ROWS)
    {
        int count = LV_MIN(ROWS, right - row);
        int xs[ROWS], weights[ROWS];
        for (int i = 0; i < count; i++)
        {
            int x = row + i;
#if CONFIG_BOARD_WS349
            int fx = (2 * x + 1) * UI_W - PANEL_H;
            xs[i] = fx / (2 * PANEL_H);
            weights[i] = (fx % (2 * PANEL_H) * 4 + PANEL_H) / (2 * PANEL_H);
#else
            xs[i] = (5 * x + 1) / 3;
            weights[i] = (((5 * x + 1) % 3) * 4 + 1) / 3;
#endif
        }
        for (int y = top; y < bottom; y++)
        {
#if CONFIG_BOARD_WS349
            int fy = (2 * y + 1) * UI_H - PANEL_W;
            int wy = (fy % (2 * PANEL_W) * 4 + PANEL_W) / (2 * PANEL_W);
            const lv_color_t *src = pixels + (fy / (2 * PANEL_W)) * UI_W;
#else
            int wy = (y & 1) ? 3 : 1;
            const lv_color_t *src = pixels + (3 * y / 2) * UI_W;
#endif
            int first = flipped ? (PANEL_H - 1 - row) * PANEL_W + y
                                : row * PANEL_W + PANEL_W - 1 - y;
            for (int i = 0; i < count; i++)
            {
                uint32_t a = blend_x(src, xs[i], weights[i]);
                uint32_t b = blend_x(src + UI_W, xs[i], weights[i]);
                uint32_t rgb = ((a * (4 - wy) + b * wy) >> 4) & 0x07e0f81fU;
                int dst = first + i * (flipped ? -PANEL_W : PANEL_W);
                panel_cache[dst] = __builtin_bswap16((uint16_t)(rgb | (rgb >> 16)));
            }
        }
    }
}

static void flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *pixels)
{
    // LVGL 8 direct mode passes the full buffer and clips drawing to clip_area.
    scale_area(drv->draw_ctx->clip_area, pixels);
    // AXS15231B still requires one complete sequential transfer per frame.
    if (lv_disp_flush_is_last(drv))
    {
        for (int row = 0; row < PANEL_H; row += ROWS)
        {
            memcpy(stripe, panel_cache + row * PANEL_W, ROWS * PANEL_W * sizeof(*stripe));
            ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(drv->user_data, 0, row, PANEL_W, row + ROWS, stripe));
            xSemaphoreTake(sent, portMAX_DELAY);
        }
    }
    lv_disp_flush_ready(drv);
}

void platform_init(i2c_master_bus_handle_t bus, SemaphoreHandle_t mutex, lv_disp_drv_t *drv)
{
    static lv_disp_draw_buf_t draw;
    static lv_indev_drv_t input;
    flipped = control_get_config_item_int(CONFIG_ITEM_SCREEN_ROTATION) == SCREEN_ROTATION_180;
    sent = xSemaphoreCreateBinary();
    stripe = heap_caps_malloc(PANEL_W * ROWS * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    lv_color_t *pixels = heap_caps_malloc(UI_W * UI_H * sizeof(*pixels), MALLOC_CAP_SPIRAM);
    panel_cache = heap_caps_calloc(PANEL_W * PANEL_H, sizeof(*panel_cache), MALLOC_CAP_SPIRAM);
    ESP_ERROR_CHECK(sent && stripe && pixels && panel_cache ? ESP_OK : ESP_ERR_NO_MEM);

#if CONFIG_BOARD_WS349
    reset_ws349_panel();
#elif CONFIG_BOARD_WS35B
    reset_ws35b_panel(bus);
#endif
    spi_bus_config_t spi = AXS15231B_PANEL_BUS_QSPI_CONFIG(LCD_CLK, LCD_D0, LCD_D1, LCD_D2, LCD_D3, PANEL_W * ROWS * 2);
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &spi, SPI_DMA_CH_AUTO));
    esp_lcd_panel_io_spi_config_t io_cfg = AXS15231B_PANEL_IO_QSPI_CONFIG(LCD_CS, transfer_done, NULL);
#if CONFIG_BOARD_WS349
    io_cfg.spi_mode = 3;
#endif
    esp_lcd_panel_io_handle_t io;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io_cfg, &io));
    static const axs15231b_vendor_config_t vendor = {
        .init_cmds = lcd_init_cmds,
        .init_cmds_size = sizeof(lcd_init_cmds) / sizeof(lcd_init_cmds[0]),
        .flags.use_qspi_interface = 1,
    };
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = -1, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16, .vendor_config = (void *)&vendor,
    };
    esp_lcd_panel_handle_t panel;
    ESP_ERROR_CHECK(esp_lcd_new_panel_axs15231b(io, &panel_cfg, &panel));
#if !CONFIG_BOARD_WS349
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
#endif
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    // AXS15231B 2.1.1 implements this argument as "off".
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, false));
#if !CONFIG_BOARD_WS349
    ESP_ERROR_CHECK(gpio_set_direction(LCD_BACKLIGHT, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(LCD_BACKLIGHT, 1));
#endif

    lv_init();
    display_knob_zoom_use_numeric();
    display_use_compact_buttons();
    lv_disp_draw_buf_init(&draw, pixels, NULL, UI_W * UI_H);
    lv_disp_drv_init(drv);
    drv->hor_res = UI_W;
    drv->ver_res = UI_H;
    drv->draw_buf = &draw;
    drv->direct_mode = 1;
    drv->flush_cb = flush;
    drv->user_data = panel;
    lv_disp_t *display = lv_disp_drv_register(drv);

    esp_lcd_panel_io_i2c_config_t touch_io = ESP_LCD_TOUCH_IO_I2C_AXS15231B_CONFIG();
    touch_io.scl_speed_hz = 400000;
    esp_lcd_touch_config_t cfg = {
#if CONFIG_BOARD_WS349
        .x_max = PANEL_H, .y_max = PANEL_W,
#else
        .x_max = PANEL_W, .y_max = PANEL_H,
#endif
        .rst_gpio_num = -1, .int_gpio_num = -1,
    };
    esp_lcd_touch_handle_t touch;
    esp_lcd_panel_io_handle_t ti;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(bus, &touch_io, &ti));
    ESP_ERROR_CHECK(esp_lcd_touch_new_i2c_axs15231b(ti, &cfg, &touch));
    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.disp = display;
    input.read_cb = display_lvgl_touch_cb;
    input.user_data = touch;
    lv_indev_drv_register(&input);
}

const lv_font_t *platform_get_toast_font(void) { return &ui_font_korean_24; }
uint16_t platform_get_toast_padding(void) { return 30; }
lv_dir_t platform_adjust_gesture(lv_dir_t gesture) { return gesture; }
// The RGB pixel clock setting is specific to the WS43B.
void platform_set_pixel_clock(uint32_t clock) { (void)clock; }
