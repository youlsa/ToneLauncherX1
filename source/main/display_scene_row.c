#include "sdkconfig.h"


#include <stdint.h>
#include <stdlib.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "display.h"
#include "solo_boost.h"
#include "tone_scenes.h"
#include "tone_snapshot.h"
#include "tonex_params.h"
#include "usb_comms.h"
#include "display_dialog.h"
#include "display_korean.h"
#include "display_scene_card.h"
#include "display_scene_row.h"
#include "display_stage.h"
#include "display_ws349.h"
#include "display_widgets.h"

#define KEY_COUNT               (TONE_SCENE_COUNT + 1)
#define BOOST_KEY               TONE_SCENE_COUNT
#define KEY_GAP                 8
#define REFRESH_PERIOD_MS       100
#define CHANGED_DELAY           5           // refreshes. The values of a scene arrive one after the other
#define MAX_SWIPE               20          // further than that isn't a tap
#define STATUS_LENGTH           24

typedef struct
{
    tSceneCard cards[KEY_COUNT];
    lv_timer_t* timer;
    tSceneRowKind kind;
    uint8_t changed_count;
} tRow;

static const char* const SceneNames[TONE_SCENE_COUNT] = {"Rhythm", "Lead", "Solo"};

const char* display_scene_get_name(uint8_t scene)
{
    return (scene < TONE_SCENE_COUNT) ? SceneNames[scene] : "";
}

static uint8_t scene_to_save;
static uint16_t preset_to_save;
static lv_point_t press_point;

// which effects a scene switches on
static uint32_t get_effects(const float* values)
{
    static const struct
    {
        tStageId stage;
        uint16_t param;
    } Switches[] =
    {
        {STAGE_GATE, TONEX_PARAM_NOISE_GATE_ENABLE}, {STAGE_COMP, TONEX_PARAM_COMP_ENABLE}, {STAGE_AMP, TONEX_PARAM_MODEL_AMP_ENABLE},
        {STAGE_MOD, TONEX_PARAM_MODULATION_ENABLE}, {STAGE_DELAY, TONEX_PARAM_DELAY_ENABLE}, {STAGE_REVERB, TONEX_PARAM_REVERB_ENABLE}
    };

    // the EQ can't be switched off
    uint32_t effects = 1u << STAGE_EQ;
    for (uint32_t index = 0; index < sizeof(Switches) / sizeof(Switches[0]); index++)
    {
        effects |= (uint32_t)(values[Switches[index].param] > 0.5f) << Switches[index].stage;
    }
    effects |= (uint32_t)((int32_t)values[TONEX_PARAM_CABINET_TYPE] != TONEX_CABINET_DISABLED) << STAGE_CAB;
    return effects;
}

#ifdef HAS_WS349_UI
static void show_strip_row(tRow* row, uint16_t preset, int current)
{
    int count = row->kind == SCENE_ROW_SAVE ? TONE_SCENE_COUNT : KEY_COUNT;
    for (int i = 0; i < count; ++i)
    {
        tSceneCard* card = &row->cards[i];
        bool boost = i == BOOST_KEY;
        bool lit = boost ? solo_boost_is_on() : i == current;
        bool saved = boost || tone_scenes_is_saved(preset, i);
        uint32_t color = boost ? (lit ? 0xffbe57 : 0x352e24) :
                         lit ? 0x73efb0 : saved ? 0x232c31 : 0x171e22;
        if (lv_obj_get_style_bg_color(card->box, 0).full == lv_color_hex(color).full) continue;
        uint32_t ink = lit ? 0x092317 : boost ? 0xffc66b : saved ? COLOR_TEXT : 0x929fa8;
        lv_obj_set_style_bg_color(card->box, lv_color_hex(color), 0);
        lv_obj_set_style_text_color(card->name, lv_color_hex(ink), 0);
        if (boost) display_set_text(card->name, lit ? "Boost ON" : "Boost");
    }
}
#endif

