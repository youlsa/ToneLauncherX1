/*
 Amplifier style knob with a scale around it. Everything scales with the size of the object, so that it can be animated
*/

#include "sdkconfig.h"


#include <math.h>
#include <stdio.h>
#include <string.h>
#include "lvgl.h"
#include "display_dial.h"
#include "display_skin.h"
#include "display_widgets.h"

#define SWEEP_START_DEGREES     135         // LVGL angles: 0 is right, clockwise
#define DEGREES_TO_RADIANS      0.0174533f
#define SCALE_STEPS             10
#define LARGE_TEXT_LENGTH       5
#define COLOR_ON_METAL          0x161616
#define COLOR_FALLBACK          0x1B1B1D

// sizes at the natural width of the object
#define NATURAL_WIDTH           166.0f
#define BODY_RADIUS             54.5f
#define POINTER_INNER           37.0f
#define POINTER_INNER_LONG      16.0f
#define POINTER_OUTER           51.0f
#define POINTER_WIDTH           3.6f
#define POINTER_WIDTH_MIN       3
#define TICK_WIDTH              1.6f
#define TICK_WIDTH_MIN          2
#define TICK_INNER              58.0f
#define TICK_OUTER              61.0f
#define NUMBER_RADIUS           71.0f
#define SHORT_NUMBER_LENGTH     2
#define LONG_NUMBER_SHIFT       4.0f
#define LONG_NUMBER_SHIFT_MAX   12.0f
#define SHADOW_X                2.0f
#define SHADOW_Y                4.0f

typedef struct
{
    lv_draw_ctx_t* draw;
    lv_point_t center;
    float scale;
} tDialDrawing;

static lv_point_t get_point(const tDialDrawing* drawing, float degrees, float radius)
{
    float distance = radius * drawing->scale;
    lv_point_t point = {drawing->center.x + (lv_coord_t)lroundf(cosf(degrees * DEGREES_TO_RADIANS) * distance),
        drawing->center.y + (lv_coord_t)lroundf(sinf(degrees * DEGREES_TO_RADIANS) * distance)};

    return point;
}

static tDialDrawing get_drawing(const lv_obj_t* obj, lv_draw_ctx_t* draw)
{
    const tDial* dial = lv_obj_get_user_data((lv_obj_t*)obj);
    tDialDrawing drawing = {draw, {(obj->coords.x1 + obj->coords.x2) / 2, (obj->coords.y1 + obj->coords.y2) / 2},
        lv_obj_get_width(obj) / NATURAL_WIDTH};

    // the knob exists in steps only: fit the rest to it, so that nothing moves against each other
    const lv_img_dsc_t* image = display_skin_get_knob(dial->type, lroundf(2 * BODY_RADIUS * drawing.scale));
    if (image != NULL)
    {
        drawing.scale = image->header.w / (2 * BODY_RADIUS);
    }
    return drawing;
}

static float get_position(const tDial* dial, int32_t value)
{
    if (dial->max <= dial->min)
    {
        return 0.0f;
    }

    float position = (float)(value - dial->min) / (float)(dial->max - dial->min);
    return LV_CLAMP(0.0f, position, 1.0f);
}

static float get_step_degrees(int step)
{
    return SWEEP_START_DEGREES + (float)DIAL_SWEEP_DEGREES * step / SCALE_STEPS;
}

static bool is_step_lit(const tDial* dial, float position, int step)
{
    return (dial->text[0] != 0) && (position * SCALE_STEPS >= step - 0.01f);
}

static float get_pointer_inner(const tDial* dial)
{
    // a black knob has a line across its cap, unless there is text
    return ((dial->type == KNOB_BLACK) && (dial->text[0] == 0)) ? POINTER_INNER_LONG : POINTER_INNER;
}

static lv_coord_t get_line_width(const tDialDrawing* drawing, float width, int32_t smallest)
{
    return LV_MAX(smallest, lroundf(width * drawing->scale));
}

static const lv_font_t* get_number_font(float scale)
{
    if (scale < 1.4f)
    {
        return &ui_font_16;
    }
    return (scale < 2.2f) ? &ui_font_korean_20 : &ui_font_30;
}

static lv_area_t get_text_area(lv_point_t middle, const lv_font_t* font)
{
    lv_coord_t half_width = font->line_height * 2;

    return (lv_area_t){middle.x - half_width, middle.y - font->line_height / 2, middle.x + half_width, middle.y + font->line_height / 2};
}

