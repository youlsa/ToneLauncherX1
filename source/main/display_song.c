#include "sdkconfig.h"


#include <string.h>
#include "lvgl.h"
#include "control.h"
#include "tonex_params.h"
#include "display_dialog.h"
#include "display_korean.h"
#include "display_scene_row.h"
#include "display_song.h"
#include "display_text_editor.h"
#include "display_widgets.h"

#define ROW_HEIGHT          56
#define ROW_GAP             8
#define ROW_WIDTH           (DIALOG_WIDTH - 2 * DIALOG_PADDING)
#define SCENE_KEYS          (SETLIST_SCENES + 1)        // the first one leaves the tone as it is
#define SCENE_WIDTH         ((ROW_WIDTH - (SCENE_KEYS - 1) * ROW_GAP) / SCENE_KEYS)
#define STEP_WIDTH          64
#define BPM_WIDTH           (2 * SCENE_WIDTH - 2 * STEP_WIDTH - ROW_GAP)       // with its two keys as wide as two scenes
#define LARGE_STEP          5                           // while a key is held
#define TEXT_LENGTH         32
#define TITLE_PADDING       20

static tSetlistSong song;
static uint8_t song_index;
static uint32_t opened_version;
static bool is_changed;
static void (*changed_callback)(void);
static lv_obj_t* scene_keys[SCENE_KEYS];
static lv_obj_t* off_key;
static lv_obj_t* bpm_label;
static lv_obj_t* title_label;
static lv_obj_t* popup;

void display_song_describe(const tSetlistSong* described, char* text, size_t size)
{
    const char* scene = (described->scene > 0) ? display_scene_get_name(described->scene - 1) : "";

    text[0] = 0;
    if (described->bpm > 0)
    {
        lv_snprintf(text, size, "%s%s%d BPM", scene, (described->scene > 0) ? "  \xC2\xB7  " : "", described->bpm);
    }
    else
    {
        lv_snprintf(text, size, "%s", scene);
    }
}

static void show_values(void)
{
    lv_label_set_text(title_label, (song.title[0] != 0) ? song.title : ui_text("Write a song title"));
    for (uint8_t key = 0; key < SCENE_KEYS; key++)
    {
        display_style_lit(scene_keys[key], key == song.scene);
    }
    display_style_lit(off_key, song.bpm == 0);
    if (song.bpm > 0)
    {
        lv_label_set_text_fmt(bpm_label, "%d", song.bpm);
    }
    else
    {
        lv_label_set_text(bpm_label, "-");
    }
}

static void change(uint8_t scene, uint8_t bpm)
{
    song.scene = scene;
    song.bpm = bpm;
    is_changed = true;
    show_values();
}

static void scene_clicked(lv_event_t* e)
{
    change((uint8_t)(uintptr_t)lv_obj_get_user_data(lv_event_get_target(e)), song.bpm);
}

static uint8_t get_current_bpm(void)
{
    tModellerParameter* params;
    int bpm = 120;

    if (tonex_params_get_locked_access(&params) == ESP_OK)
    {
        bpm = (int)(params[TONEX_GLOBAL_BPM].Value + 0.5f);
        tonex_params_release_locked_access();
    }
    return (uint8_t)LV_CLAMP(SETLIST_BPM_MIN, bpm, SETLIST_BPM_MAX);
}

static void off_clicked(lv_event_t* e)
{
    change(song.scene, 0);
}

static void current_clicked(lv_event_t* e)
{
    change(song.scene, get_current_bpm());
}

static void step_bpm(lv_event_t* e)
{
    int direction = (int)(intptr_t)lv_event_get_user_data(e);
    int step = (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED_REPEAT) ? LARGE_STEP : 1;

    if (song.bpm == 0)
    {
        change(song.scene, get_current_bpm());
        return;
    }
    change(song.scene, (uint8_t)LV_CLAMP(SETLIST_BPM_MIN, song.bpm + direction * step, SETLIST_BPM_MAX));
}

static void title_written(const char* title)
{
    lv_snprintf(song.title, sizeof(song.title), "%s", title);
    is_changed = true;
    show_values();
}

static void title_clicked(lv_event_t* e)
{
    display_text_editor_open(popup, "Song title", song.title, sizeof(song.title) - 1, title_written);
}

static void done_clicked(lv_event_t* e)
{
    display_dialog_close();
    if (!is_changed)
    {
        return;
    }
    if (setlist_get_version() != opened_version)
    {
        // on the web page: this can be another song now
        display_toast(ui_text("The setlist was changed. Try again."));
        return;
    }
    setlist_set_song(song_index, &song);
    changed_callback();
}

