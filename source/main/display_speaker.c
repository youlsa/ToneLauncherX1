#include "sdkconfig.h"


#include <math.h>
#include <stdlib.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "lvgl.h"
#include "display_skin_list.h"
#include "display_speaker.h"
#include "mic_perspective.h"

// radius of the parts, 1 is the edge of the cone
#define RIM_RADIUS              1.13f
#define SURROUND_RADIUS         1.0f
#define CONE_RADIUS             0.86f
#define CAP_RADIUS              0.3f
#define CONE_DEPTH              4.5f        // from the edge to the cap
#define CAP_HEIGHT              1.6f
#define BOLT_COUNT              8
#define BOLT_RADIUS             1.065f
#define BOLT_SIZE               0.032f

#define CABINET_SIDE            12.6f
#define CABINET_TOP             12.6f
#define CABINET_BOTTOM          (-13.4f)
#define CABINET_DEPTH           12.0f
#define FRAME                   0.9f        // around the front
#define PIPING                  0.25f
#define PI                      3.14159265f

#define COLOR_STEP              8           // of the 5 bit colors
#define GRID_LIGHT              150         // of 255
#define GRID_EDGE_LIGHT         235
#define GRID_PLANE_LIGHT        36
#define GRID_STEPS              4

typedef struct
{
    float level;
    float warmth;                           // 0 is grey, 1 is brown
} tShade;

static const char *TAG = "display_speaker";
static lv_img_dsc_t picture;
static uint32_t noise = 1;

static uint32_t get_noise(void)
{
    noise = noise * 1103515245u + 12345u;
    return noise >> 16;
}

static bool is_bolt(float x, float y)
{
    for (uint8_t bolt = 0; bolt < BOLT_COUNT; bolt++)
    {
        float angle = (bolt + 0.5f) * 2.0f * PI / BOLT_COUNT;

        if (hypotf(x - BOLT_RADIUS * cosf(angle), y - BOLT_RADIUS * sinf(angle)) < BOLT_SIZE)
        {
            return true;
        }
    }
    return false;
}

static tVector get_hit(tVector eye, tVector direction, float length)
{
    return (tVector){eye.x + direction.x * length, eye.y + direction.y * length, eye.z + direction.z * length};
}

static float get_leather(float level)
{
    return level + (int32_t)(get_noise() % 10);
}

// the front goes behind the frame of the cabinet
static tShade get_baffle(float x, float y)
{
    float to_edge = fminf(CABINET_SIDE - fabsf(x), fminf(CABINET_TOP - y, y - CABINET_BOTTOM));

    if (to_edge < FRAME)
    {
        return (tShade){get_leather(46.0f), 0.0f};
    }
    return (to_edge < FRAME + PIPING) ? (tShade){150.0f, 1.0f} : (tShade){18.0f, 0.0f};
}

// the light comes from the upper left
static tShade get_cone(tVector eye, tVector direction)
{
    float radius = CONE_RADIUS;
    tVector hit = {0, 0, 0};

    // the depth depends on the radius and the other way round
    for (uint8_t step = 0; step < 6; step++)
    {
        float depth = CONE_DEPTH * LV_CLAMP(0.0f, (CONE_RADIUS - radius) / (CONE_RADIUS - CAP_RADIUS), 1.0f);
        if (radius < CAP_RADIUS)
        {
            float part = radius / CAP_RADIUS;
            depth -= CAP_HEIGHT * (1.0f - part * part);
        }
        hit = get_hit(eye, direction, (-depth - eye.z) / direction.z);
        radius = (radius + sqrtf(hit.x * hit.x + hit.y * hit.y) / MIC_RANGE) / 2.0f;
    }

    float light = (hit.x - hit.y) / fmaxf(radius * MIC_RANGE, 0.1f) * 0.7071f;
    if (radius < CAP_RADIUS)
    {
        float part = radius / CAP_RADIUS;
        return (tShade){128.0f - 52.0f * light * part - 46.0f * part * part, 0.35f};
    }

    float rib = (fmodf(radius * 12.0f, 1.0f) < 0.16f) ? 14.0f : 0.0f;
    float shadow = (radius < CAP_RADIUS + 0.04f) ? -46.0f : 0.0f;
    return (tShade){92.0f + 40.0f * light + 30.0f * (radius - CAP_RADIUS) + rib + shadow, 1.6f};
}

static tShade get_front(tVector eye, tVector direction, float x, float y)
{
    x /= MIC_RANGE;
    y /= MIC_RANGE;
    float radius = sqrtf(x * x + y * y);
    float light = (y - x) / fmaxf(radius, 0.01f) * 0.7071f;

    if (radius > RIM_RADIUS)
    {
        return get_baffle(x * MIC_RANGE, y * MIC_RANGE);
    }
    if (radius > SURROUND_RADIUS)
    {
        bool is_edge = (radius > RIM_RADIUS - 0.02f) || (radius < SURROUND_RADIUS + 0.015f);
        return (tShade){is_bolt(x, y) ? 220.0f : 120.0f + (is_edge ? 50.0f : 14.0f) * light, 0.0f};
    }
    if (radius > CONE_RADIUS)
    {
        // two folds
        float fold = sinf((radius - CONE_RADIUS) / (SURROUND_RADIUS - CONE_RADIUS) * 4.0f * PI);
        return (tShade){30.0f + 20.0f * fold * light, 0.0f};
    }
    return get_cone(eye, direction);
}