static void show_scene(tRow* row, uint16_t preset, uint8_t scene, bool is_current, bool is_changed)
{
    static float values[TONEX_PARAM_LAST];      // too large for the stack
    tSceneCard* card = &row->cards[scene];
    char status[STATUS_LENGTH];

    if (!tone_scenes_get(preset, scene, values))
    {
        display_scene_card_show(card, CARD_EMPTY, ui_text("Empty"), 0);
        return;
    }

    if (is_changed)
    {
        lv_snprintf(status, sizeof(status), "%s", ui_text("Changed"));
    }
    else if (card->chips != NULL)
    {
        int tenths = (int)(values[TONEX_PARAM_MODEL_GAIN] * 10 + 0.5f);
        lv_snprintf(status, sizeof(status), "Gain %d.%d", tenths / 10, tenths % 10);
    }
    else
    {
        lv_snprintf(status, sizeof(status), "%s", ui_text(is_current ? "In use" : "Saved"));
    }
    display_scene_card_show(card, is_current ? CARD_LIT : CARD_READY, status, get_effects(values));
}

static void refresh_row(tRow* row)
{
    uint16_t preset = (uint16_t)control_get_current_preset_index();
    bool is_changed;
    int current = tone_scenes_get_current(preset, &is_changed);

#ifdef HAS_WS349_UI
    if (ws349_active() && row->kind != SCENE_ROW_EDIT)
    {
        show_strip_row(row, preset, current);
        return;
    }
#endif
    row->changed_count = is_changed ? LV_MIN(row->changed_count + 1, CHANGED_DELAY) : 0;
    is_changed = row->changed_count >= CHANGED_DELAY;
    for (uint8_t scene = 0; scene < TONE_SCENE_COUNT; scene++)
    {
        show_scene(row, preset, scene, scene == current, (scene == current) && is_changed);
    }

    if (row->kind != SCENE_ROW_SAVE)
    {
        char amount[12];
        lv_snprintf(amount, sizeof(amount), "+%d dB", solo_boost_get_amount());
        display_scene_card_show(&row->cards[BOOST_KEY], solo_boost_is_on() ? CARD_LIT : CARD_READY, amount, 0);
    }
}

static void refresh(lv_timer_t* timer)
{
    tRow* row = timer->user_data;
    lv_obj_t* screen = lv_obj_get_screen(row->cards[0].box);

    if ((screen == lv_scr_act()) || (screen == lv_layer_top()))
    {
        refresh_row(row);
    }
}

static bool save_scene(uint16_t preset, uint8_t scene)
{
    // without the pedal, there is no tone yet
    if (lv_obj_has_flag(objects.ui_usb_status_ok, LV_OBJ_FLAG_HIDDEN))
    {
        UI_ShowToast((char*)ui_text("Connect the pedal first"));
        return false;
    }

    // half of the last scene and half of the next
    if (tone_snapshot_is_restoring())
    {
        UI_ShowToast((char*)ui_text("The tone is still loading. Try again."));
        return false;
    }

    // the preset can change while the question is open
    if ((control_get_current_preset_index() != preset) || !tone_scenes_capture(preset, scene))
    {
        UI_ShowToast((char*)ui_text("Scene not saved"));
        return false;
    }
    control_request_save_scenes(preset);
    return true;
}

static void save_confirmed(void)
{
    save_scene(preset_to_save, scene_to_save);
}

static void use_key(uint8_t key, tSceneRowKind kind)
{
    uint16_t preset = (uint16_t)control_get_current_preset_index();

    if (key == BOOST_KEY)
    {
        if (!solo_boost_set(!solo_boost_is_on()))
        {
            UI_ShowToast((char*)ui_text("Volume is already at its maximum"));
        }
    }
    else if (tone_scenes_is_saved(preset, key))
    {
        usb_request_scene(preset, key);
    }
    else
    {
        UI_ShowToast((char*)ui_text((kind == SCENE_ROW_PICK) ? "Nothing saved here yet" : "Hold to save the current tone here"));
    }
}

// a swipe over the row changes the preset
static bool is_swipe(const tRow* row)
{
    lv_point_t point;

    lv_indev_get_point(lv_indev_get_act(), &point);
    return (row->kind == SCENE_ROW_EDIT) && ((abs(point.x - press_point.x) > MAX_SWIPE) || (abs(point.y - press_point.y) > MAX_SWIPE));
}

static void key_pressed(lv_event_t* e)
{
    lv_indev_get_point(lv_indev_get_act(), &press_point);
}

