/*
 Full screen preset list with favourites
*/

#include "sdkconfig.h"


#include <stdbool.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "usb_comms.h"
#include "preset_favorites.h"
#include "display_help.h"
#include "display_tool.h"
#include "display_widgets.h"
#include "display_ws349.h"
#include "display_korean.h"
#include "ui_language.h"
#include <stdlib.h>
#include "display_performance.h"
#include "display_preset_list.h"
#include "fonts/ui_fonts.h"

#define LIST_ROW_HEIGHT         64
#define NUMBER_WIDTH            56
#define HINT_TOP                180
#define STAR_WIDTH              90
#define PERFORM_WIDTH           150
#define FAVORITES_WIDTH         150
#define MARK_WIDTH              4
#define SYMBOL_STAR_ON          "★"
#define SYMBOL_STAR_OFF         "☆"

static lv_obj_t* overlay = NULL;
static lv_obj_t* list;
static bool is_favorites_only = false;

#ifdef HAS_WS349_UI
static lv_obj_t* more;
#define LIST_GAP_MS        100
#define LIST_SETTLE_MS     180
static bool tracking, moved, scrolling, settling;
static uint32_t motion_end;
static void fill_list(void);

static void settle_list(void)
{
    motion_end = lv_tick_get();
    settling = true;
}

// AXS15231B may briefly report release before a drag has crossed the tap
// threshold. Keep only pending taps down. Real flicks need their release
// immediately so LVGL can calculate the throw velocity.
void ws349_list_touch(lv_indev_data_t* data)
{
    static lv_point_t origin, last;
    static uint32_t gap_start;
    static bool gap;

    if (!overlay || !lv_obj_has_flag(more, LV_OBJ_FLAG_HIDDEN)) return;
    if (data->state == LV_INDEV_STATE_RELEASED)
    {
        if (!tracking) return;
        if (!moved)
        {
            if (!gap) gap_start = lv_tick_get();
            gap = true;
            if (lv_tick_elaps(gap_start) < LIST_GAP_MS)
            {
                data->state = LV_INDEV_STATE_PRESSED;
                data->point = last;
                return;
            }
        }
        else settle_list();
        tracking = false;
        return;
    }

    if (!tracking)
    {
        if (!lv_obj_hit_test(list, &data->point)) return;
        origin = data->point;
        tracking = true;
        // Sample before LVGL stops an animation on press. A braking touch
        // stays cancelled until lift, even when the list stops underneath it.
        if (settling && lv_tick_elaps(motion_end) >= LIST_SETTLE_MS) settling = false;
        moved = settling || scrolling || lv_anim_get(list, NULL) != NULL;
    }
    gap = false;
    last = data->point;
    if (abs(last.x - origin.x) > strip_x(7) || abs(last.y - origin.y) > strip_y(5))
        moved = true;
}

static void scroll_event(lv_event_t* e)
{
    scrolling = lv_event_get_code(e) == LV_EVENT_SCROLL_BEGIN;
    if (scrolling && tracking) moved = true;
    if (!scrolling && moved) settle_list();
}

static void refill_after_star(void* owner)
{
    if (overlay == owner) fill_list();
}
#endif

static void close_list(void)
{
    if (overlay != NULL)
    {
        // async, as this is called from an event of one of its children
        lv_obj_del_async(overlay);
        overlay = NULL;
    }
}

static void close_clicked(lv_event_t* e)
{
    close_list();
}

static void perform_clicked(lv_event_t* e)
{
    close_list();
    display_performance_open();
}

static void row_clicked(lv_event_t* e)
{
#ifdef HAS_WS349_UI
    if (ws349_active() && moved) return;
#endif
    uint8_t order_index = (uint8_t)(uintptr_t)lv_event_get_user_data(e);

    control_request_preset_index(order_index);
    close_list();
}

static void show_star(lv_obj_t* label, bool is_favorite)
{
    lv_label_set_text_static(label, is_favorite ? SYMBOL_STAR_ON : SYMBOL_STAR_OFF);
    lv_obj_set_style_text_color(label, lv_color_hex(is_favorite ? COLOR_ACCENT : COLOR_MUTED), LV_PART_MAIN);
}

static void star_clicked(lv_event_t* e)
{
#ifdef HAS_WS349_UI
    if (ws349_active() && moved) return;
#endif
    uint8_t preset = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    bool is_favorite = !preset_favorites_is_set(preset);

    preset_favorites_set(preset, is_favorite);
    control_request_save_favorites();
    show_star(lv_obj_get_child(lv_event_get_current_target(e), 0), is_favorite);
#ifdef HAS_WS349_UI
    if (ws349_active() && is_favorites_only && !is_favorite)
        lv_async_call(refill_after_star, overlay);
#endif
}

