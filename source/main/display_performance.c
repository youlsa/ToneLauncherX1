#include "sdkconfig.h"


#include <math.h>
#include <stdbool.h>
#include <string.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "setlist.h"
#include "usb_comms.h"
#include "tonex_params.h"
#include "display_korean.h"
#include "display_lock.h"
#include "display_ws349.h"
#include "display_param.h"
#include "display_setlist.h"
#include "display_tool.h"
#include "display_widgets.h"
#include "display_performance.h"
#include "display_scene_row.h"
#include "fonts/ui_fonts.h"

#define REFRESH_PERIOD_MS       100
#define NO_PRESET               UINT32_MAX
#define SIDE_BUTTON_WIDTH       300
#define EXIT_BUTTON_WIDTH       200
#define BUTTON_HEIGHT           120
#define CORNER_WIDTH            160
#define SCENES_TOP              228
#define SONG_TOP                68
#define SONG_WIDTH              250         // left and right of the number
#define BPM_WIDTH               95          // between the position and the number
#define NO_POSITION             -2

static lv_obj_t* overlay = NULL;
static lv_obj_t* number_label;
static lv_obj_t* name_label;
static lv_obj_t* setlist_button;
static lv_obj_t* position_label;
static lv_obj_t* title_label;       // NULL on the 3.49-inch strip, there is no room
static lv_obj_t* bpm_label;         // NULL there too
static lv_obj_t* next_label;
static lv_timer_t* refresh_timer;
static uint32_t shown_index;
static char shown_name[MAX_PRESET_NAME_LENGTH];
static int shown_position;
static uint32_t shown_version;

static void show_title(const char* title)
{
    if (title_label != NULL)
    {
        lv_label_set_text(title_label, title);
    }
}

// of the pedal, so it also shows that the tempo of the song has arrived
static void refresh_bpm(void)
{
    char text[16] = "";
    float bpm;

    if (bpm_label == NULL)
    {
        return;
    }
    if (setlist_is_started() && display_param_get(TONEX_GLOBAL_BPM, &bpm) && (bpm >= SETLIST_BPM_MIN))
    {
        lv_snprintf(text, sizeof(text), "%d BPM", (int)lroundf(bpm));
    }
    display_set_text(bpm_label, text);
}

// where the show is, and what comes next
static void refresh_setlist(void)
{
    int position = setlist_is_started() ? setlist_get_position() : NO_POSITION;
    uint32_t version = setlist_get_version();
    tSetlistSong song;

    if ((position == shown_position) && (version == shown_version))
    {
        return;
    }

    shown_position = position;
    shown_version = version;
    display_tool_set_lit(setlist_button, position != NO_POSITION);
    if (position == NO_POSITION)
    {
        lv_label_set_text(position_label, "");
        show_title("");
        lv_label_set_text(next_label, "");
        return;
    }

    lv_label_set_text_fmt(position_label, "%d / %d", position + 1, setlist_get_count());
    show_title(setlist_get_song((uint8_t)position, &song) ? song.title : "");
    if (setlist_peek_next_song(control_get_config_item_int(CONFIG_ITEM_LOOP_AROUND), &song))
    {
        char name[MAX_PRESET_NAME_LENGTH];

        control_get_preset_name(song.preset, name);
#ifdef HAS_WS349_UI
        if (ws349_active()) lv_label_set_text_fmt(next_label, "%s  %s", ui_text("Next"), (song.title[0] != 0) ? song.title : name);
        else
#endif
            lv_label_set_text_fmt(next_label, "%s\n%s", ui_text("Next"), (song.title[0] != 0) ? song.title : name);
    }
    else
    {
        lv_label_set_text(next_label, ui_text("Last one"));
    }
}

// the preset can also be changed by footswitch, MIDI or the pedal, so this follows the current state
static void refresh(lv_timer_t* timer)
{
#ifdef HAS_WS349_UI
    int previous_position = shown_position;
#endif
    refresh_setlist();
    refresh_bpm();

    char name[MAX_PRESET_NAME_LENGTH];
    uint32_t index = control_get_current_preset_order_index();

    control_get_preset_name((uint8_t)control_get_current_preset_index(), name);

    bool unchanged = index == shown_index && strcmp(name, shown_name) == 0;
#ifdef HAS_WS349_UI
    if (ws349_active() && previous_position != shown_position) unchanged = false;
#endif
    if (unchanged)
    {
        return;
    }

    shown_index = index;
    memcpy((void*)shown_name, (void*)name, sizeof(shown_name));
    lv_label_set_text_fmt(number_label, "%d", (int)index + usb_get_first_preset_index_for_connected_modeller());

#ifdef HAS_WS349_UI
    if (ws349_active())
    {
        bool playing = shown_position != NO_POSITION;
        bool wide = strlen(lv_label_get_text(number_label)) > 2;
        int left = wide ? 184 : 160;
        lv_obj_set_width(number_label, strip_x(left - 98));
        static const lv_font_t* const sizes[] = {&strip_large, &strip_small};
        int height = strip_y(playing ? 34 : 58);
        display_fit_text(name_label, name, sizes, 2, strip_x(544-left), height);
        lv_obj_set_pos(name_label, strip_x(left), strip_y(6) + (height - lv_obj_get_style_height(name_label, 0))/2);
        lv_obj_set_x(position_label, strip_x(left));
        lv_obj_set_x(next_label, strip_x(left + 85));
        lv_obj_set_width(next_label, strip_x(544 - left - 85));
        return;
    }
#endif
    static const lv_font_t* const Fonts[] = {&ui_font_48, &ui_font_34};
    display_fit_text(name_label, name, Fonts, sizeof(Fonts) / sizeof(Fonts[0]), LV_HOR_RES - 2 * SCREEN_MARGIN, ui_font_48.line_height);
}

