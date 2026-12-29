#include <stdio.h>
#include <string.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "actions.h"
#include "control.h"
#include "tonex_params.h"
#include "display_details.h"
#include "display_dialog.h"
#include "display_help.h"
#include "display_performance.h"
#include "fake_controller.h"
#include "test_tools.h"
#include "tests.h"

#define CHAIN_Y     249
#define TILE(place) (50 + 100 * (place))

// without Post: Gate, Comp, Mod, Delay, EQ, Amp, Cab, Reverb
enum { GATE, COMP, MOD, DELAY, EQ, AMP, CAB, REVERB };

static int test_keyboard(const char* directory);

static int test_chain(const char* directory)
{
    int failures = 0;

    click(TILE(AMP), CHAIN_Y);
    failures += check(lv_obj_has_state(objects.ui_amp_enable_switch, LV_STATE_CHECKED), "a tap switches the amplifier on");
    click(TILE(CAB), CHAIN_Y);
    failures += check(lv_dropdown_get_selected(objects.ui_cabinet_model_dropdown) == 2, "a tap switches the cabinet off");
    click(TILE(CAB), CHAIN_Y);
    click(TILE(GATE), CHAIN_Y);
    click(TILE(DELAY), CHAIN_Y);
    run_for(200);
    failures += check(is_screen_complete(), "main screen after switching effects");
    save_screenshot(directory, "main_effects_on");

    hold(TILE(DELAY), CHAIN_Y, 800);
    run_for(200);
    failures += check(lv_scr_act() == objects.settings && lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 5, "holding opens the settings of the effect");
    failures += check(lv_obj_has_state(objects.ui_delay_enable_switch, LV_STATE_CHECKED), "holding doesn't switch the effect");
    lv_scr_load(objects.screen1);
    run_for(200);
    click(TILE(EQ), CHAIN_Y);
    run_for(200);
    failures += check(lv_scr_act() == objects.settings && lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 3, "a tap opens the EQ");
    lv_scr_load(objects.screen1);
    run_for(200);

    uint32_t preset = control_get_current_preset_order_index();
    swipe(TILE(COMP) + 300, TILE(COMP), CHAIN_Y);
    run_for(200);
    failures += check(control_get_current_preset_order_index() == preset + 1, "swiping over the chain changes the preset");
    failures += check(!lv_obj_has_state(objects.ui_compressor_enable_switch, LV_STATE_CHECKED)
        && lv_obj_has_state(objects.ui_amp_enable_switch, LV_STATE_CHECKED), "swiping doesn't switch an effect");

    lv_obj_add_state(objects.ui_modulation_post_switch, LV_STATE_CHECKED);
    run_for(200);
    click(TILE(MOD), CHAIN_Y);
    failures += check(lv_obj_has_state(objects.ui_delay_enable_switch, LV_STATE_CHECKED) == false, "Post moves the effects of the main screen");
    failures += check(is_screen_complete(), "main screen after a new order");
    save_screenshot(directory, "main_post");
    lv_obj_clear_state(objects.ui_modulation_post_switch, LV_STATE_CHECKED);
    return failures;
}

