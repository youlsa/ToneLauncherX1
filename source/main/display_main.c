#include "sdkconfig.h"


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl.h"
#include "screens.h"
#include "actions.h"
#include "control.h"
#include "display_help.h"
#include "display_main.h"
#include "display_eq.h"
#include "display_knob_zoom.h"
#include "display_echo.h"
#include "display_main_top.h"
#include "display_performance.h"
#include "display_details.h"
#include "display_preset_list.h"
#include "display_save.h"
#include "display_scene_row.h"
#include "display_skin.h"
#include "display_skin_list.h"
#include "display_stage.h"
#include "display_tool.h"
#include "display_widgets.h"
#include "display_ws349.h"
#include "fonts/ui_fonts.h"
#include "images/ui_images.h"

#define REFRESH_PERIOD_MS       100
#define SKIN_WIDTH              397
#define ROW_TOP                 58
#define ROW_HEIGHT              137
#define WINDOW_LEFT             (SCREEN_MARGIN + SKIN_WIDTH + 12)
#define WINDOW_WIDTH            (LV_HOR_RES - SCREEN_MARGIN - WINDOW_LEFT)
#define NUMBER_WIDTH            92
#define NAME_WIDTH              (WINDOW_WIDTH - NUMBER_WIDTH - 24)
#define CHAIN_TOP               203
#define MAIN_CHAIN_HEIGHT       92
#define CHAIN_STAGES            8
#define TILE_MARGIN_X           4
#define TILE_MARGIN_Y           8
#define NOTE_MARGIN             10
#define NAME_MARGIN             6
#define SCENES_TOP              304
#define SAVE_WIDTH              124
#define BUTTONS_TOP             380
#define BUTTON_HEIGHT           100
#define BUTTON_COUNT            3
#define MAX_DETAIL              40
#define MAX_HEADING             64
#define MAX_SWIPE               20          // further than that isn't a tap

typedef struct
{
    uint8_t order[STAGE_COUNT];
    bool lamps[STAGE_COUNT];
    char details[STAGE_COUNT][MAX_DETAIL];
} tChain;

static lv_obj_t* chain;
static lv_obj_t* buttons;
static lv_obj_t* number_label;
static lv_obj_t* name_label;
static char shown_name[MAX_HEADING];
static tChain shown;
static lv_point_t press_point;

// the icons of screens.c are out of sight. They still do the work
static lv_obj_t* get_icon(tStageId id)
{
    switch (id)
    {
        case STAGE_GATE:    return objects.ui_icon_gate;
        case STAGE_COMP:    return objects.ui_icon_comp;
        case STAGE_CAB:     return objects.ui_icon_cab;
        case STAGE_EQ:      return objects.ui_icon_eq;
        case STAGE_MOD:     return objects.ui_icon_mod;
        case STAGE_DELAY:   return objects.ui_icon_delay;
        case STAGE_REVERB:  return objects.ui_icon_reverb;
        default:            return objects.ui_icon_amp;
    }
}

static void get_detail(tStageId id, char* text)
{
    switch (id)
    {
        case STAGE_GATE:
            snprintf(text, MAX_DETAIL, "%s", lv_label_get_text(objects.ui_noise_gate_threshold_value));
            break;

        case STAGE_COMP:
            snprintf(text, MAX_DETAIL, "%s", lv_label_get_text(objects.ui_compressor_threshold_value));
            break;

        case STAGE_AMP:
            snprintf(text, MAX_DETAIL, "Gain %s", lv_label_get_text(objects.ui_amplifier_gain_value));
            break;

        case STAGE_CAB:
            lv_dropdown_get_selected_str(objects.ui_cabinet_model_dropdown, text, MAX_DETAIL);
            break;

        case STAGE_MOD:
            lv_dropdown_get_selected_str(objects.ui_modulation_model_dropdown, text, MAX_DETAIL);
            break;

        case STAGE_DELAY:
            lv_dropdown_get_selected_str(objects.ui_delay_model_dropdown, text, MAX_DETAIL);
            break;

        case STAGE_REVERB:
            lv_dropdown_get_selected_str(objects.ui_reverb_model_dropdown, text, MAX_DETAIL);
            break;

        default:
            break;
    }
}