// front, right side and top of the cabinet, the floor and the dark room behind it
static tShade get_shade(tVector eye, int32_t pixel_x, int32_t pixel_y)
{
    tVector direction = mic_perspective_get_direction(pixel_x, pixel_y);
    tVector front = get_hit(eye, direction, -eye.z / direction.z);
    tVector side = get_hit(eye, direction, (CABINET_SIDE - eye.x) / direction.x);
    tVector top = get_hit(eye, direction, (CABINET_TOP - eye.y) / direction.y);
    tVector floor = get_hit(eye, direction, (CABINET_BOTTOM - eye.y) / direction.y);

    if ((fabsf(front.x) <= CABINET_SIDE) && (front.y <= CABINET_TOP) && (front.y >= CABINET_BOTTOM))
    {
        return get_front(eye, direction, front.x, front.y);
    }
    if ((side.z <= 0) && (side.z >= -CABINET_DEPTH) && (side.y <= CABINET_TOP) && (side.y >= CABINET_BOTTOM))
    {
        return (tShade){get_leather(30.0f), 0.0f};
    }
    if ((top.z <= 0) && (top.z >= -CABINET_DEPTH) && (fabsf(top.x) <= CABINET_SIDE))
    {
        return (tShade){get_leather(62.0f), 0.0f};
    }

    // wooden floor, darker further away
    float distance = hypotf(floor.x, floor.z - MIC_RANGE);
    float board = fabsf(fmodf(floor.x + 200.0f, 5.0f));
    return (tShade){fmaxf(((board < 0.18f) ? 24.0f : 48.0f) - 0.55f * distance, 10.0f), 0.9f};
}

static lv_color_t get_color(tShade shade)
{
    // spreads the few steps of the colors, otherwise there are visible rings
    int32_t dither = get_noise() % COLOR_STEP;
    int32_t red = (int32_t)(shade.level * (1.0f + 0.12f * shade.warmth)) + dither;
    int32_t green = (int32_t)shade.level + dither;
    int32_t blue = (int32_t)(shade.level * (1.0f - 0.22f * shade.warmth)) + dither;

    return lv_color_make(LV_CLAMP(0, red, 255) & ~(COLOR_STEP - 1), LV_CLAMP(0, green, 255) & ~(COLOR_STEP - 1),
        LV_CLAMP(0, blue, 255) & ~(COLOR_STEP - 1));
}

static void lighten(lv_color_t* pixels, lv_coord_t width, lv_coord_t height, int32_t x, int32_t y, uint8_t light)
{
    if ((x >= 0) && (x < width) && (y >= 0) && (y < height))
    {
        lv_color_t* pixel = &pixels[y * width + x];
        *pixel = lv_color_mix(lv_color_white(), *pixel, light);
    }
}

// two pixels wide
static void add_line(lv_color_t* pixels, lv_coord_t width, lv_coord_t height, tMicPoint from, tMicPoint to, uint8_t light)
{
    int32_t steps = LV_MAX(fabsf(to.x - from.x), fabsf(to.y - from.y));

    for (int32_t step = 0; step <= steps; step++)
    {
        int32_t x = lroundf(from.x + (to.x - from.x) * step / steps);
        int32_t y = lroundf(from.y + (to.y - from.y) * step / steps);

        lighten(pixels, width, height, x, y, light);
        lighten(pixels, width, height, x, y + 1, light);
    }
}

// the plane the microphones are moved on, like glass
static bool is_on_plane(tVector eye, int32_t pixel_x, int32_t pixel_y)
{
    tVector direction = mic_perspective_get_direction(pixel_x, pixel_y);
    tVector hit = get_hit(eye, direction, -eye.y / direction.y);

    return (hit.x >= 0) && (hit.x <= MIC_RANGE) && (hit.z >= 0) && (hit.z <= mic_perspective_get_place(0, MIC_RANGE, 0).z);
}

static void add_grid(lv_color_t* pixels, lv_coord_t width, lv_coord_t height)
{
    for (uint8_t step = 0; step <= GRID_STEPS; step++)
    {
        float position = MIC_RANGE * step / GRID_STEPS;
        uint8_t light = ((step == 0) || (step == GRID_STEPS)) ? GRID_EDGE_LIGHT : GRID_LIGHT;

        add_line(pixels, width, height, mic_perspective_project(mic_perspective_get_place(position, 0, 0)), mic_perspective_project(mic_perspective_get_place(position, MIC_RANGE, 0)), light);
        add_line(pixels, width, height, mic_perspective_project(mic_perspective_get_place(0, position, 0)), mic_perspective_project(mic_perspective_get_place(MIC_RANGE, position, 0)), light);
    }
}

const lv_img_dsc_t* display_speaker_get_picture(lv_coord_t width, lv_coord_t height)
{
    if (picture.data != NULL)
    {
        return &picture;
    }

    size_t size = (size_t)width * height * sizeof(lv_color_t);
    lv_color_t* pixels = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    if ((pixels == NULL) && display_skin_list_release())
    {
        pixels = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    }
    if (pixels == NULL)
    {
        ESP_LOGE(TAG, "No memory for the speaker");
        return NULL;
    }

    tVector eye = mic_perspective_get_eye();
    for (int32_t y = 0; y < height; y++)
    {
        for (int32_t x = 0; x < width; x++)
        {
            pixels[y * width + x] = get_color(get_shade(eye, x, y));
            if (is_on_plane(eye, x, y))
            {
                lighten(pixels, width, height, x, y, GRID_PLANE_LIGHT);
            }
        }
    }
    add_grid(pixels, width, height);

    picture.header.cf = LV_IMG_CF_TRUE_COLOR;
    picture.header.w = width;
    picture.header.h = height;
    picture.data_size = size;
    picture.data = (const uint8_t*)pixels;
    return &picture;
}

bool display_speaker_release(void)
{
    if (picture.data == NULL)
    {
        return false;
    }
    lv_img_cache_invalidate_src(&picture);
    heap_caps_free((void*)picture.data);
    picture.data = NULL;
    return true;
}
