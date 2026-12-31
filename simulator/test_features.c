#include <stdio.h>
#include "esp_err.h"
#include "lvgl.h"
#include "control.h"
#include "display_dialog.h"
#include "display_help.h"
#include "display_knob_zoom.h"
#include "display_mic_field.h"
#include "display_skin_list.h"
#include "fake_controller.h"
#include "screens.h"
#include "test_tools.h"
#include "sim_screen.h"
#include "display_performance.h"
#include "tone_backup.h"
#include "tone_memory.h"
#include "tone_sync.h"
#include "tests.h"
#include "tone_scenes.h"
#include "tonex_params.h"
#include "usb_comms.h"

int fake_heap_failures = 0;

// the pictures of the amps and the speaker together are too large for the board
static int test_little_memory(void)
{
    int failures = 0;

    click(718, 30);
    display_skin_list_open();
    run_for(300);
    failures += check(!display_skin_list_release(), "an open list of pictures keeps its memory");
    click(718, 30);
    run_for(300);
    failures += check(!display_skin_list_is_open() && display_mic_field_release(), "the speaker can give its memory away");

    fake_heap_failures = 1;
    click(550, 365);
    run_for(300);
    failures += check((fake_heap_failures == 0) && !display_skin_list_release(), "without memory for the speaker, the list gives its own");
    failures += check(is_screen_complete(), "and the speaker is drawn again");
    failures += check(display_mic_field_release(), "with its picture");
    run_for(300);

    click(718, 30);
    fake_heap_failures = 1;
    display_skin_list_open();
    run_for(300);
    failures += check((fake_heap_failures == 0) && !display_mic_field_release(), "and the other way round");
    click(718, 30);
    run_for(300);
    click(550, 365);
    run_for(300);
    return failures;
}

static int test_mics(const char* directory)
{
    int failures = 0;

    lv_tabview_set_act(objects.ui_settings_tab_view, 2, LV_ANIM_OFF);
    run_for(300);
    click(550, 365);
    save_screenshot(directory, "mics_notice");
    click(290, 415);
    run_for(200);
    failures += check(fake_controller_param(TONEX_PARAM_CABINET_TYPE) == TONEX_CABINET_VIR, "the button selects the VIR cabinet");
    failures += test_little_memory();
    save_screenshot(directory, "mics");

    drag(347, 175, 290);
    run_for(600);
    failures += check((fake_controller_param(TONEX_PARAM_VIR_MIC_1_Z) > 4) && (fake_controller_param(TONEX_PARAM_VIR_MIC_1_X) > 7), "dragging moves the nearest mic");
    failures += check(fake_controller_param(TONEX_PARAM_VIR_MIC_2_Z) == 5, "the other mic stays");
    click(684, 130);
    run_for(200);
    failures += check(fake_controller_param(TONEX_PARAM_VIR_MIC_1) == 1, "the button selects the next mic type");
    save_screenshot(directory, "mics_moved");
    failures += check(is_screen_complete(), "moving a mic leaves nothing behind");
    click(684, 130);
    run_for(200);
    save_screenshot(directory, "mics_ribbon");

    // mic 2 is in front. From its place to the corners, the field starts at 12, 72
    click(684, 130);
    drag_to(340, 293, 536, 229);
    save_screenshot(directory, "mics_right_corner");
    failures += check((fake_controller_param(TONEX_PARAM_VIR_MIC_2_X) > 9) && (fake_controller_param(TONEX_PARAM_VIR_MIC_2_Z) < 1), "a mic gets to the right corner");
    drag_to(536, 229, 40, 319);
    save_screenshot(directory, "mics_left_corner");
    failures += check((fake_controller_param(TONEX_PARAM_VIR_MIC_2_X) < 1) && (fake_controller_param(TONEX_PARAM_VIR_MIC_2_Z) > 9), "a mic gets to the left corner");
    failures += check(is_screen_complete(), "a long way leaves nothing behind");
    drag_to(40, 319, 251, 439);
    save_screenshot(directory, "mics_front_corner");
    failures += check((fake_controller_param(TONEX_PARAM_VIR_MIC_2_X) > 9) && (fake_controller_param(TONEX_PARAM_VIR_MIC_2_Z) > 9), "a mic gets to the front corner");
    click(718, 30);
    return failures;
}