static void refresh_chain(void)
{
    static tChain now;

    memset((void*)&now, 0, sizeof(now));
    uint32_t count = display_stage_get_order(now.order);
    for (uint32_t index = 0; index < count; index++)
    {
        tStageId id = now.order[index];
        now.lamps[id] = display_stage_is_on(id);
        get_detail(id, now.details[id]);
    }

    if (memcmp(&now, &shown, sizeof(now)) != 0)
    {
        shown = now;
        lv_obj_invalidate(chain);
    }
}

static void show_name(void)
{
    static const lv_font_t* const Fonts[] = {&ui_font_34, &ui_font_30, &ui_font_korean_24};
    lv_coord_t height = ROW_HEIGHT - 2 * NAME_MARGIN - display_details_get_height();

    display_fit_text(name_label, shown_name, Fonts, sizeof(Fonts) / sizeof(Fonts[0]), NAME_WIDTH, height);
}

// The description takes the lower part of the window, but only if there is one or while it is written
static void refresh_details(void)
{
    display_details_refresh();
    lv_coord_t shift = -display_details_get_height() / 2;
    if (lv_obj_get_style_y(name_label, LV_PART_MAIN) != shift)
    {
        lv_obj_align(name_label, LV_ALIGN_LEFT_MID, NUMBER_WIDTH + 16, shift);
        show_name();
    }
}

// "3: Name", or only a text while no pedal is connected
static void refresh_preset(void)
{
    static char shown_text[MAX_HEADING];
    const char* text = lv_label_get_text(objects.ui_preset_heading_label);

    if (strncmp(text, shown_text, sizeof(shown_text) - 1) == 0)
    {
        return;
    }
    snprintf(shown_text, sizeof(shown_text), "%s", text);

    const char* separator = strstr(text, ": ");
    char number[8] = "";

    if ((separator != NULL) && (separator - text < (int)sizeof(number)))
    {
        memcpy(number, text, separator - text);
        text = separator + 2;
    }
    lv_label_set_text(number_label, number);
    snprintf(shown_name, sizeof(shown_name), "%s", text);
    show_name();
}

static void refresh(lv_timer_t* timer)
{
    if (lv_scr_act() == objects.screen1)
    {
        refresh_chain();
        refresh_preset();
        refresh_details();
        display_main_top_refresh();
    }
}

static int32_t get_pressed_place(void)
{
    int32_t place = (press_point.x - chain->coords.x1) * CHAIN_STAGES / lv_obj_get_width(chain);

    return LV_CLAMP(0, place, CHAIN_STAGES - 1);
}

static void draw_chain(lv_event_t* e)
{
    lv_draw_ctx_t* draw = lv_event_get_draw_ctx(e);
    const lv_area_t* area = &chain->coords;
    lv_coord_t width = lv_area_get_width(area) / CHAIN_STAGES;

    int32_t pressed = lv_obj_has_state(chain, LV_STATE_PRESSED) ? get_pressed_place() : -1;

    display_stage_draw_background(draw, area, area->x2);
    for (int32_t index = 0; index < CHAIN_STAGES; index++)
    {
        tStageId id = shown.order[index];
        lv_area_t tile = {area->x1 + index * width + TILE_MARGIN_X, area->y1 + TILE_MARGIN_Y,
            area->x1 + (index + 1) * width - 1 - TILE_MARGIN_X, area->y2 - TILE_MARGIN_Y};
        if (index == pressed)
        {
            lv_area_move(&tile, 0, PRESS_DEPTH);
        }
        display_stage_draw(draw, id, &tile, false, shown.details[id]);
    }
}