static lv_obj_t* create_key(lv_obj_t* row, const char* text, lv_coord_t x, lv_coord_t width, lv_event_cb_t callback)
{
    lv_obj_t* key = display_create_button(row, text, width, ROW_HEIGHT, callback);

    lv_obj_set_pos(key, x, 0);
    lv_obj_set_style_text_font(lv_obj_get_child(key, 0), &ui_font_korean_20, LV_PART_MAIN);
    return key;
}

static lv_obj_t* create_row(lv_obj_t* card)
{
    lv_obj_t* box = display_create_box(card, 0, 0, DIALOG_WIDTH, ROW_HEIGHT + 2 * ROW_GAP);

    return display_create_box(box, DIALOG_PADDING, 0, ROW_WIDTH, ROW_HEIGHT);
}

static void create_step_key(lv_obj_t* row, const char* symbol, lv_coord_t x, int direction)
{
    lv_obj_t* key = create_key(row, symbol, x, STEP_WIDTH, display_dialog_close_clicked);

    // not when it is let go after it was held
    lv_obj_remove_event_cb(key, display_dialog_close_clicked);
    lv_obj_add_event_cb(key, step_bpm, LV_EVENT_SHORT_CLICKED, (void*)(intptr_t)direction);
    lv_obj_add_event_cb(key, step_bpm, LV_EVENT_LONG_PRESSED_REPEAT, (void*)(intptr_t)direction);
}

static void create_title_row(lv_obj_t* card)
{
    lv_obj_t* key = display_create_button(create_row(card), "", ROW_WIDTH, ROW_HEIGHT, title_clicked);

    title_label = lv_obj_get_child(key, 0);
    lv_obj_set_style_text_font(title_label, &ui_font_korean_20, LV_PART_MAIN);
    lv_label_set_long_mode(title_label, LV_LABEL_LONG_DOT);
    lv_obj_set_size(title_label, ROW_WIDTH - 2 * TITLE_PADDING, ui_font_korean_20.line_height);
    lv_obj_align(title_label, LV_ALIGN_LEFT_MID, TITLE_PADDING, 0);
}

static void create_bpm_row(lv_obj_t* row)
{
    lv_coord_t x = SCENE_WIDTH + ROW_GAP;

    off_key = create_key(row, "Keep BPM", 0, SCENE_WIDTH, off_clicked);
    create_step_key(row, LV_SYMBOL_MINUS, x, -1);
    x += STEP_WIDTH + ROW_GAP;
    lv_obj_t* box = display_create_box(row, x, 0, BPM_WIDTH, ROW_HEIGHT);
    bpm_label = lv_label_create(box);
    lv_obj_set_style_text_font(bpm_label, &ui_font_34, LV_PART_MAIN);
    lv_obj_set_style_text_color(bpm_label, lv_color_hex(COLOR_TEXT), LV_PART_MAIN);
    lv_obj_center(bpm_label);
    x += BPM_WIDTH + ROW_GAP;
    create_step_key(row, LV_SYMBOL_PLUS, x, 1);
    x += STEP_WIDTH + ROW_GAP;
    create_key(row, "Get BPM", x, SCENE_WIDTH, current_clicked);
}

void display_song_open(uint8_t index, void (*on_changed)(void))
{
    char name[MAX_PRESET_NAME_LENGTH];
    char title[TEXT_LENGTH + MAX_PRESET_NAME_LENGTH];
    uint32_t version = setlist_get_version();
    lv_obj_t* card = setlist_get_song(index, &song) ? display_dialog_create() : NULL;

    if (card == NULL)
    {
        return;
    }

    popup = lv_obj_get_parent(card);
    song_index = index;
    opened_version = version;
    is_changed = false;
    changed_callback = on_changed;
    control_get_preset_name(song.preset, name);
    lv_snprintf(title, sizeof(title), "%d. %s", index + 1, name);
    lv_obj_t* heading = display_create_box(card, 0, 0, DIALOG_WIDTH, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(heading, DIALOG_PADDING, LV_PART_MAIN);
    lv_obj_t* label = display_create_label(heading, title, COLOR_TEXT);
    display_style_title(label);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(label, ROW_WIDTH);
    lv_obj_set_height(label, ui_font_korean_24.line_height);
    create_title_row(card);

    lv_obj_t* row = create_row(card);
    for (uint8_t key = 0; key < SCENE_KEYS; key++)
    {
        scene_keys[key] = create_key(row, (key == 0) ? "Keep scene" : display_scene_get_name(key - 1), key * (SCENE_WIDTH + ROW_GAP), SCENE_WIDTH,
            scene_clicked);
        lv_obj_set_user_data(scene_keys[key], (void*)(uintptr_t)key);
    }
    create_bpm_row(create_row(card));
    display_dialog_style_quiet(display_create_button(card, "Done", DIALOG_WIDTH, DIALOG_BUTTON_HEIGHT, done_clicked));
    show_values();
}
