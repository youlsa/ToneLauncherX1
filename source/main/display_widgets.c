/*
 Shared parts of the runtime built screens
*/

#include "sdkconfig.h"


#include <string.h>
#include "lvgl.h"
#include "display_korean.h"
#include "display_tool.h"
#include "display_widgets.h"
#include "fonts/ui_fonts.h"

#define TITLE_MARK_WIDTH        4
#define TITLE_GAP               12
#define HEADER_HELP_WIDTH       64

lv_obj_t* display_create_label(lv_obj_t* parent, const char* text, uint32_t color)
{
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, ui_text(text));
    lv_obj_set_style_text_font(label, &ui_font_korean_24, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, lv_color_hex(color), LV_PART_MAIN);

    return label;
}

lv_obj_t* display_create_button(lv_obj_t* parent, const char* text, lv_coord_t width, lv_coord_t height, lv_event_cb_t callback)
{
    lv_obj_t* button = lv_btn_create(parent);
    lv_obj_set_size(button, width, height);
    lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_BUTTON), LV_PART_MAIN);
    lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_DARK_PANEL), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_radius(button, CORNER_RADIUS, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(button, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(button, lv_color_hex(COLOR_EDGE), LV_PART_MAIN);
    lv_obj_set_style_pad_all(button, 0, LV_PART_MAIN);
    // the content is centered, so it moves by half of it
    lv_obj_set_style_pad_top(button, 2 * PRESS_DEPTH, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);

    lv_obj_t* label = display_create_label(button, text, COLOR_TEXT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_center(label);

    return button;
}

lv_obj_t* display_create_box(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, lv_coord_t width, lv_coord_t height)
{
    lv_obj_t* box = lv_obj_create(parent);

    lv_obj_remove_style_all(box);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(box, width, height);
    lv_obj_align(box, LV_ALIGN_TOP_LEFT, x, y);
    return box;
}

void display_set_text(lv_obj_t* label, const char* text)
{
    if (strcmp(lv_label_get_text(label), text) != 0)
    {
        lv_label_set_text(label, text);
    }
}

void display_set_hidden(lv_obj_t* obj, bool is_hidden)
{
    if (is_hidden == lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN))
    {
        return;
    }
    if (is_hidden)
    {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
    else
    {
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

void display_style_sunken(lv_obj_t* obj)
{
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(obj, lv_color_hex(COLOR_DARK_PANEL), LV_PART_MAIN);
    lv_obj_set_style_radius(obj, CORNER_RADIUS, LV_PART_MAIN);
}

void display_style_title(lv_obj_t* label)
{
    lv_obj_set_style_border_width(label, TITLE_MARK_WIDTH, LV_PART_MAIN);
    lv_obj_set_style_border_side(label, LV_BORDER_SIDE_LEFT, LV_PART_MAIN);
    lv_obj_set_style_border_color(label, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    lv_obj_set_style_pad_left(label, TITLE_GAP, LV_PART_MAIN);

    // LVGL makes room for the border on all sides
    lv_obj_set_style_pad_ver(label, -TITLE_MARK_WIDTH, LV_PART_MAIN);
}

void display_style_glow(lv_obj_t* obj, bool is_lit)
{
    lv_obj_set_style_shadow_color(obj, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(obj, GLOW_OPACITY, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(obj, is_lit ? GLOW_WIDTH : 0, LV_PART_MAIN);
}

lv_obj_t* display_create_overlay(lv_obj_t* parent)
{
    lv_obj_t* overlay = lv_obj_create(parent);
    lv_obj_set_size(overlay, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(overlay, lv_color_hex(COLOR_BACKGROUND), LV_PART_MAIN);
    lv_obj_set_style_border_width(overlay, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(overlay, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(overlay, SCREEN_MARGIN, LV_PART_MAIN);
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE);

    return overlay;
}

lv_obj_t* display_create_header_button(lv_obj_t* overlay, const char* icon, const char* text, lv_coord_t right, lv_coord_t width, lv_event_cb_t callback)
{
    lv_obj_t* tool = display_create_tool(overlay, icon, text, LV_HOR_RES - right - width, width, HEADER_HEIGHT - 1, callback);

    display_tool_add_line(tool);
    return tool;
}

lv_obj_t* display_create_help_button(lv_obj_t* overlay, lv_coord_t right, lv_event_cb_t callback)
{
    return display_create_header_button(overlay, "", "?", right, HEADER_HELP_WIDTH, callback);
}

lv_obj_t* display_create_header(lv_obj_t* overlay, const char* title, lv_event_cb_t close_callback)
{
    lv_obj_set_style_pad_all(overlay, 0, LV_PART_MAIN);
    display_create_bar(overlay, 0, HEADER_HEIGHT, true);

    lv_obj_t* label = display_create_label(overlay, title, COLOR_TEXT);
    display_style_title(label);
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, SCREEN_MARGIN, (HEADER_HEIGHT - ui_font_korean_24.line_height) / 2);
    return display_create_header_button(overlay, LV_SYMBOL_CLOSE, "Close", 0, HEADER_CLOSE_WIDTH, close_callback);
}

void display_style_lit(lv_obj_t* button, bool is_lit)
{
    lv_obj_set_style_bg_color(button, lv_color_hex(is_lit ? COLOR_ACCENT : COLOR_BUTTON), LV_PART_MAIN);
    lv_obj_set_style_text_color(lv_obj_get_child(button, 0), lv_color_hex(is_lit ? COLOR_ON_LIGHT : COLOR_TEXT), LV_PART_MAIN);
    lv_obj_set_style_border_color(button, lv_color_hex(is_lit ? COLOR_ACCENT : COLOR_EDGE), LV_PART_MAIN);
}

void display_fit_text(lv_obj_t* label, const char* text, const lv_font_t* const* fonts, uint32_t count, lv_coord_t width, lv_coord_t height)
{
    lv_point_t size = {0, 0};
    uint32_t index = 0;

    for (; index < count; index++)
    {
        lv_txt_get_size(&size, text, fonts[index], 0, 0, width, LV_TEXT_FLAG_NONE);
        if (size.y <= height)
        {
            break;
        }
    }
    if (index == count)
    {
        index = count - 1;
        size.y = height / fonts[index]->line_height * fonts[index]->line_height;
    }
    lv_obj_set_style_text_font(label, fonts[index], LV_PART_MAIN);
    lv_obj_set_size(label, width, size.y);
    lv_label_set_text(label, text);
}

// AXS15231B sometimes reports a release in the middle of one contact.
// Bridge it before the common recontact filter sees a second press.
#define BUTTON_RELEASE_MS 170
static bool compact_buttons;

void display_use_compact_buttons(void)
{
    compact_buttons = true;
}

bool display_compact_buttons(void)
{
    return compact_buttons;
}

static struct {
    // A hold can delete the button before the finger lifts.
    lv_area_t bounds;
    bool tracking;
    lv_point_t point;
    uint32_t started, released;
    bool gap, edited;
} press;

static void button_down(lv_event_t* e)
{
    lv_obj_get_coords(lv_event_get_target(e), &press.bounds);
    press.tracking = true;
    press.started = lv_tick_get();
    press.gap = press.edited = false;
    lv_indev_get_point(lv_indev_get_act(), &press.point);
    // The main effect strip draws eight independent targets in one object.
    unsigned columns = (uintptr_t)lv_event_get_user_data(e);
    if (columns > 1)
    {
        int width = lv_area_get_width(&press.bounds) / columns;
        press.bounds.x1 += ((press.point.x - press.bounds.x1) / width) * width;
        press.bounds.x2 = press.bounds.x1 + width - 1;
    }
}

void display_guard_button(lv_obj_t* button)
{
    lv_obj_add_flag(button, LV_OBJ_FLAG_PRESS_LOCK | DISPLAY_TRACKED_TARGET);
    lv_obj_add_event_cb(button, button_down, LV_EVENT_PRESSED, NULL);
}

void display_button_touch(lv_indev_data_t* data)
{
    if (!press.tracking) return;
    if (data->state == LV_INDEV_STATE_PRESSED)
    {
        // A quick tap on another button should release the original one.
        if (press.gap && !press.edited && !_lv_area_is_point_on(&press.bounds, &data->point, 0))
        {
            data->state = LV_INDEV_STATE_RELEASED;
            data->point = press.point;
            press.tracking = false;
            return;
        }
        press.point = data->point;
        press.gap = false;
        return;
    }
    if (!press.gap) press.released = lv_tick_get();
    press.gap = true;
    if (lv_tick_elaps(press.released) < BUTTON_RELEASE_MS)
    {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point = press.point;
    }
    else press.tracking = false;
}

// LVGL counts synthetic samples toward LONG_PRESSED. For dual-purpose keys
// confirm only on a real sample, and consume the click after a confirmed hold.
static void check_hold(lv_event_t* e)
{
    if (display_button_take_hold(LV_INDEV_DEF_LONG_PRESS_TIME))
        lv_event_send(lv_event_get_target(e), LV_EVENT_READY, NULL);
}

static void skip_held_click(lv_event_t* e)
{
    if (press.edited) lv_event_stop_processing(e);
}

void display_bind_tap_hold(lv_obj_t* button, unsigned columns, lv_event_cb_t tap, lv_event_cb_t hold, void* context)
{
    if (!compact_buttons)
    {
        if (tap) lv_obj_add_event_cb(button, tap, LV_EVENT_SHORT_CLICKED, context);
        lv_obj_add_event_cb(button, hold, LV_EVENT_LONG_PRESSED, context);
        return;
    }
    lv_obj_add_flag(button, LV_OBJ_FLAG_PRESS_LOCK | DISPLAY_TRACKED_TARGET);
    lv_obj_add_event_cb(button, button_down, LV_EVENT_PRESSED, (void*)(uintptr_t)columns);
    lv_obj_add_event_cb(button, check_hold, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(button, skip_held_click, LV_EVENT_CLICKED, NULL);
    if (tap) lv_obj_add_event_cb(button, tap, LV_EVENT_CLICKED, context);
    lv_obj_add_event_cb(button, hold, LV_EVENT_READY, context);
}

#define STAGE_HOLD_MS 700

static void hold_progress(lv_event_t* e)
{
    lv_obj_t* bar = lv_event_get_user_data(e);
    if (lv_event_get_code(e) != LV_EVENT_PRESSING)
    {
        lv_obj_set_width(bar, 0);
        return;
    }
    if (press.gap || press.edited) return;
    uint32_t elapsed = lv_tick_elaps(press.started);
    lv_obj_t* button = lv_event_get_target(e);
    if (elapsed < STAGE_HOLD_MS)
    {
        lv_obj_set_width(bar, lv_obj_get_width(button) * elapsed / STAGE_HOLD_MS);
        return;
    }
    press.edited = true;
    lv_event_send(button, LV_EVENT_READY, NULL);
}

void display_hold_key(lv_obj_t* button, lv_event_cb_t action, lv_coord_t height)
{
    display_guard_button(button);
    lv_obj_t* bar = display_create_box(button, 0, 0, 0, height);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x72f2b0), 0);
    lv_obj_add_event_cb(button, hold_progress, LV_EVENT_PRESSING, bar);
    lv_obj_add_event_cb(button, hold_progress, LV_EVENT_RELEASED, bar);
    lv_obj_add_event_cb(button, hold_progress, LV_EVENT_PRESS_LOST, bar);
    lv_obj_add_event_cb(button, action, LV_EVENT_READY, NULL);
}

bool display_button_recent_release(lv_coord_t bottom, uint32_t duration)
{
    return press.gap && press.bounds.y2 < bottom && lv_tick_elaps(press.released) < duration;
}

bool display_button_held(void)
{
    return press.edited;
}

bool display_button_take_hold(uint32_t duration)
{
    if (press.gap || press.edited || lv_tick_elaps(press.started) < duration) return false;
    press.edited = true;
    return true;
}
