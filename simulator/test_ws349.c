#include "sim_screen.h"
#include "tests.h"
#include "test_tools.h"
#include "screens.h"
#include "control.h"
#include "tonex_params.h"
#include "preset_favorites.h"
#include "display_performance.h"
#include "display_lock.h"
#include "display_dialog.h"
#include "display_cabinet.h"
#include "setlist.h"
#include "display_setlist.h"
#include "tone_scenes.h"
#include "tone_memory.h"
#include "tone_sync.h"
#include "display_skin_list.h"
#include "skin_order.h"
#include "display_preset_list.h"
#include "solo_boost.h"
#include "fake_controller.h"

static int confirmations;
static void confirmed(void)
{
    ++confirmations;
}

// Tap physical panel pixels using the same pixel centers as the SDL preview.
static void tap(int x, int y)
{
    click((2*x + 1) * WIDTH / 1280, (2*y + 1) * HEIGHT / 344);
}

static void split_press(int x, int y, int first, int gap, int second)
{
    sim_pointer = (lv_point_t){x,y};
    sim_is_pressed = true;
    run_for(first);
    sim_is_pressed = false;
    run_for(gap);
    hold(x+2, y+2, second);
}

// Mimic a pedal with sync enabled for Tape and disabled for Digital.
static int delay_changes;
static void delay_model_changed(lv_event_t* e)
{
    delay_changes++;
    if (lv_dropdown_get_selected(objects.ui_delay_model_dropdown))
        lv_obj_add_state(objects.ui_delay_sync_switch, LV_STATE_CHECKED);
    else
        lv_obj_clear_state(objects.ui_delay_sync_switch, LV_STATE_CHECKED);
}

// Catch a stale tab before the 100 ms refresh can correct the layout.
static int loaded_tab, loaded_width;
static void inspect_loaded(lv_event_t* e)
{
    lv_obj_update_layout(objects.settings);
    lv_point_t point = {105, 275};
    lv_obj_t* first = lv_indev_search_obj(objects.settings, &point);
    loaded_width = first ? lv_obj_get_width(first) : 0;
    loaded_tab = lv_tabview_get_tab_act(objects.ui_settings_tab_view);
}

static bool tools_visible(void)
{
    lv_point_t point = {100, 300};
    lv_obj_t* obj = lv_indev_search_obj(objects.settings, &point);
    return obj && lv_obj_check_type(obj, &lv_btn_class);
}