static int test_pedal_switches(const char* directory)
{
    int failures = 0;

    lv_tabview_set_act(objects.ui_settings_tab_view, 5, LV_ANIM_OFF);
    run_for(300);
    save_screenshot(directory, "switches_delay");
    click(100, 340);
    failures += check((lv_dropdown_get_selected(objects.ui_delay_model_dropdown) == 1) || (lv_dropdown_get_selected(objects.ui_modulation_model_dropdown) == 1),
        "a touch on the model changes it");
    click(480, 340);
    run_for(200);
    save_screenshot(directory, "switches_delay_moved");
    click(480, 340);
    click(100, 340);

    lv_tabview_set_act(objects.ui_settings_tab_view, 6, LV_ANIM_OFF);
    run_for(300);
    for (int button = 5; button >= 0; button--)
    {
        click(24 + 27 + 54 * button, 340);
        failures += check(lv_dropdown_get_selected(objects.ui_reverb_model_dropdown) == button, "each model of the reverb has a button");
        if (button == 4)
        {
            save_screenshot(directory, "switches_reverb");
        }
    }
    click(628, 340);
    failures += check(lv_obj_has_state(objects.ui_reverb_post_switch, LV_STATE_CHECKED), "the toggle moves the reverb to the end");
    run_for(200);
    save_screenshot(directory, "switches_reverb_last");
    click(628, 340);
    failures += check(!lv_obj_has_state(objects.ui_reverb_post_switch, LV_STATE_CHECKED), "and back");
    lv_dropdown_set_selected(objects.ui_reverb_model_dropdown, 3);
    lv_obj_add_state(objects.ui_reverb_post_switch, LV_STATE_CHECKED);
    run_for(200);
    save_screenshot(directory, "switches_reverb_pedal");
    lv_dropdown_set_selected(objects.ui_reverb_model_dropdown, 0);
    lv_obj_clear_state(objects.ui_reverb_post_switch, LV_STATE_CHECKED);
    return failures;
}

static int test_open_list(const char* directory)
{
    int failures = 0;

    lv_tabview_set_act(objects.ui_settings_tab_view, 2, LV_ANIM_OFF);
    run_for(300);
    click(320, 350);
    save_screenshot(directory, "open_list");
    failures += check(lv_dropdown_is_open(objects.ui_cabinet_model_dropdown), "touching the plate opens the list");
    click(320, 350);
    run_for(300);
    return failures;
}

static bool is_popup_inside(void)
{
    lv_obj_t* card = lv_obj_get_child(lv_obj_get_child(lv_layer_top(), 0), 0);

    return (card->coords.y1 >= 0) && (card->coords.y2 < LV_VER_RES);
}

// the middle of a line of the open popup
static void click_popup_row(uint32_t row, int x)
{
    lv_obj_t* card = lv_obj_get_child(lv_obj_get_child(lv_layer_top(), 0), 0);
    lv_area_t* area = &lv_obj_get_child(card, row)->coords;

    click(x, (area->y1 + area->y2) / 2);
    run_for(200);
}

static int test_backup(const char* directory)
{
    int failures = 0;

    lv_tabview_set_act(objects.ui_settings_tab_view, HELP_GLOBAL - HELP_FIRST_TAB, LV_ANIM_OFF);
    run_for(200);
    uint32_t requests = fake_controller_backup_requests();
    click(250, 450);
    click_popup_row(1, 540);
    save_screenshot(directory, "no_backup");
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 0, "without a backup, there is only a message");
    run_for(4000);
    click(250, 450);
    if (sim_compact)
    {
        lv_obj_t* card = lv_obj_get_child(lv_obj_get_child(lv_layer_top(), 0), 0);
        lv_area_t area = lv_obj_get_child(card, 1)->coords;
        interrupted_click(200, (area.y1 + area.y2) / 2, 100, 100);
        failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 1, "backup prompt survives a broken tap on the previous dialog");
        if (lv_obj_get_child_cnt(lv_layer_top()) == 0)
            return failures;
    }
    else
        click_popup_row(1, 200);
    save_screenshot(directory, "backup_question");
    failures += check(fake_controller_backup_requests() == requests, "a backup asks first");
    click_popup_row(1, 540);
    failures += check(fake_controller_backup_requests() == requests + 1, "then it starts");
    return failures;
}

// as if the preset was changed without the controller
static void ask(uint16_t preset, tToneMemoryResult question)
{
    tone_memory_reset();
    tone_memory_preset_loaded(preset, "A");
    tone_memory_keep_pedal(preset);
    tone_memory_reset();
    tone_memory_preset_loaded(preset, "A");
    tone_memory_ask(question);
}