static lv_area_t get_line_area(const tDialDrawing* drawing, float degrees, float inner, float outer, lv_coord_t width)
{
    lv_point_t from = get_point(drawing, degrees, inner);
    lv_point_t to = get_point(drawing, degrees, outer);

    return (lv_area_t){LV_MIN(from.x, to.x) - width, LV_MIN(from.y, to.y) - width, LV_MAX(from.x, to.x) + width, LV_MAX(from.y, to.y) + width};
}

// covers the tick and its number
static lv_area_t get_step_area(const tDialDrawing* drawing, int step)
{
    float degrees = get_step_degrees(step);
    lv_area_t tick = get_line_area(drawing, degrees, TICK_INNER, TICK_OUTER, get_line_width(drawing, TICK_WIDTH, TICK_WIDTH_MIN));
    lv_area_t area = get_text_area(get_point(drawing, degrees, NUMBER_RADIUS), get_number_font(drawing->scale));

    area.x1 -= LONG_NUMBER_SHIFT_MAX * drawing->scale;
    area.x2 += LONG_NUMBER_SHIFT_MAX * drawing->scale;
    _lv_area_join(&area, &area, &tick);
    return area;
}

static void draw_circle(const tDialDrawing* drawing, float x, float y, uint32_t color, lv_opa_t opacity)
{
    lv_draw_rect_dsc_t rect;
    lv_coord_t radius = BODY_RADIUS * drawing->scale;
    lv_coord_t center_x = drawing->center.x + x * drawing->scale;
    lv_coord_t center_y = drawing->center.y + y * drawing->scale;
    lv_area_t area = {center_x - radius, center_y - radius, center_x + radius, center_y + radius};

    lv_draw_rect_dsc_init(&rect);
    rect.radius = LV_RADIUS_CIRCLE;
    rect.bg_color = lv_color_hex(color);
    rect.bg_opa = opacity;
    lv_draw_rect(drawing->draw, &rect, &area);
}

static void draw_line(const tDialDrawing* drawing, float degrees, float inner, float outer, uint32_t color, lv_coord_t width)
{
    lv_draw_line_dsc_t line;
    lv_point_t from = get_point(drawing, degrees, inner);
    lv_point_t to = get_point(drawing, degrees, outer);

    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(color);
    line.width = width;
    lv_draw_line(drawing->draw, &line, &from, &to);
}

static void draw_text(const tDialDrawing* drawing, lv_point_t middle, const char* text, const lv_font_t* font, uint32_t color)
{
    lv_draw_label_dsc_t label;
    lv_area_t area = get_text_area(middle, font);

    lv_draw_label_dsc_init(&label);
    label.font = font;
    label.color = lv_color_hex(color);
    label.align = LV_TEXT_ALIGN_CENTER;
    lv_draw_label(drawing->draw, &label, &area, text, NULL);
}

static void draw_scale(const tDialDrawing* drawing, const tDial* dial, float position)
{
    // a scale of 0 to 10 has all numbers, others only the ends
    bool is_zero_to_ten = (dial->min == 0) && (dial->max == SCALE_STEPS * dial->divider);
    char text[16];

    for (int step = 0; step <= SCALE_STEPS; step++)
    {
        // the screen is drawn in strips of a few lines, and most steps are in another one
        lv_area_t area = get_step_area(drawing, step);
        if (!_lv_area_is_on(&area, drawing->draw->clip_area))
        {
            continue;
        }

        float degrees = get_step_degrees(step);
        uint32_t color = is_step_lit(dial, position, step) ? COLOR_ACCENT : dial->scale_color;

        draw_line(drawing, degrees, TICK_INNER, TICK_OUTER, color, get_line_width(drawing, TICK_WIDTH, TICK_WIDTH_MIN));
        if (is_zero_to_ten || (step == 0) || (step == SCALE_STEPS))
        {
            float number = dial->min + (float)(dial->max - dial->min) * step / SCALE_STEPS;
            snprintf(text, sizeof(text), "%g", number / dial->divider);
            lv_point_t middle = get_point(drawing, degrees, NUMBER_RADIUS);

            // long numbers at the ends move away from the knob
            int32_t extra = LV_MAX(0, (int32_t)strlen(text) - SHORT_NUMBER_LENGTH);
            lv_coord_t shift = lroundf(extra * LONG_NUMBER_SHIFT * drawing->scale);
            middle.x += (step == 0) ? -shift : shift;
            draw_text(drawing, middle, text, get_number_font(drawing->scale), color);
        }
    }
}

