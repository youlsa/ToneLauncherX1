/*
 Materials of the amplifier look: knobs, metal panels, leather and speaker cloth
*/

#include "sdkconfig.h"


#include <math.h>
#include <string.h>
#include "esp_log.h"
#include "lvgl.h"
#include "display_skin.h"
#include "display_skin_list.h"
#include "display_widgets.h"
#include "images/ui_images.h"

// scaling a large picture while it moves is too slow, so all steps are made at startup
#define KNOB_STEPS              6
#define KNOB_SMALLEST           109

#define METAL_LEVEL             80          // brighter than this is the cap of the knob

// a panel is a strip that is repeated sideways. One for the front and one for the whole screen, per finish
#define STRIP_COUNT             (2 * FINISH_COUNT)
#define STRIP_WIDTH             48
#define DIM_PERCENT             32
#define GRADIENT_PART           3           // of the way from the upper to the lower color

static const char* TAG = "app_skin";

typedef struct
{
    lv_img_dsc_t image;
    tFinish finish;
    bool is_dim;
} tStrip;

typedef struct
{
    uint32_t top;
    uint32_t bottom;
} tPaint;

// dark enough for small light text, at least 5.5 : 1
static const tPaint Paints[FINISH_COUNT] =
{
    [FINISH_AMP] = {0xD2AB5A, 0xA47C38},
    [FINISH_GATE] = {0x3F6546, 0x28432E},
    [FINISH_COMP] = {0x335A7F, 0x213B54},
    [FINISH_EQ] = {0x555F6A, 0x373D45},
    [FINISH_MOD] = {0x634078, 0x40294E},
    [FINISH_DELAY] = {0x904F21, 0x603516},
    [FINISH_REVERB] = {0x26696D, 0x184548},
    [FINISH_GLOBAL] = {0x424244, 0x2A2A2C},
};

static lv_img_dsc_t knob_images[KNOB_TYPE_COUNT][KNOB_STEPS];

uint32_t display_skin_get_color(tFinish finish)
{
    return Paints[finish].top;
}