static lv_obj_t* add_row(uint8_t order_index, bool is_current)
{
    uint8_t preset = control_get_preset_order()[order_index];
    char name[MAX_PRESET_NAME_LENGTH];

    control_get_preset_name(preset, name);
    lv_obj_t* row = lv_list_add_btn(list, NULL, name);
    lv_obj_set_height(row, LIST_ROW_HEIGHT);
    lv_obj_set_style_pad_ver(row, 0, LV_PART_MAIN);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_color(row, lv_color_hex(is_current ? COLOR_PANEL : COLOR_BACKGROUND), LV_PART_MAIN);
    lv_obj_set_style_radius(row, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(row, 1, LV_PART_MAIN);
    lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_border_color(row, lv_color_hex(COLOR_PANEL), LV_PART_MAIN);
    lv_obj_set_style_pad_left(row, SCREEN_MARGIN, LV_PART_MAIN);
    lv_obj_set_style_text_color(row, lv_color_hex(is_current ? COLOR_ACCENT : COLOR_TEXT), LV_PART_MAIN);
    lv_obj_add_event_cb(row, row_clicked, LV_EVENT_CLICKED, (void*)(uintptr_t)order_index);

    // all names start at the same place
    lv_obj_t* number = lv_label_create(row);
    lv_label_set_text_fmt(number, "%d", (int)order_index + usb_get_first_preset_index_for_connected_modeller());
    lv_obj_set_width(number, NUMBER_WIDTH);
    lv_obj_set_style_text_color(number, lv_color_hex(is_current ? COLOR_ACCENT : COLOR_MUTED), LV_PART_MAIN);
    lv_obj_move_to_index(number, 0);

    // own click target, so that the star doesn't select the preset
    lv_obj_t* star = lv_obj_create(row);
    lv_obj_remove_style_all(star);
    lv_obj_set_size(star, STAR_WIDTH, LIST_ROW_HEIGHT);
    lv_obj_add_flag(star, DISPLAY_TAP_TARGET);
    lv_obj_add_event_cb(star, star_clicked, LV_EVENT_CLICKED, (void*)(uintptr_t)preset);

    lv_obj_t* star_label = lv_label_create(star);
    lv_obj_set_style_text_font(star_label, &ui_font_korean_24, LV_PART_MAIN);
    show_star(star_label, preset_favorites_is_set(preset));
    lv_obj_center(star_label);

#ifdef HAS_WS349_UI
    if (ws349_active())
    {
        lv_obj_set_height(row, strip_y(50));
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_right(row, 0, 0);
        lv_obj_set_style_pad_left(row, strip_x(13), 0);
        lv_obj_set_style_pad_column(row, strip_x(6), 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(is_current ? 0x123B2E : 0x202529), 0);
        lv_obj_set_style_text_font(row, &strip_small, 0);
        lv_label_set_text_fmt(number, "%02d", (int)order_index + usb_get_first_preset_index_for_connected_modeller());
        lv_obj_set_width(number, strip_x(36));
        lv_obj_t* title = lv_obj_get_child(row, 1);
        lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
        lv_obj_set_height(title, strip_small.line_height);
        lv_obj_clear_flag(star, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_size(star, strip_x(54), strip_y(50));
        lv_obj_set_style_border_side(star, LV_BORDER_SIDE_LEFT, 0);
        lv_obj_set_style_border_width(star, 1, 0);
        lv_obj_set_style_border_color(star, lv_color_hex(0x42484B), 0);
        lv_obj_set_style_text_font(star_label, &strip_small, 0);
    }
#endif
    if (is_current)
    {
        lv_obj_t* mark = display_create_box(row, -SCREEN_MARGIN, 0, MARK_WIDTH, LIST_ROW_HEIGHT);
#ifdef HAS_WS349_UI
        if (ws349_active())
        {
            lv_obj_set_x(mark, -strip_x(13));
            lv_obj_set_size(mark, strip_x(4), strip_y(50));
        }
#endif
        lv_obj_add_flag(mark, LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(mark, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    }
    return row;
}

static void fill_list(void)
{
    uint8_t preset_count = usb_get_max_presets_for_connected_modeller();
    uint32_t current = control_get_current_preset_order_index();
    lv_obj_t* current_row = NULL;

    lv_obj_clean(list);

    for (uint8_t index = 0; index < preset_count; index++)
    {
        if (is_favorites_only && !preset_favorites_is_set(control_get_preset_order()[index]))
        {
            continue;
        }

        lv_obj_t* row = add_row(index, index == current);
        if (index == current)
        {
            current_row = row;
        }
    }

    if (is_favorites_only && (lv_obj_get_child_cnt(list) == 0))
    {
        lv_obj_t* hint = display_create_label(list, "No favorites yet. Tap a star in the list.", COLOR_SOFT);
        lv_obj_set_width(hint, lv_pct(100));
        lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_set_style_pad_top(hint, HINT_TOP, LV_PART_MAIN);
#ifdef HAS_WS349_UI
        if (ws349_active())
        {
            lv_obj_set_style_text_font(hint, &strip_small, 0);
            lv_obj_set_style_pad_top(hint, strip_y(60), 0);
        }
#endif
    }

    lv_obj_update_layout(list);
#ifdef HAS_WS349_UI
    if (ws349_active())
    {
        // Only snap to rows that can start a full three-row viewport.
        int count = lv_obj_get_child_cnt(list);
        for (int i = LV_MAX(1, count - 2); i < count; i++)
            lv_obj_clear_flag(lv_obj_get_child(list, i), LV_OBJ_FLAG_SNAPPABLE);
        int row = current_row ? lv_obj_get_index(current_row) : 0;
        lv_obj_scroll_to_y(list, LV_MAX(0, row - 1) * (strip_y(50) + strip_y(5)), LV_ANIM_OFF);
        scrolling = settling = false;
        return;
    }
#endif
    lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
    if (current_row != NULL)
    {
        lv_obj_scroll_to_view(current_row, LV_ANIM_OFF);
    }
}

#ifdef HAS_WS349_UI
static void strip_filter(lv_obj_t* button)
{
    const char* all = ui_language_is_english() ? "All" : "전체";
    lv_obj_t* text = lv_obj_get_child(button, 0);
    lv_label_set_text_fmt(text, "%s %s", is_favorites_only ? SYMBOL_STAR_ON : SYMBOL_STAR_OFF,
                          is_favorites_only ? all : ui_text("Favorites"));
    lv_obj_set_style_text_color(text, lv_color_hex(is_favorites_only ? COLOR_ACCENT : COLOR_TEXT), 0);
}
#endif

static void favorites_clicked(lv_event_t* e)
{
    is_favorites_only = !is_favorites_only;
#ifdef HAS_WS349_UI
    if (ws349_active())
        strip_filter(lv_event_get_current_target(e));
    else
#endif
        display_tool_set_lit(lv_event_get_current_target(e), is_favorites_only);
    fill_list();
}

static void help_clicked(lv_event_t* e)
{
    display_help_open(HELP_LIST);
}

#ifdef HAS_WS349_UI
static void toggle_more(lv_event_t* e)
{
    display_set_hidden(more, !lv_obj_has_flag(more, LV_OBJ_FLAG_HIDDEN));
}

static void strip_list(void)
{
    tracking = moved = scrolling = settling = false;
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_hex(0x0D1012), 0);
    list = lv_list_create(overlay);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list, strip_x(6), strip_y(6));
    lv_obj_set_size(list, strip_x(510), 3 * strip_y(50) + 2 * strip_y(5));
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, strip_y(5), 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(list, LV_SCROLL_SNAP_START);
    lv_obj_add_event_cb(list, scroll_event, LV_EVENT_SCROLL_BEGIN, NULL);
    lv_obj_add_event_cb(list, scroll_event, LV_EVENT_SCROLL_END, NULL);

    lv_obj_t* close = ws349_key(overlay, 522, 6, 112, 50, "", close_clicked);
    lv_label_set_text_fmt(lv_obj_get_child(close, 0), LV_SYMBOL_CLOSE " %s", ui_text("Close"));
    strip_filter(ws349_key(overlay, 522, 61, 112, 50, "", favorites_clicked));
    ws349_key(overlay, 522, 116, 112, 50, ui_language_is_english() ? "More" : "더보기", toggle_more);

    more = display_create_overlay(overlay);
    lv_obj_set_style_pad_all(more, 0, 0);
    ws349_key(more, 6, 6, 205, 160, "Perform", perform_clicked);
    ws349_key(more, 217, 6, 206, 160, "Help", help_clicked);
    ws349_key(more, 429, 6, 205, 160, ui_language_is_english() ? "Back" : "돌아가기", toggle_more);
    lv_obj_add_flag(more, LV_OBJ_FLAG_HIDDEN);
    fill_list();
}
#endif

bool display_preset_list_is_open(void)
{
    return overlay != NULL;
}

void display_preset_list_open(void)
{
    if (overlay != NULL)
    {
        return;
    }

    overlay = display_create_overlay(objects.screen1);

#ifdef HAS_WS349_UI
    if (ws349_active())
    {
        strip_list();
        return;
    }
#endif
    display_create_header(overlay, "Select Preset", close_clicked);
    display_create_header_button(overlay, LV_SYMBOL_PLAY, "Perform", HEADER_CLOSE_WIDTH, PERFORM_WIDTH, perform_clicked);
    lv_obj_t* favorites = display_create_header_button(overlay, SYMBOL_STAR_ON, "Favorites", HEADER_CLOSE_WIDTH + PERFORM_WIDTH, FAVORITES_WIDTH, favorites_clicked);
    display_tool_set_lit(favorites, is_favorites_only);
    display_create_help_button(overlay, HEADER_CLOSE_WIDTH + PERFORM_WIDTH + FAVORITES_WIDTH, help_clicked);

    list = lv_list_create(overlay);
    lv_obj_set_size(list, lv_pct(100), LV_VER_RES - HEADER_HEIGHT);
    lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(list, lv_color_hex(COLOR_BACKGROUND), LV_PART_MAIN);
    lv_obj_set_style_radius(list, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_style_text_font(list, &ui_font_korean_24, LV_PART_MAIN);

    fill_list();
}