static int test_tone_sync(const char* directory)
{
    int failures = 0;
    uint16_t preset = (uint16_t)control_get_current_preset_index();
    float old_values[] = {fake_controller_param(TONEX_PARAM_EQ_BASS_FREQ), fake_controller_param(TONEX_PARAM_EQ_MID_FREQ), fake_controller_param(TONEX_PARAM_EQ_TREBLE_FREQ)};

    ask(preset, TONE_MEMORY_DIFFERENT);
    usb_modify_parameter(TONEX_PARAM_EQ_BASS_FREQ, 100);
    usb_modify_parameter(TONEX_PARAM_EQ_MID_FREQ, 200);
    usb_modify_parameter(TONEX_PARAM_EQ_TREBLE_FREQ, 1200);
    run_for(500);
    save_screenshot(directory, "tone_differs");
    click(260, 268);
    run_for(200);
    failures += check(fake_controller_tone_answer() == TONE_ANSWER_PEDAL, "use the tone of the pedal");

    ask(preset, TONE_MEMORY_DIFFERENT);
    run_for(500);
    tone_memory_stop_asking();
    run_for(300);
    lv_obj_t* dialog = display_dialog_create();
    failures += check(dialog != NULL, "the question goes away when the preset changes");
    ask(preset, TONE_MEMORY_DIFFERENT);
    run_for(500);
    display_dialog_close();
    run_for(500);
    failures += check(display_dialog_create() == NULL, "the question waits for the one that is open");
    tone_memory_stop_asking();
    run_for(300);

    ask(preset, TONE_MEMORY_REPLACED);
    run_for(500);
    save_screenshot(directory, "preset_replaced");
    tone_memory_stop_asking();
    run_for(300);

    lv_obj_t* screen = lv_scr_act();
    lv_scr_load(objects.screen1);
    display_performance_open();
    run_for(200);
    ask(preset, TONE_MEMORY_DIFFERENT);
    run_for(500);
    save_screenshot(directory, "tone_differs_on_stage");
    dialog = display_dialog_create();
    failures += check(dialog != NULL, "no question on stage, only a message");
    display_dialog_close();
    tone_memory_stop_asking();
    run_for(300);
    hold(400, 430, 1200);
    run_for(500);
    failures += check(!display_performance_is_open(), "the performance page is closed again");
    lv_scr_load(screen);

    lv_tabview_set_act(objects.ui_settings_tab_view, HELP_GLOBAL - HELP_FIRST_TAB, LV_ANIM_OFF);
    run_for(200);
    click(250, 450);
    click_popup_row(2, 200);
    save_screenshot(directory, "tone_sync_setting");
    click(590, 275);
    run_for(300);
    failures += check(control_get_config_item_int(CONFIG_ITEM_TONE_SYNC) == TONE_SYNC_CONTROLLER, "the answer can be chosen for always");
    control_set_config_item_int(CONFIG_ITEM_TONE_SYNC, TONE_SYNC_ASK);
    display_dialog_close();
    run_for(4000);

    usb_modify_parameter(TONEX_PARAM_EQ_BASS_FREQ, old_values[0]);
    usb_modify_parameter(TONEX_PARAM_EQ_MID_FREQ, old_values[1]);
    usb_modify_parameter(TONEX_PARAM_EQ_TREBLE_FREQ, old_values[2]);
    return failures;
}