// A tap switches the effect, holding opens its settings. The EQ is always on, so a tap opens it as well
static void display_main_stage_event(tStageId id, lv_event_code_t code)
{
    lv_event_send(get_icon(id), (id == STAGE_EQ) ? LV_EVENT_LONG_PRESSED : code, NULL);
}

static void chain_touched(lv_event_t* e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_point_t point;

    lv_indev_get_point(lv_indev_get_act(), &point);
    if (code == LV_EVENT_PRESSED)
    {
        press_point = point;
        lv_obj_invalidate(chain);
        return;
    }
    if ((abs(point.x - press_point.x) > MAX_SWIPE) || (abs(point.y - press_point.y) > MAX_SWIPE))
    {
        return;
    }

    bool held = code == LV_EVENT_LONG_PRESSED || code == LV_EVENT_READY;
    display_main_stage_event(shown.order[get_pressed_place()], held ? LV_EVENT_LONG_PRESSED : LV_EVENT_SHORT_CLICKED);
}

static void chain_released(lv_event_t* e)
{
    lv_obj_invalidate(chain);
}

// Logical 800x480 coordinates. Ignore small finger jitter, then leave a
// dead zone between a cancelled tap and a deliberate preset change.
#define PRESET_TAP_SLOP 12
#define PRESET_SWIPE_DISTANCE 36
#define TOUCH_RELEASE_MS 80

// AXS15231B can report one tap as multiple contacts. A button may have
// opened a new screen, hidden a panel or deleted its own dialog in between.
#define RETOUCH_MS 250
#define HELD_RETOUCH_MS 450
#define HELD_MS 300
#define RETOUCH_MARGIN 32

// Match LVGL's pointer hit test, including modal dialogs above the screen.
static lv_obj_t* touch_target(lv_point_t point)
{
    lv_obj_t* target = lv_indev_search_obj(lv_layer_sys(), &point);
    if (!target)
        target = lv_indev_search_obj(lv_layer_top(), &point);
    if (!target)
        target = lv_indev_search_obj(lv_scr_act(), &point);
    return target;
}

// A click can leave the original object on screen. Ignore a short second
// contact on that same key without delaying the first click or a different key.
#define SAME_KEY_MS 170
// Use the interval between presses for repeated characters and beats.
// Other keys remain immediately available. 240 BPM is one beat per 250 ms.
#define REPEAT_INTERVAL_MS 245

static unsigned repeat_window(lv_obj_t* target, lv_point_t point, lv_area_t* key)
{
    if (!target || lv_obj_has_flag(target, DISPLAY_TRACKED_TARGET)) return 0;
    lv_obj_get_coords(target, key);
    if (lv_obj_has_flag(target, DISPLAY_TEMPO_TARGET)) return REPEAT_INTERVAL_MS;
    if (lv_obj_has_class(target, &lv_btnmatrix_class))
    {
        const lv_btnmatrix_t* matrix = (const lv_btnmatrix_t*)target;
        for (unsigned i = 0; i < matrix->btn_cnt; i++)
        {
            lv_area_t cell = matrix->button_areas[i];
            lv_area_move(&cell, key->x1, key->y1);
            if (_lv_area_is_point_on(&cell, &point, 0))
            {
                *key = cell;
                return REPEAT_INTERVAL_MS;
            }
        }
        return 0;
    }
    return lv_obj_has_class(target, &lv_btn_class) || lv_obj_has_flag(target, DISPLAY_TAP_TARGET) ? SAME_KEY_MS : 0;
}