// The display has 5 bits for red and blue. A pattern between the steps hides the bands in dark gradients,
// and using the same steps for green keeps grey from turning greenish
static uint8_t dither(uint8_t level, uint32_t x, uint32_t y)
{
    static const uint8_t pattern[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    uint32_t step = (level * 31 * 16 / 255 + pattern[y % 4][x % 4]) / 16;

    return LV_MIN(step, 31) * 255 / 31;
}

// average of the source pixels that a target pixel covers
static uint8_t get_level(uint32_t x, uint32_t y, uint32_t size)
{
    uint32_t left = x * UI_KNOB_LEVELS_SIZE / size;
    uint32_t top = y * UI_KNOB_LEVELS_SIZE / size;
    uint32_t right = LV_MAX(left + 1, (x + 1) * UI_KNOB_LEVELS_SIZE / size);
    uint32_t bottom = LV_MAX(top + 1, (y + 1) * UI_KNOB_LEVELS_SIZE / size);
    uint32_t sum = 0;

    for (uint32_t row = top; row < bottom; row++)
    {
        for (uint32_t column = left; column < right; column++)
        {
            sum += ui_knob_levels[row * UI_KNOB_LEVELS_SIZE + column];
        }
    }
    return sum / ((bottom - top) * (right - left));
}

// the body is black for all types, only the cap differs
static lv_color_t get_knob_color(tKnobType type, uint8_t level, uint32_t x, uint32_t y)
{
    if (level <= METAL_LEVEL)
    {
        level = dither(level, x, y);
        return lv_color_make(level, level, level);
    }

    if (type == KNOB_GOLD)
    {
        return lv_color_make(dither(level, x, y), dither(level * 81 / 100, x, y), dither(level * 45 / 100, x, y));
    }

    level = dither(38 + (level - METAL_LEVEL) / 4, x, y);
    return lv_color_make(level, level, level);
}

static bool make_knob(lv_img_dsc_t* image, tKnobType type, uint32_t size)
{
    uint32_t data_size = size * size * sizeof(lv_color_t);
    lv_color_t* pixel = lv_mem_alloc(data_size);

    if (pixel == NULL)
    {
        return false;
    }

    image->header.cf = LV_IMG_CF_TRUE_COLOR;
    image->header.w = size;
    image->header.h = size;
    image->data_size = data_size;
    image->data = (const uint8_t*)pixel;

    for (uint32_t y = 0; y < size; y++)
    {
        for (uint32_t x = 0; x < size; x++)
        {
            *pixel++ = get_knob_color(type, get_level(x, y, size), x, y);
        }
    }
    return true;
}

void display_skin_init(void)
{
    for (uint32_t step = 0; step < KNOB_STEPS; step++)
    {
        // odd sizes have a pixel in the center
        uint32_t size = KNOB_SMALLEST + (UI_KNOB_LEVELS_SIZE - KNOB_SMALLEST) * step / (KNOB_STEPS - 1);

        for (uint32_t type = 0; type < KNOB_TYPE_COUNT; type++)
        {
            if (!make_knob(&knob_images[type][step], type, size | 1))
            {
                ESP_LOGE(TAG, "No memory for knob size %d", (int)size);
            }
        }
    }
}

const lv_img_dsc_t* display_skin_get_knob(tKnobType type, lv_coord_t size)
{
    for (int32_t step = KNOB_STEPS - 1; step >= 0; step--)
    {
        const lv_img_dsc_t* image = &knob_images[type][step];

        if ((image->data != NULL) && (image->header.w <= size))
        {
            return image;
        }
    }
    return NULL;
}

// brushed metal: every row is a little lighter or darker
static int32_t get_brush(tFinish finish, lv_coord_t y)
{
    return (finish == FINISH_AMP) ? 100 + (int32_t)((y * 7919u + (y / 3) * 104729u) % 9) - 4 : 100;
}

// powder coat: fine grain
static int32_t get_grain(tFinish finish, uint32_t x, uint32_t y)
{
    uint32_t hash = (x * 374761393u + y * 668265263u) ^ 0x5BD1E995u;

    hash = (hash ^ (hash >> 13)) * 1274126177u;
    return (finish == FINISH_AMP) ? 0 : (int32_t)((hash >> 16) % 13) - 6;
}

static uint8_t mix(uint32_t top, uint32_t bottom, uint32_t shift, int32_t percent, int32_t y, int32_t height)
{
    int32_t from = (top >> shift) & 0xFF;
    int32_t to = (bottom >> shift) & 0xFF;

    from = from * percent / 100;
    to = to * percent / 100;
    // only a hint of light from above
    return LV_CLAMP(0, from + (to - from) * y / (height * GRADIENT_PART), 255);
}

static bool make_strip(tStrip* strip, tFinish finish, bool is_dim, lv_coord_t height)
{
    const tPaint* paint = &Paints[finish];
    uint32_t data_size = STRIP_WIDTH * height * sizeof(lv_color_t);
    lv_color_t* pixel = lv_mem_alloc(data_size);

    if ((pixel == NULL) && display_skin_list_release())
    {
        pixel = lv_mem_alloc(data_size);
    }
    if (pixel == NULL)
    {
        return false;
    }

    strip->finish = finish;
    strip->is_dim = is_dim;
    strip->image.header.cf = LV_IMG_CF_TRUE_COLOR;
    strip->image.header.w = STRIP_WIDTH;
    strip->image.header.h = height;
    strip->image.data_size = data_size;
    strip->image.data = (const uint8_t*)pixel;

    for (lv_coord_t y = 0; y < height; y++)
    {
        for (lv_coord_t x = 0; x < STRIP_WIDTH; x++)
        {
            int32_t percent = (is_dim ? DIM_PERCENT : 100) * (get_brush(finish, y) + get_grain(finish, x, y)) / 100;
            uint8_t red = mix(paint->top, paint->bottom, 16, percent, y, height);
            uint8_t green = mix(paint->top, paint->bottom, 8, percent, y, height);
            uint8_t blue = mix(paint->top, paint->bottom, 0, percent, y, height);
            *pixel++ = lv_color_make(dither(red, x, y), dither(green, x, y), dither(blue, x, y));
        }
    }
    return true;
}

void display_skin_panel(lv_obj_t* obj, tFinish finish, bool is_dim, lv_coord_t height)
{
    static tStrip strips[STRIP_COUNT];

    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(obj, lv_color_hex(is_dim ? COLOR_DARK_PANEL : Paints[finish].bottom), LV_PART_MAIN);

    for (uint32_t index = 0; index < STRIP_COUNT; index++)
    {
        tStrip* strip = &strips[index];
        bool is_match = (strip->image.data != NULL) && (strip->finish == finish) && (strip->is_dim == is_dim)
            && (strip->image.header.h == height);

        if (is_match || ((strip->image.data == NULL) && make_strip(strip, finish, is_dim, height)))
        {
            display_skin_tile(obj, &strip->image);
            return;
        }
    }
    ESP_LOGE(TAG, "No panel strip of height %d, using a plain color", (int)height);
}

void display_skin_tile(lv_obj_t* obj, const lv_img_dsc_t* image)
{
    lv_obj_set_style_bg_img_src(obj, image, LV_PART_MAIN);
    lv_obj_set_style_bg_img_tiled(obj, true, LV_PART_MAIN);
}