static int test_exact_value(const char* directory)
{
    int failures = 0;
    lv_obj_t* rate = objects.ui_modulation_param1_slider;

    lv_tabview_set_act(objects.ui_settings_tab_view, 4, LV_ANIM_OFF);
    run_for(300);
    // 3 knobs have the places of 3, and 4 those of 4
    lv_area_t level;
    lv_obj_get_coords(objects.ui_modulation_param3_value, &level);
    failures += check(level.x1 + lv_area_get_width(&level) / 2 == 595, "3 knobs use the whole width");
    lv_obj_t* const fourth[] = {objects.ui_modulation_param4_slider, objects.ui_modulation_param4_label, objects.ui_modulation_param4_value};
    for (int index = 0; index < 3; index++)
    {
        lv_obj_clear_flag(fourth[index], LV_OBJ_FLAG_HIDDEN);
    }
    run_for(300);
    save_screenshot(directory, "mod_four");
    lv_obj_get_coords(objects.ui_modulation_param3_value, &level);
    failures += check(level.x1 + lv_area_get_width(&level) / 2 == 452, "they make space for the fourth");
    for (int index = 0; index < 3; index++)
    {
        lv_obj_add_flag(fourth[index], LV_OBJ_FLAG_HIDDEN);
    }
    run_for(300);

    uint32_t sent = fake_controller_sent_values();
    press(125, 185);
    save_screenshot(directory, "zoom_rate");
    release();
    failures += check(fake_controller_sent_values() == sent, "looking at 1.3 Hz doesn't round it to 1");
    press(125, 185);
    slide(65);
    save_screenshot(directory, "zoom_rate_turned");
    failures += check(is_screen_complete(), "turning up redraws all that changed");
    slide(115);
    failures += check(is_screen_complete(), "turning down redraws all that changed");
    slide(65);
    release();
    failures += check(lv_slider_get_value(rate) > 3, "the rate can be turned");

    // as display_tonex.c does it when Sync is switched on
    lv_obj_add_flag(rate, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(objects.ui_modulation_param1_value, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(objects.ui_modulation_ts_dropdown, LV_OBJ_FLAG_HIDDEN);
    run_for(300);
    save_screenshot(directory, "mod_sync");
    click(125, 185);
    failures += check(!display_knob_zoom_is_open(), "a hidden knob can't be opened");
    failures += check(lv_dropdown_is_open(objects.ui_modulation_ts_dropdown), "the note list takes its place");
    lv_dropdown_close(objects.ui_modulation_ts_dropdown);
    return failures;
}

// every page has to fit, with its close button
static int test_help(const char* directory)
{
    int failures = 0;
    char name[16];

    for (tHelpId id = 0; id < HELP_COUNT; id++)
    {
        display_help_open(id);
        run_for(100);
        snprintf(name, sizeof(name), "help_%d", id);
        save_screenshot(directory, name);
        lv_obj_t* card = lv_obj_get_child(lv_obj_get_child(lv_layer_top(), 0), 0);
        failures += check((card->coords.y1 >= 0) && (card->coords.y2 < LV_VER_RES), "a page of the help fits");
        click(400, card->coords.y2 - 30);
        run_for(100);
        failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 0, "its button closes it");
    }

    lv_tabview_set_act(objects.ui_settings_tab_view, 2, LV_ANIM_OFF);
    run_for(200);
    click(630, 450);
    save_screenshot(directory, "help_button");
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 1, "Help in the settings");
    display_dialog_close();
    run_for(200);
    return failures;
}

// speed of the LCD, language, about and reset of the controller, only on the Global page
static int test_device(const char* directory)
{
    int failures = 0;

    lv_tabview_set_act(objects.ui_settings_tab_view, HELP_GLOBAL - HELP_FIRST_TAB, LV_ANIM_OFF);
    run_for(200);
    save_screenshot(directory, "device_button");
    click(250, 450);
    run_for(100);
    save_screenshot(directory, "device");
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 1, "Device on the Global page");
    if (failures != 0)
    {
        return failures;
    }
    failures += check(is_popup_inside(), "Device fits");

    click_popup_row(0, 625);
    failures += check(fake_controller_lcd_clock() == LCD_PANEL_CONFIG_PIXEL_CLOCK_DEFAULT + 5, "the clock changes at once");
    failures += check(control_get_config_item_int(CONFIG_ITEM_INT_LCD_PANEL_PIXEL_CLOCK) == LCD_PANEL_CONFIG_PIXEL_CLOCK_DEFAULT, "but isn't saved yet");
    for (int count = 0; count < 10; count++)
    {
        click_popup_row(0, 450);
    }
    failures += check(fake_controller_lcd_clock() == LCD_PANEL_CONFIG_PIXEL_CLOCK_MIN, "not below the minimum");
    click_popup_row(4, 400);
    failures += check(control_get_config_item_int(CONFIG_ITEM_INT_LCD_PANEL_PIXEL_CLOCK) == LCD_PANEL_CONFIG_PIXEL_CLOCK_MIN, "closing saves the clock");

    click(250, 450);
    click_popup_row(2, 540);
    save_screenshot(directory, "device_language");
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 1, "Language opens");
    display_dialog_close();
    run_for(200);

    click(250, 450);
    click_popup_row(3, 200);
    save_screenshot(directory, "about");
    failures += check((lv_obj_get_child_cnt(lv_layer_top()) == 1) && is_popup_inside(), "About fits");
    display_dialog_close();
    run_for(200);

    click(250, 450);
    click_popup_row(3, 540);
    save_screenshot(directory, "device_reset");
    failures += check(fake_controller_last_reset_groups() == 0, "the reset of the controller asks first");
    click_popup_row(1, 600);
    failures += check(fake_controller_last_reset_groups() == CONFIG_RESET_ALL, "then it resets everything");
    return failures;
}

int test_features(const char* directory)
{
    int failures = 0;

    failures += test_help(directory);
    failures += test_device(directory);
    failures += test_mics(directory);
    failures += test_open_list(directory);
    failures += test_pedal_switches(directory);
    failures += test_backup(directory);
    failures += test_tone_sync(directory);
    failures += test_exact_value(directory);
    return failures;
}