static bool filter_recontact(const lv_indev_data_t *data)
{
    static bool down, blocked;
    static lv_point_t origin;
    static lv_area_t area, key;
    static unsigned repeat_ms;
    static uintptr_t target_id;
    static uint32_t pressed_at, released_at, guard_ms;

    if (data->state == LV_INDEV_STATE_RELEASED)
    {
        if (down)
        {
            if (!blocked)
            {
                // Long-press actions such as Unlock already switched while
                // held. Reserve the longer guard for actions fired on release.
                // A sustained press is no longer a rapid beat or keystroke.
                if (repeat_ms == REPEAT_INTERVAL_MS && lv_tick_elaps(pressed_at) >= REPEAT_INTERVAL_MS)
                    repeat_ms = SAME_KEY_MS;
                bool held = lv_tick_elaps(pressed_at) >= HELD_MS;
                guard_ms = held && (uintptr_t)touch_target(origin) == target_id ? HELD_RETOUCH_MS : RETOUCH_MS;
            }
            released_at = lv_tick_get();
            down = blocked = false;
        }
        else if (guard_ms && lv_tick_elaps(released_at) >= guard_ms)
            guard_ms = 0;
        return false;
    }
    if (down)
        return blocked;

    down = true;
    lv_point_t point = data->point;
    lv_obj_t* target = touch_target(point);
    if (guard_ms && repeat_ms && (uintptr_t)target == target_id &&
        _lv_area_is_point_on(&key, &point, 0) &&
        (repeat_ms == SAME_KEY_MS ? lv_tick_elaps(released_at) : lv_tick_elaps(pressed_at)) < repeat_ms)
    {
        blocked = true;
        return true;
    }
    // Compare at the original point, so a quick tap on a neighboring control
    // still works. Never dereference a target that may have been deleted.
    if (guard_ms && point.x >= area.x1 - RETOUCH_MARGIN && point.x <= area.x2 + RETOUCH_MARGIN &&
        point.y >= area.y1 - RETOUCH_MARGIN && point.y <= area.y2 + RETOUCH_MARGIN &&
        (uintptr_t)touch_target(origin) != target_id)
    {
        blocked = true;
        return true;
    }

    guard_ms = 0;
    pressed_at = lv_tick_get();
    origin = point;
    repeat_ms = repeat_window(target, point, &key);
    target_id = (uintptr_t)target;
    area = (lv_area_t){point.x, point.y, point.x, point.y};
    if (target && lv_obj_check_type(target, &lv_btn_class) && lv_obj_get_width(target) <= LV_HOR_RES / 2)
        lv_obj_get_coords(target, &area);
    return false;
}

// Bridge gaps in AXS15231B samples while the original control owns the touch.
void display_main_filter_touch(lv_indev_data_t *data)
{
    static uint32_t last_contact;
    static lv_point_t last_point;
    display_button_touch(data);
    if (filter_recontact(data))
    {
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }
#ifdef HAS_WS349_UI
    if (ws349_active()) ws349_list_touch(data);
#endif
    display_skin_list_filter_touch(data);
    if (data->state == LV_INDEV_STATE_PRESSED)
    {
        last_contact = lv_tick_get();
        last_point = data->point;
    }
    else if (lv_tick_elaps(last_contact) < TOUCH_RELEASE_MS &&
             ((objects.ui_skins && lv_obj_has_state(objects.ui_skins, LV_STATE_PRESSED)) ||
#ifdef HAS_WS349_UI
              ws349_turning() ||
#endif
              display_knob_zoom_filter_gaps() || display_eq_is_dragging() || display_reverb_is_dragging()))
    {
        data->point = last_point;
        data->state = LV_INDEV_STATE_PRESSED;
    }
}