static void draw_body(tDialDrawing* drawing, tKnobType type)
{
    const lv_img_dsc_t* image = display_skin_get_knob(type, lroundf(2 * BODY_RADIUS * drawing->scale));

    if (image == NULL)
    {
        draw_circle(drawing, 0, 0, COLOR_FALLBACK, LV_OPA_COVER);
        return;
    }

    lv_draw_img_dsc_t picture;
    lv_coord_t half = image->header.w / 2;
    lv_area_t area = {drawing->center.x - half, drawing->center.y - half, drawing->center.x + half, drawing->center.y + half};

    draw_circle(drawing, SHADOW_X, SHADOW_Y, 0x000000, LV_OPA_50);
    lv_draw_img_dsc_init(&picture);

    lv_draw_mask_radius_param_t circle;
    lv_draw_mask_radius_init(&circle, &area, LV_RADIUS_CIRCLE, false);
    int16_t mask = lv_draw_mask_add(&circle, NULL);
    lv_draw_img(drawing->draw, &picture, &area, image);
    lv_draw_mask_free_param(&circle);
    lv_draw_mask_remove_id(mask);
}

static void draw_event(lv_event_t* e)
{
    lv_obj_t* obj = lv_event_get_target(e);
    const tDial* dial = lv_obj_get_user_data(obj);
    tDialDrawing drawing = get_drawing(obj, lv_event_get_draw_ctx(e));
    float position = get_position(dial, dial->value);

    draw_scale(&drawing, dial, position);
    draw_body(&drawing, dial->type);
    draw_line(&drawing, SWEEP_START_DEGREES + position * DIAL_SWEEP_DEGREES, get_pointer_inner(dial), POINTER_OUTER, COLOR_TEXT,
        get_line_width(&drawing, POINTER_WIDTH, POINTER_WIDTH_MIN));

    if (dial->text[0] != 0)
    {
        bool is_long = strlen(dial->text) > LARGE_TEXT_LENGTH;
        draw_text(&drawing, drawing.center, dial->text, is_long ? &ui_font_34 : &ui_font_48,
            (dial->type == KNOB_BLACK) ? COLOR_TEXT : COLOR_ON_METAL);
    }
}

lv_obj_t* display_dial_create(lv_obj_t* parent, tDial* dial)
{
    lv_obj_t* obj = lv_obj_create(parent);

    lv_obj_remove_style_all(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_user_data(obj, dial);
    lv_obj_add_event_cb(obj, draw_event, LV_EVENT_DRAW_MAIN, NULL);

    return obj;
}

// Only what looks different: the pointer, the text on the cap, and the part of the scale that is lit now or not anymore
static void redraw_change(lv_obj_t* obj, float old_position, float position)
{
    const tDial* dial = lv_obj_get_user_data(obj);
    tDialDrawing drawing = get_drawing(obj, NULL);
    lv_coord_t width = get_line_width(&drawing, POINTER_WIDTH, POINTER_WIDTH_MIN);
    float degrees[] = {SWEEP_START_DEGREES + old_position * DIAL_SWEEP_DEGREES, SWEEP_START_DEGREES + position * DIAL_SWEEP_DEGREES};

    for (int index = 0; index < 2; index++)
    {
        lv_area_t pointer = get_line_area(&drawing, degrees[index], get_pointer_inner(dial), POINTER_OUTER, width);
        lv_obj_invalidate_area(obj, &pointer);
    }

    if (dial->text[0] == 0)
    {
        return;
    }

    lv_area_t text = get_text_area(drawing.center, &ui_font_48);
    lv_obj_invalidate_area(obj, &text);

    for (int step = 0; step <= SCALE_STEPS; step++)
    {
        if (is_step_lit(dial, old_position, step) != is_step_lit(dial, position, step))
        {
            lv_area_t area = get_step_area(&drawing, step);
            lv_obj_invalidate_area(obj, &area);
        }
    }
}

void display_dial_set(lv_obj_t* obj, int32_t min, int32_t max, int32_t value)
{
    tDial* dial = lv_obj_get_user_data(obj);

    if ((dial->min != min) || (dial->max != max))
    {
        dial->min = min;
        dial->max = max;
        dial->value = value;
        lv_obj_invalidate(obj);
    }
    else if (dial->value != value)
    {
        float old_position = get_position(dial, dial->value);

        dial->value = value;
        redraw_change(obj, old_position, get_position(dial, value));
    }
}