static int test_buttons(const char* directory)
{
    int failures = 0;
    uint32_t children = lv_obj_get_child_cnt(lv_scr_act());

    click(356, 25);
    save_screenshot(directory, "help_main");
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 1, "the help opens in a popup");
    click(498, 418);
    failures += check(!display_performance_is_open(), "the help covers the buttons");
    display_dialog_close();
    run_for(200);
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 0, "and closes");

    uint32_t taps = fake_controller_tempo_taps();
    click(220, 25);
    click(220, 25);
    failures += check(fake_controller_tempo_taps() == taps + 2, "touching BPM taps the tempo");

    failures += check(lv_obj_get_child_cnt(lv_scr_act()) == children, "nothing is left on the main screen");
    failures += check(is_screen_complete(), "main screen after closing the popups");

    lv_textarea_set_text(objects.ui_preset_details_text_area, "Bridge pickup, tone 7");
    run_for(200);
    save_screenshot(directory, "main_details");
    failures += check(display_details_get_height() > 0, "a note is shown");
    lv_textarea_set_text(objects.ui_preset_details_text_area, "펜더 트윈 솔로용 톤 볼륨 낮추고 리버브 쏠쏠");
    run_for(200);
    save_screenshot(directory, "main_note_korean");
    char heading[64];
    snprintf(heading, sizeof(heading), "%s", lv_label_get_text(objects.ui_preset_heading_label));
    lv_label_set_text(objects.ui_preset_heading_label, "4: HIGH GAIN MIDNIGHT DRIVE LEAD 24");
    run_for(200);
    save_screenshot(directory, "main_note_long");
    lv_label_set_text(objects.ui_preset_heading_label, heading);
    lv_textarea_set_text(objects.ui_preset_details_text_area, "Bridge pickup, tone 7");
    run_for(200);
    action_enable_skin_edit(NULL);
    run_for(200);
    lv_textarea_add_text(objects.ui_preset_details_text_area, "8");
    run_for(200);
    save_screenshot(directory, "main_note_keyboard");
    lv_obj_update_layout(lv_scr_act());
    lv_area_t keyboard;
    lv_area_t editor;
    lv_obj_get_coords(objects.ui_entry_keyboard, &keyboard);
    lv_obj_get_coords(objects.ui_preset_details_text_area, &editor);
    failures += check((keyboard.y2 == LV_VER_RES - 1) && (editor.y2 < keyboard.y1) && !lv_obj_has_flag(objects.ui_preset_details_text_area, LV_OBJ_FLAG_HIDDEN),
        "the keyboard is at the bottom, with the text above it");
    failures += check(display_details_is_writing(), "what is being typed is not replaced");
    failures += test_keyboard(directory);
    lv_event_send(objects.ui_entry_keyboard, LV_EVENT_CANCEL, NULL);
    run_for(200);
    failures += check((strcmp(lv_textarea_get_text(objects.ui_preset_details_text_area), "Bridge pickup, tone 7") == 0)
        && lv_obj_has_flag(objects.ui_entry_keyboard, LV_OBJ_FLAG_HIDDEN), "Cancel brings the old description back");
    uint32_t order_index = control_get_current_preset_order_index();
    action_enable_skin_edit(NULL);
    run_for(200);
    control_request_preset_index((uint8_t)(order_index + 1));
    run_for(200);
    failures += check(lv_obj_has_flag(objects.ui_entry_keyboard, LV_OBJ_FLAG_HIDDEN), "another preset closes the keyboard");
    control_request_preset_index((uint8_t)order_index);
    lv_textarea_set_text(objects.ui_preset_details_text_area, "");
    run_for(200);
    failures += check((display_details_get_height() == 0) && lv_obj_has_flag(objects.ui_preset_details_text_area, LV_OBJ_FLAG_HIDDEN), "an empty one takes no space");

    click(666, 440);
    run_for(300);
    failures += check((lv_scr_act() == objects.settings) && (lv_tabview_get_tab_act(objects.ui_settings_tab_view) == HELP_GLOBAL - HELP_FIRST_TAB),
        "Settings opens Global");
    lv_tabview_set_act(objects.ui_settings_tab_view, 0, LV_ANIM_OFF);
    lv_scr_load(objects.screen1);
    run_for(200);
    return failures;
}

static int test_skin_list(const char* directory)
{
    int failures = 0;

    click(200, 150);
    run_for(1500);
    save_screenshot(directory, "skin_list");
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 1, "touching the picture shows all of them");
    click(300, 190);
    run_for(300);
    failures += check((control_get_current_skin() == 5) && (lv_obj_get_child_cnt(lv_layer_top()) == 0), "choosing one closes the list");
    uint32_t order_index = control_get_current_preset_order_index();
    click(200, 150);
    control_request_preset_index((uint8_t)(order_index + 1));
    click(500, 190);
    run_for(300);
    failures += check(control_get_current_skin() == 5, "a picture isn't given to another preset");
    control_request_preset_index((uint8_t)order_index);
    run_for(4000);
    click(200, 150);
    run_for(50);
    click(620, 30);
    run_for(300);
    failures += check((control_get_current_skin() == 0) && (lv_obj_get_child_cnt(lv_layer_top()) == 0), "back to the one that fits, before all are loaded");
    return failures;
}