static void preset_touched(lv_event_t* e)
{
    static lv_point_t start;
    static bool moved, switched;
    lv_event_code_t code = lv_event_get_code(e);
    lv_point_t point;
    lv_indev_get_point(lv_indev_get_act(), &point);
    if (code == LV_EVENT_PRESSED)
    {
        start = point;
        moved = switched = false;
        return;
    }

    int dx = point.x - start.x;
    int dy = point.y - start.y;
    if (abs(dx) > PRESET_TAP_SLOP || abs(dy) > PRESET_TAP_SLOP)
        moved = true;

    if (code == LV_EVENT_LONG_PRESSED || code == LV_EVENT_READY)
    {
        if (!moved)
        {
            moved = switched = true;
            action_enable_skin_edit(e);
        }
        return;
    }

    if (!switched && abs(dx) >= PRESET_SWIPE_DISTANCE && abs(dx) > abs(dy))
    {
        switched = true;
        if (dx < 0)
            control_request_preset_up();
        else
            control_request_preset_down();
    }
    else if ((code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_CLICKED) && !moved)
    {
        if (lv_event_get_target(e) == objects.ui_preset_heading_label)
            display_preset_list_open();
        else
            display_skin_list_open();
    }
}

static void bind_preset_swipe(lv_obj_t* target)
{
    // Keep the gesture on its starting control and out of the parent.
    lv_obj_clear_flag(target, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_flag(target, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(target, preset_touched, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(target, preset_touched, LV_EVENT_PRESSED, NULL);
    if (target == objects.ui_preset_heading_label)
        display_bind_tap_hold(target, 1, preset_touched, preset_touched, NULL);
    else
    {
        if (display_compact_buttons()) display_guard_button(target);
        lv_obj_add_event_cb(target, preset_touched, LV_EVENT_SHORT_CLICKED, NULL);
    }
}

static void list_clicked(lv_event_t* e)
{
    display_preset_list_open();
}

static void perform_clicked(lv_event_t* e)
{
    display_performance_open();
}

static void settings_clicked(lv_event_t* e)
{
    lv_event_send(objects.ui_settings_image, LV_EVENT_PRESSED, NULL);
    lv_tabview_set_act(objects.ui_settings_tab_view, HELP_GLOBAL - HELP_FIRST_TAB, LV_ANIM_OFF);
}

static void create_scenes(void)
{
    lv_coord_t save_left = LV_HOR_RES - SCREEN_MARGIN - SAVE_WIDTH;

    display_scene_row_create(objects.ui_touch_gesture_container,
        &(lv_area_t){SCREEN_MARGIN, SCENES_TOP, save_left - 9, SCENES_TOP + SCENE_ROW_LOW_HEIGHT - 1}, SCENE_ROW_EDIT);
    display_save_create_button(objects.ui_touch_gesture_container, save_left, SCENES_TOP, SAVE_WIDTH, SCENE_ROW_LOW_HEIGHT);
}

static void arrange_preset(void)
{
    lv_obj_set_pos(objects.ui_skins, SCREEN_MARGIN, ROW_TOP);
    lv_obj_set_size(objects.ui_skins, SKIN_WIDTH, ROW_HEIGHT);
    lv_obj_set_pos(objects.ui_skin_image, 0, 0);
    bind_preset_swipe(objects.ui_skins);

    // stays where it can be held to edit, but its text is shown in two parts
    lv_obj_set_pos(objects.ui_preset_heading_label, WINDOW_LEFT, ROW_TOP);
    lv_obj_set_size(objects.ui_preset_heading_label, WINDOW_WIDTH, ROW_HEIGHT);
    lv_obj_set_style_text_opa(objects.ui_preset_heading_label, LV_OPA_TRANSP, LV_PART_MAIN);

#ifdef HAS_WS349_UI
    if (ws349_active()) return;
#endif
    if (display_compact_buttons())
    {
        lv_obj_t* heading = objects.ui_preset_heading_label;
        lv_obj_remove_event_cb(heading, action_enable_skin_edit);
        lv_obj_add_event_cb(heading, preset_touched, LV_EVENT_PRESSED, NULL);
        display_bind_tap_hold(heading, 1, NULL, preset_touched, NULL);
    }
    lv_obj_t* window = display_create_box(objects.ui_touch_gesture_container, WINDOW_LEFT, ROW_TOP, WINDOW_WIDTH, ROW_HEIGHT);
    display_style_sunken(window);

    number_label = lv_label_create(window);
    display_main_style_text(number_label, &ui_font_48, COLOR_ACCENT);
    lv_obj_set_width(number_label, NUMBER_WIDTH);
    lv_obj_set_style_text_align(number_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_align(number_label, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t* line = display_create_box(window, NUMBER_WIDTH, 20, 1, ROW_HEIGHT - 40);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(line, lv_color_hex(COLOR_LINE), LV_PART_MAIN);

    name_label = lv_label_create(window);
    display_main_style_text(name_label, &ui_font_34, COLOR_TEXT);
    lv_label_set_long_mode(name_label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(name_label, NAME_WIDTH);
    lv_obj_align(name_label, LV_ALIGN_LEFT_MID, NUMBER_WIDTH + 16, 0);
}

static void create_chain(void)
{
    // out of sight, only its touch events are used
    lv_obj_set_y(objects.ui_bottom_panel_tonex, LV_VER_RES);

    chain = display_create_box(objects.ui_touch_gesture_container, 0, CHAIN_TOP, LV_HOR_RES, MAIN_CHAIN_HEIGHT);
    lv_obj_add_flag(chain, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(chain, draw_chain, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(chain, chain_touched, LV_EVENT_PRESSED, NULL);
    display_bind_tap_hold(chain, CHAIN_STAGES, chain_touched, chain_touched, NULL);
    lv_obj_add_event_cb(chain, chain_released, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(chain, chain_released, LV_EVENT_PRESS_LOST, NULL);
}

static void arrange_details(void)
{
    lv_coord_t left = WINDOW_LEFT + NUMBER_WIDTH + 16;

    display_details_init(&(lv_area_t){left, ROW_TOP, left + NAME_WIDTH - 1, ROW_TOP + ROW_HEIGHT - 1 - NOTE_MARGIN});
}

static void create_buttons(void)
{
    static const struct
    {
        const char* icon;
        const char* text;
        lv_event_cb_t callback;
    } Buttons[BUTTON_COUNT] =
    {
        {LV_SYMBOL_LIST, "List", list_clicked}, {LV_SYMBOL_PLAY, "Perform", perform_clicked}, {LV_SYMBOL_SETTINGS, "Settings", settings_clicked}
    };
    lv_coord_t width = LV_HOR_RES / BUTTON_COUNT;

    buttons = display_create_bar(objects.ui_touch_gesture_container, BUTTONS_TOP, BUTTON_HEIGHT, false);
    for (uint32_t index = 0; index < BUTTON_COUNT; index++)
    {
        lv_obj_t* tool = display_create_icon_tool(buttons, Buttons[index].icon, Buttons[index].text, index * width, width, BUTTON_HEIGHT,
            Buttons[index].callback);
        if (index > 0)
        {
            display_tool_add_line(tool);
        }
    }
}

void display_main_init(void)
{
#ifdef HAS_WS349_UI
    if (ws349_active())
    {
        arrange_preset();
        ws349_main_init();
        lv_obj_t* heading = objects.ui_preset_heading_label;
        // A slow swipe must not trigger the generated hold-to-edit action.
        lv_obj_remove_event_cb(heading, action_enable_skin_edit);
        bind_preset_swipe(heading);
        lv_obj_move_foreground(objects.ui_debug_text_area);
        lv_obj_move_foreground(objects.ui_entry_keyboard);
        return;
    }
#endif
    display_skin_tile(objects.screen1, &ui_img_leather);
    display_main_top_init();
    arrange_preset();
    create_chain();
    arrange_details();
    create_scenes();
    create_buttons();

    // these belong on top of everything new
    lv_obj_move_foreground(objects.ui_debug_text_area);
    lv_obj_move_foreground(objects.ui_entry_keyboard);

    lv_timer_create(refresh, REFRESH_PERIOD_MS, NULL);
    refresh_chain();
    refresh_preset();
    display_skin_list_warm();
    refresh_details();
}
