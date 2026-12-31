// Scenes on the main screen, the popup that saves, and the scenes on stage
#include <string.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "display_performance.h"
#include "fake_controller.h"
#include "tone_scenes.h"
#include "tonex_params.h"
#include "usb_comms.h"
#include "test_tools.h"
#include "tests.h"

#define ROW_Y           334
#define SAVE_X          726
#define STAGE_Y         288

static const int RowKeys[] = {89, 252, 415, 578};
static const int StageKeys[] = {106, 302, 498, 694};

static bool click_text(lv_obj_t* parent, const char* text)
{
    for (uint32_t index = 0; index < lv_obj_get_child_cnt(parent); index++)
    {
        lv_obj_t* child = lv_obj_get_child(parent, index);

        if (lv_obj_check_type(child, &lv_label_class) && (strcmp(lv_label_get_text(child), text) == 0))
        {
            click((child->coords.x1 + child->coords.x2) / 2, (child->coords.y1 + child->coords.y2) / 2);
            return true;
        }
        if (click_text(child, text))
        {
            return true;
        }
    }
    return false;
}

static int get_current(bool* is_changed)
{
    return tone_scenes_get_current((uint16_t)control_get_current_preset_index(), is_changed);
}

static int test_main_row(const char* directory)
{
    int failures = 0;
    bool is_changed;

    lv_obj_add_flag(objects.ui_usb_status_ok, LV_OBJ_FLAG_HIDDEN);
    hold(RowKeys[0], ROW_Y, 800);
    failures += check(get_current(&is_changed) < 0, "nothing is saved without the pedal");
    lv_obj_clear_flag(objects.ui_usb_status_ok, LV_OBJ_FLAG_HIDDEN);
    click(RowKeys[0], ROW_Y);
    save_screenshot(directory, "toast");
    failures += check(get_current(&is_changed) < 0, "tapping an empty scene saves nothing");
    fake_controller_set_loading(true);
    hold(RowKeys[0], ROW_Y, 800);
    failures += check(get_current(&is_changed) < 0, "nothing is saved while a tone is loading");
    fake_controller_set_loading(false);
    hold(RowKeys[0], ROW_Y, 800);
    failures += check((get_current(&is_changed) == 0) && !is_changed, "holding Rhythm on the main screen saves the tone");

    click(SAVE_X, ROW_Y);
    save_screenshot(directory, "save_popup");
    failures += check(click_text(lv_layer_top(), "Lead"), "Save asks where");
    failures += check((get_current(&is_changed) == 1) && (lv_obj_get_child_cnt(lv_layer_top()) == 0), "only the last one is in use, even if two are the same");

    usb_modify_parameter(TONEX_PARAM_MODEL_GAIN, 7);
    run_for(1000);
    save_screenshot(directory, "main_scene_changed");
    failures += check((get_current(&is_changed) == 1) && is_changed, "after a knob it is still Lead, but changed");
    click(SAVE_X, ROW_Y);
    click_text(lv_layer_top(), "Lead");
    failures += check((get_current(&is_changed) == 1) && !is_changed, "Lead can be saved again");
    click(RowKeys[0], ROW_Y);
    failures += check((get_current(&is_changed) == 0) && (fake_controller_param(TONEX_PARAM_MODEL_GAIN) == 0), "tapping Rhythm loads it");
    save_screenshot(directory, "main_scene");

    uint32_t preset = control_get_current_preset_order_index();
    swipe(RowKeys[2], RowKeys[1], ROW_Y);
    run_for(300);
    failures += check(control_get_current_preset_order_index() == preset + 1, "swiping over the scenes changes the preset");
    control_request_preset_index((uint8_t)preset);
    run_for(300);
    failures += check(get_current(&is_changed) == 0, "without using another scene");
    return failures;
}

static int test_boost(const char* directory)
{
    int failures = 0;
    float volume = fake_controller_param(TONEX_GLOBAL_MASTER_VOLUME);

    usb_modify_parameter(TONEX_GLOBAL_MASTER_VOLUME, -12);
    split_tap(RowKeys[3], ROW_Y);
    failures += check(fake_controller_param(TONEX_GLOBAL_MASTER_VOLUME) == -9, "Boost is louder");
    save_screenshot(directory, "main_boost");
    click(RowKeys[3], ROW_Y);
    failures += check(fake_controller_param(TONEX_GLOBAL_MASTER_VOLUME) == -12, "Boost returns to the old volume");
    hold(RowKeys[3], ROW_Y, 800);
    click(RowKeys[3], ROW_Y);
    failures += check(fake_controller_param(TONEX_GLOBAL_MASTER_VOLUME) == -6, "holding changes how much");
    click(RowKeys[3], ROW_Y);
    hold(RowKeys[3], ROW_Y, 800);
    hold(RowKeys[3], ROW_Y, 800);
    usb_modify_parameter(TONEX_GLOBAL_MASTER_VOLUME, volume);
    return failures;
}

static int test_stage_row(const char* directory)
{
    int failures = 0;
    bool is_changed;
    uint16_t preset = (uint16_t)control_get_current_preset_index();

    display_performance_open();
    run_for(300);
    hold(StageKeys[1], STAGE_Y, 900);
    failures += check((get_current(&is_changed) == 1) && !is_changed, "on stage, a long touch only chooses");
    hold(StageKeys[2], STAGE_Y, 900);
    failures += check(!tone_scenes_is_saved(preset, 2) && (lv_obj_get_child_cnt(lv_layer_top()) <= 1), "and never saves");
    run_for(4000);
    save_screenshot(directory, "performance_scenes");
    hold(400, 410, 800);
    failures += check(!display_performance_is_open(), "back on the main screen");
    return failures;
}

int test_save(const char* directory)
{
    int failures = 0;
    uint16_t preset = (uint16_t)control_get_current_preset_index();

    failures += test_main_row(directory);
    failures += test_boost(directory);
    failures += test_stage_row(directory);

    usb_modify_parameter(TONEX_PARAM_MODEL_GAIN, 0);
    tone_scenes_clear(preset);
    run_for(300);
    return failures;
}