int test_ws349(const char* directory)
{
    int failures = 0;
    lv_obj_clear_flag(objects.ui_usb_status_ok, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(objects.ui_bpm_value_label, "120");
    run_for(600);
    save_screenshot(directory, "home");
    uint32_t preset = control_get_current_preset_order_index();
    swipe(285, 80, 145);
    failures += check(control_get_current_preset_order_index() == preset + 1 && !display_skin_list_is_open(), "one picture swipe");
    swipe(80, 285, 145);
    failures += check(control_get_current_preset_order_index() == preset, "swipe back");
    swipe(710, 330, 172);
    failures += check(control_get_current_preset_order_index() == preset + 1 &&
                      lv_obj_has_flag(objects.ui_entry_keyboard, LV_OBJ_FLAG_HIDDEN) &&
                      !display_preset_list_is_open() && !display_skin_list_is_open(), "slow name swipe across picture");
    swipe(510, 610, 172);
    failures += check(control_get_current_preset_order_index() == preset &&
                      !display_preset_list_is_open(), "short name swipe back");
    // A brief release before motion or at the end must not become a name tap.
    sim_pointer = (lv_point_t){685, 172};
    sim_is_pressed = true;
    run_for(60);
    sim_pointer.x = 565;
    run_for(60);
    sim_is_pressed = false;
    run_for(95);
    click(560, 172);
    failures += check(control_get_current_preset_order_index() == preset + 1 &&
                      !display_preset_list_is_open(), "name swipe with trailing contact");
    sim_pointer = (lv_point_t){505, 172};
    sim_is_pressed = true;
    run_for(65);
    sim_is_pressed = false;
    run_for(75);
    swipe(525, 690, 172);
    failures += check(control_get_current_preset_order_index() == preset &&
                      !display_preset_list_is_open(), "name swipe with early contact gap");
    tap(142, 54);
    failures += check(display_skin_list_is_open(), "picture opens skin list");
    save_screenshot(directory, "skin_crunch");
    uint8_t skin = control_get_current_skin();
    sim_pointer = (lv_point_t){515, 280};
    sim_is_pressed = true;
    run_for(75);
    sim_is_pressed = false;
    run_for(65);
    swipe(490, 120, 280);
    failures += check(display_skin_list_is_open() && control_get_current_skin() == skin &&
                      control_get_current_preset_order_index() == preset, "one interrupted skin swipe, no selection");
    save_screenshot(directory, "skin_page2");
    tap(254, 102);
    failures += check(display_skin_list_is_open() && control_get_current_skin() == skin, "preview tap does not apply");
    tap(570, 82);
    failures += check(!display_skin_list_is_open() && control_get_current_skin() == SkinOrder[skin_section_start(1)+3],
                      "apply one step after interrupted swipe");
    tap(142, 54);
    tap(415, 27);
    // Repeated deliberate taps at 280 ms intervals, with only 140 ms up.
    for (int i = 0; i < 4; ++i)
    {
        sim_pointer = (lv_point_t){597, 295};
        sim_is_pressed = true;
        run_for(140);
        sim_is_pressed = false;
        run_for(140);
    }
    tap(570, 82);
    failures += check(control_get_current_skin() == SkinOrder[skin_section_start(4)+4],
                      "four deliberate taps advance four steps");
    control_request_skin(SkinOrder[skin_section_start(4)]);
    tap(142, 54);
    // A short press followed by a delayed second contact on the same key.
    sim_pointer = (lv_point_t){597, 295};
    sim_is_pressed = true;
    run_for(40);
    sim_is_pressed = false;
    run_for(210);
    hold(597, 295, 40);
    tap(570, 82);
    failures += check(control_get_current_skin() == SkinOrder[skin_section_start(4)+1],
                      "short tap with a delayed echo advances only once");
    control_request_skin(SkinOrder[skin_section_start(4)]);
    tap(142, 54);
    // A single arrow press can arrive as two contacts on the AXS15231B.
    interrupted_click(597, 295, 80, 110);
    tap(570, 82);
    failures += check(control_get_current_skin() == SkinOrder[skin_section_start(4)+1],
                      "interrupted right arrow advances exactly once");
    // Start at the same known position even if the previous check failed.
    control_request_skin(SkinOrder[skin_section_start(4)+1]);
    tap(142, 54);
    tap(477, 106);
    interrupted_click(39, 295, 100, 120);
    tap(570, 82);
    failures += check(control_get_current_skin() == SkinOrder[skin_section_start(4)+1],
                      "interrupted left arrow goes back exactly once");
    tap(142, 54);
    hold(597, 295, 950);
    tap(570, 82);
    failures += check(control_get_current_skin() == SkinOrder[skin_section_start(4)+2],
                      "holding right arrow advances once");
    tap(142, 54);
    sim_pointer = (lv_point_t){597, 295};
    sim_is_pressed = true;
    run_for(90);
    sim_is_pressed = false;
    run_for(70);
    tap(31, 106);
    tap(31, 106);
    save_screenshot(directory, "skin_pedals");
    failures += check(control_get_current_skin() == SkinOrder[skin_section_start(4)+2], "arrows only preview");
    tap(570, 82);
    failures += check(!display_skin_list_is_open() && control_get_current_skin() == SkinOrder[skin_section_start(4)+1],
                      "reverse immediately and step left again after release");
    tap(142, 54);
    tap(570, 140);
    failures += check(!display_skin_list_is_open() && control_get_current_skin() == 0, "restore automatic skin");
    tap(142, 54);
    tap(36, 27);
    swipe(90, 515, 280);
    failures += check(display_skin_list_is_open(), "swipe before first skin page does not select");
    for (int i = 0; i < 16; i++) swipe(515, 90, 280);
    save_screenshot(directory, "skin_last");
    tap(320, 100);
    failures += check(display_skin_list_is_open() && control_get_current_skin() == 0, "preview last skin without selecting");
    tap(570, 82);
    failures += check(!display_skin_list_is_open() && control_get_current_skin() == SkinOrder[skin_section_start(1)-1],
                      "last clean skin after paging past the end");
    tap(142, 54);
    tap(218, 27);
    tap(315, 27);
    tap(477, 106);
    tap(600, 27);
    failures += check(control_get_current_skin() == SkinOrder[skin_section_start(1)-1], "close discards preview");
    failures += check(!display_skin_list_is_open(), "leave skin list");

    tap(65, 140);
    failures += check(display_preset_list_is_open(), "list button");
    save_screenshot(directory, "presets");
    // A missing touch sample before the finger starts to move is not a tap.
    sim_pointer = (lv_point_t){220, 385};
    sim_is_pressed = true;
    run_for(75);
    sim_is_pressed = false;
    run_for(65);
    drag_to(220, 320, 220, 70);
    failures += check(display_preset_list_is_open() && control_get_current_preset_order_index() == preset,
                      "interrupted scroll start does not select a preset");
    if (failures) return failures;
    tap(580, 30);
    tap(65, 140);
    // A second contact at the end of a short drag must not become a tap.
    sim_pointer = (lv_point_t){310, 385};
    sim_is_pressed = true;
    run_for(90);
    sim_pointer.x -= 28;
    run_for(60);
    sim_is_pressed = false;
    run_for(120);
    tap(225, 138);
    failures += check(display_preset_list_is_open() && control_get_current_preset_order_index() == preset,
                      "recontact after dragging does not select a preset");
    // A brief recontact after a sideways drag must not activate the star.
    sim_pointer = (lv_point_t){540, 85};
    sim_is_pressed = true;
    run_for(80);
    sim_pointer.x = 610;
    run_for(80);
    sim_is_pressed = false;
    run_for(90);
    tap(490, 30);
    failures += check(!preset_favorites_is_set(control_get_preset_order()[1]) && display_preset_list_is_open(),
                      "recontact after dragging does not toggle a favorite");
    tap(490, 30);
    failures += check(preset_favorites_is_set(control_get_preset_order()[1]) &&
                      control_get_current_preset_order_index() == preset, "star without selection");
    tap(580, 85);
    save_screenshot(directory, "favorites");
    tap(490, 30);
    failures += check(!preset_favorites_is_set(control_get_preset_order()[1]), "remove last favorite");
    save_screenshot(directory, "empty");
    tap(580, 85);
    tap(580, 140);
    save_screenshot(directory, "preset_more");
    tap(540, 80);
    drag_to(220, 370, 220, 70);
    failures += check(display_preset_list_is_open() && control_get_current_preset_order_index() == preset, "drag without selection");
    save_screenshot(directory, "scrolled");
    // Stop a flick with another touch while the list is still moving.
    press(220, 385);
    for (int y = 350; y >= 70; y -= 40)
    {
        sim_pointer.y = y;
        run_for(35);
    }
    sim_is_pressed = false;
    run_for(55);
    tap(160, 85);
    failures += check(display_preset_list_is_open() && control_get_current_preset_order_index() == preset, "brake without selection");
    for (int i = 0; i < 7; i++) drag(610, 395, 60);
    save_screenshot(directory, "last_presets");
    failures += check(display_preset_list_is_open() && control_get_current_preset_order_index() == preset, "scroll on stars");
    tap(110, 142);
    failures += check(control_get_current_preset_order_index() == 19, "pick last preset");
    control_request_preset_index(preset);
    run_for(400);
    tap(65, 140);
    tap(580, 30);
    tap(65, 140);
    tap(136, 139);
    failures += check(!display_preset_list_is_open() && control_get_current_preset_order_index() == preset + 1, "third row selects next preset");
    tap(65, 140);
    tap(136, 30);
    failures += check(!display_preset_list_is_open() && control_get_current_preset_order_index() == preset, "first row selects previous preset");
    tap(65, 140);
    click(720, 33);
    tap(450, 65);
    failures += check(display_preset_list_is_open(), "tap name for list");
    click(720, 33);
    failures += check(!display_preset_list_is_open(), "leave preset list");

    tap(210, 140);
    save_screenshot(directory, "effects");
    tap(80, 82);
    failures += check(lv_obj_has_state(objects.ui_noise_gate_switch, LV_STATE_CHECKED), "toggle gate");
    split_press(100, 230, 70, 85, 60);
    failures += check(!lv_obj_has_state(objects.ui_noise_gate_switch, LV_STATE_CHECKED), "split tap toggles gate once");
    hold(100, 230, 340);
    failures += check(lv_scr_act() == objects.screen1 && lv_obj_has_state(objects.ui_noise_gate_switch, LV_STATE_CHECKED),
                      "release grace does not turn a tap into a hold");
    lv_obj_t* toggles[] = {objects.ui_compressor_enable_switch, objects.ui_modulation_enable_switch,
        objects.ui_delay_enable_switch, objects.ui_amp_enable_switch, objects.ui_reverb_enable_switch};
    const int button_x[] = {240, 400, 550, 240, 550};
    for (int i = 0; i < 5; ++i)
    {
        bool was_on = lv_obj_has_state(toggles[i], LV_STATE_CHECKED);
        tap(button_x[i], i < 3 ? 82 : 140);
        failures += check(lv_obj_has_state(toggles[i], LV_STATE_CHECKED) != was_on, "short tap toggles effect on strip");
        tap(button_x[i], i < 3 ? 82 : 140);
        failures += check(lv_obj_has_state(toggles[i], LV_STATE_CHECKED) == was_on, "second tap restores effect");
    }
    lv_dropdown_set_selected(objects.ui_cabinet_model_dropdown, 1);
    tap(395, 140);
    failures += check(lv_dropdown_get_selected(objects.ui_cabinet_model_dropdown) == 2, "cab off");
    tap(395, 140);
    failures += check(lv_dropdown_get_selected(objects.ui_cabinet_model_dropdown) == 1, "cab restores VIR");
    lv_obj_add_event_cb(objects.settings, inspect_loaded, LV_EVENT_SCREEN_LOADED, NULL);
    bool delay_on = lv_obj_has_state(objects.ui_delay_enable_switch, LV_STATE_CHECKED);
    split_press(685, 230, 250, 80, 270);
    failures += check(lv_obj_has_state(objects.ui_delay_enable_switch, LV_STATE_CHECKED) == delay_on, "hold never toggles delay");
    failures += check(lv_scr_act() == objects.settings && lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 5, "hold Delay to edit");
    failures += check(loaded_tab == 5 && loaded_width == 256, "Delay starts with three dials");
    save_screenshot(directory, "delay");
    delay_changes = 0;
    lv_obj_add_event_cb(objects.ui_delay_model_dropdown, delay_model_changed, LV_EVENT_VALUE_CHANGED, NULL);
    split_press(270, 75, 70, 90, 60);
    run_for(350);
    failures += check(delay_changes == 1 && lv_dropdown_get_selected(objects.ui_delay_model_dropdown) == 1 &&
                      lv_obj_has_state(objects.ui_delay_sync_switch, LV_STATE_CHECKED), "Digital to Tape once with split tap");
    int delay_ms = lv_slider_get_value(objects.ui_delay_ts_slider);
    lv_dropdown_set_selected(objects.ui_delay_ts_dropdown, 3);
    drag(125, 345, 220);
    failures += check(lv_dropdown_get_selected(objects.ui_delay_ts_dropdown) > 3 &&
                      lv_slider_get_value(objects.ui_delay_ts_slider) == delay_ms, "Tape sync controls subdivision only");
    split_press(370, 75, 70, 85, 65);
    failures += check(!lv_obj_has_state(objects.ui_delay_sync_switch, LV_STATE_CHECKED) && delay_changes == 1,
                      "split tap on Sync changes only Sync");
    drag(125, 345, 220);
    failures += check(lv_slider_get_value(objects.ui_delay_ts_slider) > delay_ms, "Sync off adjusts milliseconds");
    tap(215, 26);
    failures += check(delay_changes == 2 && lv_dropdown_get_selected(objects.ui_delay_model_dropdown) == 0,
                      "Tape back to Digital");
    lv_obj_remove_event_cb(objects.ui_delay_model_dropdown, delay_model_changed);
    bool pong = lv_obj_has_state(objects.ui_delay_ping_pong_switch, LV_STATE_CHECKED);
    split_press(459, 75, 60, 85, 75);
    failures += check(lv_obj_has_state(objects.ui_delay_ping_pong_switch, LV_STATE_CHECKED) != pong,
                      "split tap on ping pong toggles once");
    tap(40, 25);
    hold(100, 230, 800);
    failures += check(lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 0, "Gate knobs");
    save_screenshot(directory, "gate");
    split_press(176, 70, 65, 95, 75);
    failures += check(!lv_obj_has_state(objects.ui_noise_gate_switch, LV_STATE_CHECKED), "gate header toggles once");
    tap(40, 25);
    hold(300, 230, 800);
    failures += check(lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 1, "Comp knobs");
    save_screenshot(directory, "comp");
    tap(40, 25);
    hold(495, 230, 800);
    failures += check(lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 4, "Mod knobs");
    lv_obj_add_flag(objects.ui_modulation_param4_slider, LV_OBJ_FLAG_HIDDEN);
    split_press(417, 70, 60, 90, 80);
    failures += check(lv_obj_has_state(objects.ui_modulation_sync_switch, LV_STATE_CHECKED), "Mod Sync toggles once");
    lv_dropdown_set_selected(objects.ui_modulation_ts_dropdown, 3);
    run_for(200);
    drag(125, 345, 220);
    failures += check(lv_dropdown_get_selected(objects.ui_modulation_ts_dropdown) > 3, "turn synced note subdivision");
    save_screenshot(directory, "sync");
    tap(40, 25);
    hold(300, 390, 800);
    failures += check(lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 2, "Amp knobs");
    failures += check(loaded_tab == 2 && loaded_width == 190, "Amp starts with four dials after Mod");
    save_screenshot(directory, "amp");
    tap(374, 25);
    failures += check(display_cabinet_is_open(), "open Mics from Amp");
    if (fake_controller_param(TONEX_PARAM_CABINET_TYPE) != TONEX_CABINET_VIR)
    {
        save_screenshot(directory, "mic_switch");
        tap(515, 85);
    }
    failures += check(fake_controller_param(TONEX_PARAM_CABINET_TYPE) == TONEX_CABINET_VIR, "enable VIR");
    save_screenshot(directory, "mics");
    tap(92, 82);
    tap(93, 140);
    failures += check(fake_controller_param(TONEX_PARAM_VIR_MIC_1) == 1 &&
                      fake_controller_param(TONEX_PARAM_VIR_MIC_2) == 0, "cycle both mic types");
    drag_to(392, 229, 470, 229);
    drag_to(702, 390, 630, 390);
    drag_to(420, 75, 522, 75);
    failures += check(fake_controller_param(TONEX_PARAM_VIR_MIC_1_X) > 6 &&
                      fake_controller_param(TONEX_PARAM_VIR_MIC_2_Z) < 3 &&
                      fake_controller_param(TONEX_PARAM_VIR_BLEND) > 45, "mic positions and blend");
    save_screenshot(directory, "mics_changed");
    tap(500, 25);
    save_screenshot(directory, "mic_help");
    tap(580, 25);
    failures += check(display_cabinet_is_open() && !lv_obj_get_child_cnt(lv_layer_top()), "back to Mics");
    run_for(500); // Same location as the help close button, past the recontact guard.
    tap(580, 25);
    failures += check(!display_cabinet_is_open(), "back to Amp");
    uint32_t entries = fake_controller_value_entries();
    int gain = lv_slider_get_value(objects.ui_amplifier_gain_slider);
    drag_to(100, 335, 740, 56);
    failures += check(lv_scr_act() == objects.settings && lv_slider_get_value(objects.ui_amplifier_gain_slider) > gain &&
                      fake_controller_last_sent_value() == lv_slider_get_value(objects.ui_amplifier_gain_slider) &&
                      fake_controller_value_entries() == entries, "gain drag across close stays on knob and sends");
    split_press(658, 70, 65, 95, 75);
    failures += check(tools_visible(), "split tap opens amp tools once");
    save_screenshot(directory, "tools");
    tap(75, 110);
    save_screenshot(directory, "reset");
    failures += check(lv_obj_get_child_cnt(lv_layer_top()), "undo asks which tone");
    run_for(550);
    tap(580, 25);
    failures += check(!lv_obj_get_child_cnt(lv_layer_top()), "cancel closes the question");
    run_for(550);
    failures += check(tools_visible(), "amp tools stay open after refresh");
    tap(526, 25);
    failures += check(!tools_visible(), "one tap returns to knobs");
    tap(40, 25);
    tap(80, 140);
    failures += check(lv_scr_act() == objects.settings && lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 3, "EQ knobs");
    save_screenshot(directory, "eq");
    tap(250, 24);
    save_screenshot(directory, "freq");
    float before = fake_controller_param(TONEX_PARAM_EQ_MID_FREQ);
    drag(400, 330, 235);
    failures += check(fake_controller_param(TONEX_PARAM_EQ_MID_FREQ) > before, "adjust mid frequency without graph");
    tap(152, 25);
    int mid = lv_slider_get_value(objects.ui_eq_mid_slider);
    drag(295, 290, 405);
    failures += check(lv_slider_get_value(objects.ui_eq_mid_slider) < mid, "return to EQ tone");
    tap(40, 25);
    hold(685, 390, 800);
    save_screenshot(directory, "reverb");
    split_press(290, 75, 70, 95, 80);
    failures += check(lv_dropdown_get_selected(objects.ui_reverb_model_dropdown) == 1, "Reverb advances one model");
    int time = lv_slider_get_value(objects.ui_reverb_time_slider);
    drag(300, 360, 195);
    failures += check(lv_slider_get_value(objects.ui_reverb_time_slider) != time, "adjust reverb time without graph");
    tap(595, 25);
    failures += check(lv_scr_act() == objects.screen1, "close knobs to home");

    tap(340, 140);
    save_screenshot(directory, "scene");
    split_tap(695, 309);
    failures += check(solo_boost_is_on(), "scene boost");
    tap(550, 100);
    tap(575, 28);

    tap(490, 140);
    failures += check(display_performance_is_open(), "performance");
    save_screenshot(directory, "performance");
    split_press(740, 240, 65, 90, 65);
    failures += check(control_get_current_preset_order_index() == preset+1, "performance next once");
    tap(40, 80);
    failures += check(control_get_current_preset_order_index() == preset, "performance previous");
    uint16_t slot = control_get_current_preset_index();
    tone_scenes_capture(slot, 1);
    tone_scenes_capture(slot, 0);
    tap(260, 92);
    bool changed;
    failures += check(tone_scenes_get_current(slot, &changed) == 1, "performance lead");
    split_press(610, 255, 65, 90, 65);
    failures += check(solo_boost_is_on(), "performance boost once");
    setlist_add(slot);
    setlist_add(4);
    setlist_add(0);
    tSetlistSong song = {.preset = 4, .title = "다섯 개의 달빛"};
    for (uint8_t index = 0; index < setlist_get_count(); index++)
    {
        if (setlist_get(index) == 4) setlist_set_song(index, &song);
    }
    tap(155, 145);
    failures += check(display_setlist_is_open(), "open setlist from performance");
    save_screenshot(directory, "setlist");
    split_tap(619, 193);
    failures += check(setlist_get_count() == 4, "append to setlist");
    tap(331, 149);
    failures += check(setlist_get_count() == 3, "remove last row after auto-scroll");
    click(625, 30);
    failures += check(setlist_is_started() && !display_setlist_is_open(), "start setlist from editor");
    run_for(350);
    save_screenshot(directory, "performance_set");
    tap(292, 143);
    failures += check(display_lock_is_open(), "performance locked");
    save_screenshot(directory, "performance_lock");
    tap(590, 76);
    tap(480, 143);
    failures += check(display_lock_is_open() && control_get_current_preset_order_index() == preset, "lock shields controls");
    broken_hold(555, 400);
    failures += check(!display_lock_is_open() && display_performance_is_open(), "unlock without exiting");
    tap(590, 75);
    failures += check(control_get_current_preset_index() == 4, "performance next setlist song");
    tap(40, 75);
    tap(450, 143);
    failures += check(display_performance_is_open(), "short exit tap ignored");
    hold(555, 400, 645);
    failures += check(display_performance_is_open(), "release grace cannot finish an early exit");
    split_press(556, 400, 345, 70, 450);
    failures += check(!setlist_is_started(), "exit stops setlist");
    failures += check(!display_performance_is_open(), "leave performance");
    tap(602, 140);
    save_screenshot(directory, "more");
    uint32_t taps = fake_controller_tempo_taps();
    split_tap(497, 311);
    failures += check(fake_controller_tempo_taps() == taps + 1, "tap tempo");
    for (int i = 0; i < 2; i++)
    {
        tap(i ? 550 : 235, 105);
        lv_obj_t* modal = lv_obj_get_child(lv_layer_top(), -1);
        failures += check(modal != NULL, i ? "help dialog" : "save dialog");
        if (modal)
        {
            save_screenshot(directory, i ? "help" : "save");
            tap(580, 25);
            failures += check(!lv_obj_get_child_cnt(lv_layer_top()), "dismiss dialog");
        }
    }
    tap(76, 110);
    failures += check(lv_scr_act() == objects.settings && lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 7, "global settings");
    failures += check(loaded_tab == 7 && loaded_width == 190, "Global ready on load");
    save_screenshot(directory, "global");
    uint32_t sent = fake_controller_sent_values();
    int bpm = lv_slider_get_value(objects.ui_bpm_slider);
    bool bypass = lv_obj_has_state(objects.ui_cab_bypass_switch, LV_STATE_CHECKED);
    for (int gap = 55; gap <= 135; gap += 80)
    {
        sim_pointer = (lv_point_t){150, 125};
        sim_is_pressed = true;
        run_for(95);
        sim_is_pressed = false;
        run_for(gap);
        sim_pointer.y = 162;
        sim_is_pressed = true;
        run_for(65);
        sim_pointer.y += 34;
        run_for(170);
        sim_is_pressed = false;
        run_for(350);
        bypass = !bypass;
        failures += check(lv_obj_has_state(objects.ui_cab_bypass_switch, LV_STATE_CHECKED) == bypass &&
                          fake_controller_sent_values() == sent && lv_slider_get_value(objects.ui_bpm_slider) == bpm,
                          "header recontact cannot turn the dial below");
    }
    sim_pointer = (lv_point_t){100, 290};
    sim_is_pressed = true;
    run_for(60);
    sim_pointer.y -= 13;
    run_for(100);
    failures += check(lv_slider_get_value(objects.ui_bpm_slider) == bpm, "under six panel pixels is not a drag");
    sim_pointer.y -= 10;
    run_for(60);
    int moved_bpm = lv_slider_get_value(objects.ui_bpm_slider);
    sim_pointer.y -= 4;
    run_for(60);
    failures += check(moved_bpm > bpm && lv_slider_get_value(objects.ui_bpm_slider) > moved_bpm,
                      "fine motion works after drag starts");
    sim_is_pressed = false;
    run_for(350);
    lv_obj_t* switches[] = {objects.ui_cab_bypass_switch, objects.ui_direct_monitor_switch, objects.ui_tempo_source_switch};
    const int centers[] = {192, 365, 534};
    for (int i = 0; i < 3; ++i)
    {
        bool on = lv_obj_has_state(switches[i], LV_STATE_CHECKED);
        split_press(centers[i], 75, 65, 85, 65);
        failures += check(lv_obj_has_state(switches[i], LV_STATE_CHECKED) != on, "Global split tap toggles once");
    }
    save_screenshot(directory, "global_on");
    lv_obj_t* sliders[] = {objects.ui_bpm_slider, objects.ui_input_trim_slider,
        objects.ui_tuning_reference_slider, objects.ui_volume_slider};
    for (int i = 0; i < 4; ++i)
    {
        int value = lv_slider_get_value(sliders[i]);
        drag(100 + 198*i, 294, 400);
        failures += check(lv_slider_get_value(sliders[i]) < value &&
                          fake_controller_last_sent_value() == lv_slider_get_value(sliders[i]), "Global dial sends value");
    }
    tap(526, 25);
    save_screenshot(directory, "global_menu");
    tap(110, 108);
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 1, "Global opens device settings");
    save_screenshot(directory, "global_device");
    tap(315, 140);
    save_screenshot(directory, "about");
    tap(482, 25);
    save_screenshot(directory, "about_next");
    tap(580, 25);
    failures += check(!lv_obj_get_child_cnt(lv_layer_top()), "about close");
    tap(110, 108);
    tap(531, 82);
    save_screenshot(directory, "tone_sync");
    tap(578, 25);
    failures += check(!lv_obj_get_child_cnt(lv_layer_top()) && lv_scr_act() == objects.settings,
                      "device close stays on Global");
    tap(45, 25);
    failures += check(lv_scr_act() == objects.settings && !tools_visible(), "Global menu back returns to dials");
    split_press(740, 70, 70, 90, 60);
    failures += check(lv_scr_act() == objects.screen1 && !display_performance_is_open(), "back home");
    tap(210, 140);
    hold(300, 390, 800);
    failures += check(lv_scr_act() == objects.settings && lv_tabview_get_tab_act(objects.ui_settings_tab_view) == 2,
                      "effect controls restored after Global");
    tap(590, 25);

    uint16_t current = control_get_current_preset_index();
    tone_memory_reset();
    tone_memory_preset_loaded(current, "A");
    tone_memory_keep_pedal(current);
    tone_memory_reset();
    tone_memory_preset_loaded(current, "A");
    tone_memory_ask(TONE_MEMORY_DIFFERENT);
    run_for(500);
    save_screenshot(directory, "tone_differs");
    tap(72, 135);
    failures += check(fake_controller_tone_answer() == TONE_ANSWER_PEDAL, "choose pedal tone");
    tone_memory_stop_asking();
    run_for(350);
    tone_memory_ask(TONE_MEMORY_REPLACED);
    run_for(500);
    save_screenshot(directory, "replaced");
    tap(470, 130);
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 1, "tap does not clear scenes");
    hold(580, 365, 850);
    failures += check(fake_controller_tone_answer() == TONE_ANSWER_CLEAR_SCENES, "hold clears scenes");
    tone_memory_stop_asking();
    run_for(350);

    confirmations = 0;
    display_confirm("Reset all settings?",
        "Settings, favorites, setlist and texts return to default, then it restarts.\n"
        "Tones in the pedal stay.", "Reset", CONFIRM_DANGER, confirmed);
    run_for(200);
    save_screenshot(directory, "confirm");
    tap(490, 134);
    hold(600, 373, 600);
    failures += check(confirmations == 0 && lv_obj_get_child_cnt(lv_layer_top()), "short reset rejected");
    sim_pointer = (lv_point_t){600, 375};
    sim_is_pressed = true;
    run_for(350);
    sim_pointer.y = 215;
    run_for(550);
    sim_is_pressed = false;
    run_for(300);
    failures += check(confirmations == 0, "sliding off cancels reset");
    hold(600, 373, 1200);
    failures += check(confirmations == 1 && !lv_obj_get_child_cnt(lv_layer_top()), "long reset fires once");
    display_confirm("Replace this scene?", "The saved tone is replaced by the current one.", "Save", CONFIRM_NORMAL, confirmed);
    run_for(200);
    tap(145, 134);
    failures += check(confirmations == 1 && !lv_obj_get_child_cnt(lv_layer_top()), "dialog cancel");
    display_confirm("Replace this scene?", "The saved tone is replaced by the current one.", "Save", CONFIRM_NORMAL, confirmed);
    run_for(200);
    tap(490, 134);
    failures += check(confirmations == 2 && !lv_obj_get_child_cnt(lv_layer_top()), "normal action on tap");
    lv_obj_t* message = display_toast("Preset changed. Try again.");
    run_for(300);
    save_screenshot(directory, "toast");
    failures += check(lv_obj_is_valid(message), "toast visible");
    run_for(2900);
    failures += check(!lv_obj_is_valid(message), "toast expired");

    failures += check(fake_controller_show_skin(23), "load Friedman skin");
    lv_label_set_text(objects.ui_preset_heading_label, "12: Friedman® BE-100 Deluxe HBE");
    lv_obj_add_flag(objects.ui_usb_status_ok, LV_OBJ_FLAG_HIDDEN);
    run_for(300);
    save_screenshot(directory, "long");
    broken_hold(535, 172);
    failures += check(!lv_obj_has_flag(objects.ui_entry_keyboard, LV_OBJ_FLAG_HIDDEN)
        && !display_preset_list_is_open(), "hold name to edit description");
    save_screenshot(directory, "keyboard");
    lv_textarea_set_text(objects.ui_preset_details_text_area, "");
    split_tap(44, 243);
    failures += check(_lv_txt_get_encoded_length(lv_textarea_get_text(objects.ui_preset_details_text_area)) == 1,
        "interrupted keyboard press inserts one character");
    tap(521, 154);
    failures += check(lv_obj_has_flag(objects.ui_entry_keyboard, LV_OBJ_FLAG_HIDDEN), "cancel note edit");
    failures += check(get_text_problems() == 0, "WS349 text fits");
    return failures;
}
