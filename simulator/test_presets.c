#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "display_performance.h"
#include "display_stage.h"
#include "preset_favorites.h"
#include "test_tools.h"
#include "sim_screen.h"
#include "tests.h"

#define NOTICE_TIME     3500        // msec, a little longer than it stays
#define TAB_AMP_X       550

static int test_list(const char* directory)
{
    int failures = 0;

    run_for(500);
    save_screenshot(directory, "1_main");
    uint32_t children = lv_obj_get_child_cnt(lv_scr_act());

    if (sim_compact)
        interrupted_click(106, 418, 100, 110);
    else
        click(106, 418);
    save_screenshot(directory, "2_list");
    failures += check(lv_obj_get_child_cnt(lv_scr_act()) == children + 1, "List button opens the list");
    click(720, 33);
    failures += check(lv_obj_get_child_cnt(lv_scr_act()) == children, "Close button closes the list");
    failures += check(control_get_current_preset_order_index() == 2, "closing keeps the preset");

    click(106, 418);
    drag(300, 430, 90);
    drag(300, 430, 90);
    drag(300, 430, 90);
    drag(300, 430, 90);
    save_screenshot(directory, "3_list_scrolled");
    failures += check(control_get_current_preset_order_index() == 2, "scrolling doesn't select");
    click(300, 430);
    failures += check(control_get_current_preset_order_index() == 19, "last row selects preset 20");
    failures += check(lv_obj_get_child_cnt(lv_scr_act()) == children, "selecting closes the list");
    save_screenshot(directory, "4_selected");

    click(106, 418);
    save_screenshot(directory, "5_list_reopened");
    click(720, 33);
    return failures;
}

static int test_favorites(const char* directory)
{
    int failures = 0;
    uint32_t children = lv_obj_get_child_cnt(lv_scr_act());
    uint32_t preset = control_get_current_preset_order_index();

    click(106, 418);
    click(430, 33);
    save_screenshot(directory, "8_no_favorites");
    click(430, 33);
    click(730, 440);
    failures += check(preset_favorites_is_set(19), "star marks a favourite");
    failures += check(control_get_current_preset_order_index() == preset, "star doesn't select the preset");
    click(730, 370);
    save_screenshot(directory, "9_stars");
    click(430, 33);
    save_screenshot(directory, "10_favorites_only");
    click(300, 100);
    failures += check(control_get_current_preset_order_index() == 18, "favourites list selects the right preset");
    failures += check(lv_obj_get_child_cnt(lv_scr_act()) == children, "selecting a favourite closes the list");

    // back to the full list
    click(106, 418);
    click(430, 33);
    click(720, 33);
    return failures;
}

static int test_performance(const char* directory)
{
    int failures = 0;

    click(106, 418);
    click(580, 33);
    failures += check(display_performance_is_open(), "performance mode opens");
    save_screenshot(directory, "11_performance");
    if (sim_compact) interrupted_click(650, 410, 90, 100);
    else click(650, 410);
    failures += check(control_get_current_preset_order_index() == 19, "next button");
    save_screenshot(directory, "12_performance_long_name");
    uint32_t before_previous = control_get_current_preset_order_index();
    if (sim_compact) interrupted_click(150, 410, 90, 100);
    else click(150, 410);
    failures += check(control_get_current_preset_order_index() + 1 == before_previous, "previous button steps once");
    if (sim_compact)
    {
        click(150, 410);
        click(150, 410);
        failures += check(control_get_current_preset_order_index() == 16, "two separate taps still step twice");
    }
    click(400, 410);
    failures += check(display_performance_is_open(), "a short press doesn't exit");
    control_request_preset_index(4);
    run_for(300);
    save_screenshot(directory, "13_performance_external_change");
    if (sim_compact)
    {
        hold(400, 410, 645);
        failures += check(display_performance_is_open(), "release filtering cannot extend a tap into a hold");
        // No individual contact reaches the long-press threshold.
        for (int i = 0; i < 2; ++i)
        {
            sim_is_pressed = true;
            run_for(260);
            sim_is_pressed = false;
            run_for(90);
        }
        hold(402, 412, 260);
        failures += check(!display_performance_is_open(), "an interrupted hold exits performance mode");
        if (display_performance_is_open()) hold(400, 410, 800);
    }
    else hold(400, 410, 800);
    failures += check(!display_performance_is_open(), "a long press exits");
    return failures;
}

static bool is_notice_shown(uint8_t order_index)
{
    control_request_preset_index(order_index);
    run_for(500);
    bool is_shown = lv_obj_get_child_cnt(lv_layer_sys()) > 0;
    run_for(NOTICE_TIME);
    return is_shown;
}

// the current preset and the one before it change places, as in the settings in the browser
static bool is_notice_after_new_order(void)
{
    uint8_t* order = control_get_preset_order();
    uint8_t current = (uint8_t)control_get_current_preset_order_index();
    uint8_t preset = order[current];

    order[current] = order[current - 1];
    order[current - 1] = preset;
    bool is_shown = is_notice_shown(current - 1);
    order[current - 1] = order[current];
    order[current] = preset;
    is_notice_shown(current);
    return is_shown;
}

// a footswitch or MIDI changes the preset, while something hides its name
static int test_notice(const char* directory)
{
    int failures = 0;

    run_for(NOTICE_TIME);
    failures += check(!is_notice_shown(2), "the main screen shows the preset itself");

    lv_tabview_set_act(objects.ui_settings_tab_view, STAGE_GATE, LV_ANIM_OFF);
    lv_scr_load(objects.settings);
    run_for(500);
    failures += check(lv_obj_get_child_cnt(lv_layer_sys()) == 0, "opening the settings tells nothing");
    failures += check(is_notice_shown(4), "the settings tell which preset it is now");
    failures += check(lv_obj_get_child_cnt(lv_layer_sys()) == 0, "but not for long");
    failures += check(!is_notice_shown(4), "the same preset again is nothing new");
    control_request_preset_index(2);
    run_for(500);
    save_screenshot(directory, "notice");
    run_for(1500);
    failures += check(lv_obj_get_child_cnt(lv_layer_sys()) == 0, "it is gone after two seconds");
    control_request_preset_index(19);
    run_for(500);
    save_screenshot(directory, "notice_long_name");
    failures += check(lv_obj_get_child_cnt(lv_layer_sys()) == 1, "the next one replaces it");
    click(TAB_AMP_X, 40);
    failures += check(lv_tabview_get_tab_act(objects.ui_settings_tab_view) == STAGE_AMP, "what lies below can still be touched");
    run_for(NOTICE_TIME);
    failures += check(is_screen_complete(), "it leaves nothing behind");
    failures += check(!is_notice_after_new_order(), "a new order of the presets doesn't change the preset");
    lv_scr_load(objects.screen1);
    run_for(500);

    click(106, 418);
    failures += check(is_notice_shown(3), "the list tells it too");
    click(720, 33);
    display_performance_open();
    run_for(200);
    failures += check(!is_notice_shown(5), "performance mode shows the preset itself");
    click(92, 42);
    failures += check(is_notice_shown(4), "but the setlist hides it");
    click(740, 33);
    hold(400, 410, 800);
    failures += check(!display_performance_is_open() && !is_notice_shown(3), "back on the main screen");
    control_request_preset_index(4);
    run_for(200);
    return failures;
}

int test_presets(const char* directory)
{
    int failures = 0;

    failures += test_list(directory);
    failures += test_favorites(directory);
    failures += test_performance(directory);
    failures += test_notice(directory);
    return failures;
}