static void previous_clicked(lv_event_t* e)
{
    control_request_preset_down();
}

static void next_clicked(lv_event_t* e)
{
    control_request_preset_up();
}

static void exit_clicked(lv_event_t* e)
{
    // needs a long press, see below
}

static void exit_long_pressed(lv_event_t* e)
{
    if (overlay != NULL)
    {
        lv_timer_del(refresh_timer);
        lv_obj_del_async(overlay);
        overlay = NULL;
        // the footswitches go through all presets again
        setlist_stop();

        // or the finger would press the button of the main screen below
        lv_indev_wait_release(lv_indev_get_act());
    }
}

static void setlist_clicked(lv_event_t* e)
{
    display_setlist_open();
}

static void lock_clicked(lv_event_t* e)
{
    display_lock_open(objects.screen1, BUTTON_HEIGHT);
}

// left and right of the large number
static void create_corners(void)
{
    lv_coord_t right = LV_HOR_RES - 2 * SCREEN_MARGIN;

    setlist_button = display_create_tool(overlay, LV_SYMBOL_LIST, "Setlist", 0, CORNER_WIDTH, BAR_HEIGHT, setlist_clicked);
    display_create_tool(overlay, "", "Lock", right - CORNER_WIDTH, CORNER_WIDTH, BAR_HEIGHT, lock_clicked);

    position_label = lv_label_create(overlay);
    lv_obj_set_pos(position_label, 0, SONG_TOP);
    lv_obj_set_width(position_label, CORNER_WIDTH);
    lv_obj_set_style_text_align(position_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_font(position_label, &ui_font_34, LV_PART_MAIN);
    lv_obj_set_style_text_color(position_label, lv_color_hex(COLOR_TEXT), LV_PART_MAIN);

    bpm_label = display_create_label(overlay, "", COLOR_SOFT);
    lv_obj_set_style_text_font(bpm_label, &ui_font_korean_20, LV_PART_MAIN);
    lv_obj_set_width(bpm_label, BPM_WIDTH);
    lv_obj_set_pos(bpm_label, CORNER_WIDTH, SONG_TOP + (ui_font_34.line_height - ui_font_korean_20.line_height) / 2);

    title_label = display_create_label(overlay, "", COLOR_ACCENT);
    lv_label_set_long_mode(title_label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title_label, &ui_font_korean_20, LV_PART_MAIN);
    lv_obj_set_size(title_label, SONG_WIDTH, 2 * ui_font_korean_20.line_height);
    lv_obj_set_pos(title_label, SCREEN_MARGIN, SONG_TOP + ui_font_34.line_height + 6);

    next_label = display_create_label(overlay, "", COLOR_SOFT);
    // titles can have any letter, and only this size has them all
    lv_obj_set_style_text_font(next_label, &ui_font_korean_20, LV_PART_MAIN);
    lv_label_set_long_mode(next_label, LV_LABEL_LONG_DOT);
    lv_obj_set_size(next_label, SONG_WIDTH, 3 * ui_font_korean_24.line_height);
    lv_obj_set_pos(next_label, right - SONG_WIDTH, SONG_TOP);
    lv_obj_set_style_text_align(next_label, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
}

bool display_performance_is_open(void)
{
    return overlay != NULL;
}

#ifdef HAS_WS349_UI
static void strip_side(int x, const char* text, const char* symbol, lv_event_cb_t action)
{
    lv_obj_t* key = ws349_key(overlay, x, 6, 82, 160, text, action);
    lv_obj_set_style_bg_color(key, lv_color_hex(0x213545), 0);
    lv_obj_align(lv_obj_get_child(key, 0), LV_ALIGN_CENTER, 0, strip_y(22));
    lv_obj_t* arrow = display_create_label(key, symbol, 0xdbf0ff);
    lv_obj_set_style_text_font(arrow, &strip_large, 0);
    lv_obj_align(arrow, LV_ALIGN_CENTER, 0, -strip_y(14));
    ws349_guard_button(key);
}

static void create_strip(void)
{
    title_label = NULL;
    bpm_label = NULL;
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_hex(0x0b1013), 0);
    strip_side(6, "Previous", LV_SYMBOL_LEFT, previous_clicked);
    strip_side(552, "Next", LV_SYMBOL_RIGHT, next_clicked);

    number_label = display_create_label(overlay, "", 0x72f2b0);
    lv_obj_set_style_text_font(number_label, &strip_digits, 0);
    lv_obj_set_style_text_align(number_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(number_label, strip_x(94), strip_y(35) - strip_digits.line_height/2);
    name_label = display_create_label(overlay, "", COLOR_TEXT);
    lv_label_set_long_mode(name_label, LV_LABEL_LONG_DOT);
    position_label = display_create_label(overlay, "", 0x80c4f8);
    next_label = display_create_label(overlay, "", 0xb8c9d1);
    lv_obj_set_style_text_font(position_label, &strip_small, 0);
    lv_obj_set_style_text_font(next_label, &strip_compact, 0);   // it has all letters
    lv_obj_set_y(position_label, strip_y(41));
    lv_obj_set_y(next_label, strip_y(41) + strip_small.line_height - strip_compact.line_height - 3);
    lv_label_set_long_mode(next_label, LV_LABEL_LONG_DOT);
    lv_obj_set_height(next_label, strip_compact.line_height);

    lv_area_t area = {strip_x(94), strip_y(70), strip_x(546)-1, strip_y(116)-1};
    display_scene_row_create(overlay, &area, SCENE_ROW_PICK);
    setlist_button = ws349_key(overlay, 94, 122, 128, 44, "Setlist", setlist_clicked);
    ws349_guard_button(setlist_button);
    ws349_guard_button(ws349_key(overlay, 228, 122, 128, 44, "Lock", lock_clicked));
    lv_obj_t* exit = ws349_key(overlay, 362, 122, 184, 44, "Hold to exit", exit_clicked);
    ws349_hold_key(exit, exit_long_pressed);
}
#endif

static void create_standard(void)
{
    number_label = lv_label_create(overlay);
    lv_obj_set_style_text_font(number_label, &ui_font_digits_160, LV_PART_MAIN);
    lv_obj_set_style_text_color(number_label, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    lv_obj_align(number_label, LV_ALIGN_TOP_MID, 0, 0);

    name_label = lv_label_create(overlay);
    lv_obj_set_width(name_label, lv_pct(100));
    lv_label_set_long_mode(name_label, LV_LABEL_LONG_DOT);
    lv_obj_set_height(name_label, ui_font_48.line_height);
    lv_obj_set_style_text_align(name_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_font(name_label, &ui_font_48, LV_PART_MAIN);
    lv_obj_set_style_text_color(name_label, lv_color_hex(COLOR_TEXT), LV_PART_MAIN);
    lv_obj_align(name_label, LV_ALIGN_TOP_MID, 0, 162);

    create_corners();
    display_scene_row_create(overlay, &(lv_area_t){0, SCENES_TOP, LV_HOR_RES - 2 * SCREEN_MARGIN - 1, SCENES_TOP + SCENE_ROW_HEIGHT - 1},
        SCENE_ROW_PICK);

    lv_obj_t* bar = display_create_bar(overlay, LV_VER_RES - BUTTON_HEIGHT - SCREEN_MARGIN, BUTTON_HEIGHT, false);
    lv_obj_set_x(bar, -SCREEN_MARGIN);
    lv_obj_t* previous = display_create_icon_tool(bar, LV_SYMBOL_PREV, "Previous", 0, SIDE_BUTTON_WIDTH, BUTTON_HEIGHT, previous_clicked);
    lv_obj_t* exit = display_create_icon_tool(bar, LV_SYMBOL_CLOSE, "Hold to exit", SIDE_BUTTON_WIDTH, EXIT_BUTTON_WIDTH, BUTTON_HEIGHT, exit_clicked);
    display_tool_add_line(exit);
    lv_obj_set_style_text_color(lv_obj_get_child(exit, 0), lv_color_hex(COLOR_MUTED), LV_PART_MAIN);
    lv_obj_set_style_text_color(lv_obj_get_child(exit, 1), lv_color_hex(COLOR_MUTED), LV_PART_MAIN);
    lv_obj_t* next = display_create_icon_tool(bar, LV_SYMBOL_NEXT, "Next", SIDE_BUTTON_WIDTH + EXIT_BUTTON_WIDTH, SIDE_BUTTON_WIDTH, BUTTON_HEIGHT,
        next_clicked);
    display_tool_add_line(next);
    if (display_compact_buttons())
    {
        display_guard_button(previous);
        display_guard_button(next);
        display_hold_key(exit, exit_long_pressed, 5);
    }
    else lv_obj_add_event_cb(exit, exit_long_pressed, LV_EVENT_LONG_PRESSED, NULL);
}

void display_performance_open(void)
{
    if (overlay != NULL)
    {
        return;
    }

    overlay = display_create_overlay(objects.screen1);
    lv_obj_set_style_bg_color(overlay, lv_color_black(), LV_PART_MAIN);

#ifdef HAS_WS349_UI
    if (ws349_active()) create_strip();
    else
#endif
        create_standard();

    shown_index = NO_PRESET;
    shown_position = NO_POSITION - 1;
    refresh_timer = lv_timer_create(refresh, REFRESH_PERIOD_MS, NULL);
    refresh(NULL);
}