static void key_clicked(lv_event_t* e)
{
    tRow* row = lv_event_get_user_data(e);
    uint8_t key = (uint8_t)(uintptr_t)lv_obj_get_user_data(lv_event_get_target(e));

    if (is_swipe(row))
    {
        return;
    }
    if (row->kind == SCENE_ROW_SAVE)
    {
        display_dialog_close();
        if (display_dialog_check_preset())
        {
            save_scene((uint16_t)control_get_current_preset_index(), key);
        }
        return;
    }
    use_key(key, row->kind);
    refresh_row(row);
}

static void key_held(lv_event_t* e)
{
    tRow* row = lv_event_get_user_data(e);
    uint8_t key = (uint8_t)(uintptr_t)lv_obj_get_user_data(lv_event_get_target(e));

    if (is_swipe(row))
    {
        return;
    }
    if (key == BOOST_KEY)
    {
        solo_boost_next_amount();
        refresh_row(row);
        return;
    }

    scene_to_save = key;
    preset_to_save = (uint16_t)control_get_current_preset_index();
    if (tone_scenes_is_saved(preset_to_save, key))
    {
        display_confirm("Replace this scene?", "The saved tone is replaced by the current one.", "Save", CONFIRM_NORMAL, save_confirmed);
    }
    else
    {
        save_confirmed();
        refresh_row(row);
    }
}

static void row_deleted(lv_event_t* e)
{
    tRow* row = lv_event_get_user_data(e);

    lv_timer_del(row->timer);
    lv_mem_free(row);
}

static void create_card(tRow* row, lv_obj_t* parent, uint8_t index, const char* text, lv_coord_t width, lv_coord_t height)
{
    tSceneCard* card = &row->cards[index];
    bool can_hold = row->kind == SCENE_ROW_EDIT;

#ifdef HAS_WS349_UI
    if (ws349_active() && row->kind != SCENE_ROW_EDIT)
    {
        // One line leaves the whole card available as a touch target.
        card->box = display_create_box(parent, index * (width + KEY_GAP), 0, width, height);
        lv_obj_add_flag(card->box, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_opa(card->box, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(card->box, 9, 0);
        lv_obj_set_style_bg_color(card->box, lv_color_hex(0x455460), LV_STATE_PRESSED);
        card->name = display_create_label(card->box, text, COLOR_TEXT);
        lv_obj_set_style_text_font(card->name, &strip_small, 0);
        lv_obj_center(card->name);
        ws349_guard_button(card->box);
    }
    else
#endif
    {
        display_scene_card_create(card, parent, text, index * (width + KEY_GAP), width, height, index != BOOST_KEY);
    }
    lv_obj_set_user_data(card->box, (void*)(uintptr_t)index);
    lv_obj_add_event_cb(card->box, key_pressed, LV_EVENT_PRESSED, NULL);
    if (can_hold)
        display_bind_tap_hold(card->box, 1, key_clicked, key_held, row);
    else
    {
        lv_obj_add_flag(card->box, DISPLAY_TAP_TARGET);
        lv_obj_add_event_cb(card->box, key_clicked, LV_EVENT_CLICKED, row);
    }
}

lv_obj_t* display_scene_row_create(lv_obj_t* parent, const lv_area_t* area, tSceneRowKind kind)
{
    lv_coord_t width = lv_area_get_width(area);
    lv_coord_t height = lv_area_get_height(area);
    lv_obj_t* box = display_create_box(parent, area->x1, area->y1, width, height);
    lv_coord_t count = (kind == SCENE_ROW_SAVE) ? TONE_SCENE_COUNT : KEY_COUNT;
    lv_coord_t key_width = (width - (count - 1) * KEY_GAP) / count;
    tRow* row = lv_mem_alloc(sizeof(tRow));

    LV_ASSERT_MALLOC(row);
    *row = (tRow){.kind = kind};
    lv_obj_add_flag(box, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    for (uint8_t scene = 0; scene < TONE_SCENE_COUNT; scene++)
    {
        create_card(row, box, scene, SceneNames[scene], key_width, height);
    }
    if (kind != SCENE_ROW_SAVE)
    {
        create_card(row, box, BOOST_KEY, "Boost", key_width, height);
    }
    lv_obj_add_event_cb(box, row_deleted, LV_EVENT_DELETE, row);

    row->timer = lv_timer_create(refresh, REFRESH_PERIOD_MS, row);
    refresh_row(row);
    return box;
}