static int test_skins(const char* directory)
{
    int failures = 0;
    bool is_valid = true;

    for (uint32_t skin = 0; skin < 61; skin++)
    {
        is_valid &= fake_controller_show_skin(skin);
    }
    failures += check(is_valid, "all skins can be read");
    control_request_preset_index(1);
    run_for(200);
    save_screenshot(directory, "main_pedal");
    control_request_preset_index(4);
    run_for(200);
    save_screenshot(directory, "main_three_lines");
    control_request_preset_index(19);
    fake_controller_show_skin(7);
    run_for(200);
    save_screenshot(directory, "main_long_name");
    failures += check(is_screen_complete(), "main screen after another skin");
    control_request_preset_index(2);
    failures += test_skin_list(directory);
    return failures;
}

static void tap_keys(const char* const* names, int count)
{
    lv_obj_t* keyboard = objects.ui_entry_keyboard;

    for (int index = 0; index < count; index++)
    {
        lv_btnmatrix_t* matrix = (lv_btnmatrix_t*)keyboard;
        for (uint16_t button = 0; button < matrix->btn_cnt; button++)
        {
            if (strcmp(lv_btnmatrix_get_btn_text(keyboard, button), names[index]) == 0)
            {
                const lv_area_t* area = &matrix->button_areas[button];
                click(keyboard->coords.x1 + (area->x1 + area->x2) / 2, keyboard->coords.y1 + (area->y1 + area->y2) / 2);
                run_for(50);
                break;
            }
        }
    }
}

static bool is_typed(const char* const* names, int count, const char* expected)
{
    tap_keys(names, count);
    const char* text = lv_textarea_get_text(objects.ui_preset_details_text_area);
    if (strcmp(text, expected) != 0)
    {
        printf("typed \"%s\", not \"%s\"\n", text, expected);
    }
    return strcmp(text, expected) == 0;
}

#define TYPED(expected, ...) is_typed((const char* const[]){__VA_ARGS__}, sizeof((const char* const[]){__VA_ARGS__}) / sizeof(char*), expected)

static int test_keyboard(const char* directory)
{
    lv_textarea_set_text(objects.ui_preset_details_text_area, "");
    int failures = check(TYPED("한글 톤", "ㅎ", "ㅏ", "ㄴ", "ㄱ", "ㅡ", "ㄹ", " ", "ㅌ", "ㅗ", "ㄴ"), "typing Korean");
    save_screenshot(directory, "main_keyboard_korean");
    failures += check(TYPED("한글 토", LV_SYMBOL_BACKSPACE), "Backspace takes back one key");
    failures += check(TYPED("한글 토꺼", LV_SYMBOL_UP, "ㄱ", "ㄲ", "ㅓ", "ㅓ", LV_SYMBOL_BACKSPACE), "shift is for one letter");
    failures += check(TYPED("한글 토꺼aB", "영어", "a", LV_SYMBOL_UP, "B"), "switching to English");
    save_screenshot(directory, "main_keyboard_english");
    failures += check(TYPED("한글 토꺼aB1!ㅏ", "한글", "1#", "1", "!", LV_SYMBOL_LOOP, "ㅏ"), "signs, and back to Korean");
    tap_keys((const char* const[]){"1#"}, 1);
    save_screenshot(directory, "main_keyboard_signs");
    tap_keys((const char* const[]){LV_SYMBOL_LOOP}, 1);
    for (int count = 0; count < 40; count++)
    {
        tap_keys((const char* const[]){"ㅁ", "ㅏ"}, 2);
    }
    size_t length = strlen(lv_textarea_get_text(objects.ui_preset_details_text_area));
    failures += check((length <= 63) && (length > 60), "the text stops at the length that can be saved");
    return failures;
}

int test_main(const char* directory)
{
    int failures = 0;

    run_for(500);
    failures += test_chain(directory);
    failures += test_buttons(directory);
    failures += test_skins(directory);

    // as before, for the tests that follow
    lv_obj_clear_state(objects.ui_amp_enable_switch, LV_STATE_CHECKED);
    lv_obj_clear_state(objects.ui_noise_gate_switch, LV_STATE_CHECKED);
    lv_obj_clear_state(objects.ui_delay_enable_switch, LV_STATE_CHECKED);
    return failures;
}
