// Pictures for the manual, see manual/build.py:  simulator.exe --manual DIR
#include <stdio.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "display_dialog.h"
#include "display_help.h"
#include "display_performance.h"
#include "actions.h"
#include "display_preset_list.h"
#include "display_skin_list.h"
#include "effect_clipboard.h"
#include "setlist.h"
#include "ui_language.h"
#include "display_backup.h"
#include "fake_controller.h"
#include "preset_favorites.h"
#include "test_tools.h"
#include "tone_memory.h"
#include "tests.h"
#include "tonex_params.h"
#include "usb_comms.h"

#define TENTHS  10
#define SETTLE  400
#define LOADING 2000
enum { TAB_GATE, TAB_COMP, TAB_AMP, TAB_EQ, TAB_MOD, TAB_DELAY, TAB_REVERB, TAB_GLOBAL };

static const char* output;

static void shoot(const char* name)
{
    run_for(SETTLE);
    save_screenshot(output, name);
}

static void set_knob(lv_obj_t* slider, lv_obj_t* label, int32_t min, int32_t max, int32_t value, const char* text)
{
    lv_slider_set_range(slider, min, max);
    lv_slider_set_value(slider, value, LV_ANIM_OFF);
    lv_label_set_text(label, text);
}

static void set_amp_knob(lv_obj_t* slider, lv_obj_t* label, uint16_t param, float value)
{
    char text[8];

    snprintf(text, sizeof(text), "%.1f", value);
    set_knob(slider, label, 0, 10 * TENTHS, (int32_t)(value * TENTHS), text);
    usb_modify_parameter(param, value);
}

// the text has the format of display_tonex.c
static void fill_in_tone(void)
{
    set_knob(objects.ui_compressor_threshold_slider, objects.ui_compressor_threshold_value, -40, 0, -18, "-18.0 dB");
    set_knob(objects.ui_compressor_attack_slider, objects.ui_compressor_attack_value, 1, 51, 14, "14 ms");
    set_knob(objects.ui_compressor_gain_slider, objects.ui_compressor_gain_value, -30, 10, -6, "-6 dB");
    set_amp_knob(objects.ui_amplifier_gain_slider, objects.ui_amplifier_gain_value, TONEX_PARAM_MODEL_GAIN, 6.5f);
    set_amp_knob(objects.ui_amplifier_volume_slider, objects.ui_amplifier_volume_value, TONEX_PARAM_MODEL_VOLUME, 5);
    set_amp_knob(objects.ui_amplifier_presense_slider, objects.ui_amplifier_presense_value, TONEX_PARAM_MODEL_PRESENCE, 5.5f);
    set_amp_knob(objects.ui_amplifier_depth_slider, objects.ui_amplifier_depth_value, TONEX_PARAM_MODEL_DEPTH, 4);
    set_amp_knob(objects.ui_eq_bass_slider, objects.ui_eq_bass_value, TONEX_PARAM_EQ_BASS, 6);
    set_amp_knob(objects.ui_eq_mid_slider, objects.ui_eq_mid_value, TONEX_PARAM_EQ_MID, 4);
    set_amp_knob(objects.ui_eq_treble_slider, objects.ui_eq_treble_value, TONEX_PARAM_EQ_TREBLE, 6.5f);
    set_knob(objects.ui_eq_mid_qslider, objects.ui_eq_mid_qvalue, 2, 30, 12, "1.2");
    usb_modify_parameter(TONEX_PARAM_EQ_MIDQ, 1.2f);
    set_knob(objects.ui_delay_ts_slider, objects.ui_delay_ts_value, 0, 1000, 380, "380 ms");
    set_knob(objects.ui_delay_feedback_slider, objects.ui_delay_feedback_value, 0, 100, 45, "45%");
    set_knob(objects.ui_delay_mix_slider, objects.ui_delay_mix_value, 0, 100, 60, "60%");
    set_knob(objects.ui_reverb_mix_slider, objects.ui_reverb_mix_value, 0, 100, 50, "50%");
    set_knob(objects.ui_reverb_time_slider, objects.ui_reverb_time_value, 0, 100, 60, "6.0");
    lv_slider_set_range(objects.ui_reverb_time_slider, 0, 10);
    lv_slider_set_value(objects.ui_reverb_time_slider, 6, LV_ANIM_OFF);
    set_knob(objects.ui_reverb_predelay_slider, objects.ui_reverb_predelay_value, 0, 500, 80, "80 ms");
    set_knob(objects.ui_reverb_color_slider, objects.ui_reverb_color_value, -10, 10, 2, "2");
    set_knob(objects.ui_bpm_slider, objects.ui_bpm_value, 40, 240, 120, "120.0");
    set_knob(objects.ui_input_trim_slider, objects.ui_input_trim_value, -15, 15, 0, "0.0 dB");
    set_knob(objects.ui_tuning_reference_slider, objects.ui_tuning_reference_value, 415, 465, 440, "440 Hz");
    set_knob(objects.ui_volume_slider, objects.ui_volume_value, -40, 3, -6, "-6.0 dB");
    lv_label_set_text(objects.ui_bpm_value_label, "120");
    usb_modify_parameter(TONEX_GLOBAL_BPM, 120);
    lv_obj_clear_flag(objects.ui_usb_status_ok, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t* const switches[] = {objects.ui_noise_gate_switch, objects.ui_amp_enable_switch, objects.ui_delay_enable_switch};
    for (size_t index = 0; index < sizeof(switches) / sizeof(switches[0]); index++)
    {
        lv_obj_add_state(switches[index], LV_STATE_CHECKED);
    }
}

static void shoot_tab(uint16_t tab, lv_obj_t* power, const char* name)
{
    lv_tabview_set_act(objects.ui_settings_tab_view, tab, LV_ANIM_OFF);
    if (power != NULL)
    {
        lv_obj_add_state(power, LV_STATE_CHECKED);
    }
    shoot(name);
}

static void shoot_graph(uint16_t tab, int x, int y, const char* name)
{
    lv_tabview_set_act(objects.ui_settings_tab_view, tab, LV_ANIM_OFF);
    run_for(SETTLE);
    click(x, y);
    shoot(name);
    click(718, 30);
    run_for(SETTLE);
}

static void shoot_note_and_picture(void)
{
    const char* note = ui_language_is_english() ? "Neck pickup, tone 7" : "넥 픽업, 톤 7";

    action_enable_skin_edit(NULL);
    lv_textarea_set_text(objects.ui_preset_details_text_area, note);
    shoot("note");
    lv_event_send(objects.ui_entry_keyboard, LV_EVENT_CANCEL, NULL);
    run_for(SETTLE);
    lv_textarea_set_text(objects.ui_preset_details_text_area, note);
    shoot("main_note");
    lv_textarea_set_text(objects.ui_preset_details_text_area, "");
    run_for(SETTLE);
    display_skin_list_open();
    run_for(LOADING);
    shoot("pictures");
    click(718, 30);
    run_for(SETTLE);
}

static void shoot_settings(void)
{
    lv_scr_load(objects.settings);
    shoot_tab(TAB_GATE, NULL, "gate");
    shoot_tab(TAB_COMP, objects.ui_compressor_enable_switch, "comp");
    shoot_tab(TAB_AMP, NULL, "amp");
    shoot_tab(TAB_EQ, NULL, "eq");
    shoot_tab(TAB_MOD, objects.ui_modulation_enable_switch, "mod");
    shoot_tab(TAB_DELAY, NULL, "delay");
    shoot_tab(TAB_REVERB, objects.ui_reverb_enable_switch, "reverb");
    shoot_tab(TAB_GLOBAL, NULL, "global");

    shoot_graph(TAB_GATE, 200, 360, "gate_graph");
    shoot_graph(TAB_COMP, 200, 360, "comp_graph");
    shoot_graph(TAB_EQ, 300, 360, "eq_graph");
    shoot_graph(TAB_DELAY, 700, 350, "delay_graph");
    shoot_graph(TAB_REVERB, 400, 350, "reverb_graph");

    lv_tabview_set_act(objects.ui_settings_tab_view, TAB_AMP, LV_ANIM_OFF);
    run_for(SETTLE);
    press(100, 225);
    shoot("zoom");
    release();
    run_for(SETTLE);
    click(630, 450);
    display_dialog_close();
    usb_modify_parameter(TONEX_PARAM_CABINET_TYPE, TONEX_CABINET_VIR);
    lv_dropdown_set_selected(objects.ui_cabinet_model_dropdown, TONEX_CABINET_VIR);
    run_for(SETTLE);
    click(550, 365);
    shoot("mics");
    click(718, 30);
    run_for(SETTLE);
    lv_tabview_set_act(objects.ui_settings_tab_view, TAB_EQ, LV_ANIM_OFF);
    run_for(SETTLE);
    click(90, 450);
    shoot("undo");
    display_dialog_close();
    run_for(SETTLE);
    lv_tabview_set_act(objects.ui_settings_tab_view, TAB_DELAY, LV_ANIM_OFF);
    run_for(SETTLE);
    effect_clipboard_copy(TONE_EFFECT_DELAY, 3);
    click(485, 450);
    shoot("copy");
    display_dialog_close();
    run_for(SETTLE);
    lv_tabview_set_act(objects.ui_settings_tab_view, TAB_GLOBAL, LV_ANIM_OFF);
    run_for(SETTLE);
    click(250, 450);
    shoot("device");
    display_dialog_close();
    run_for(SETTLE);
}

// from the open performance mode, and back to it
static void shoot_setlist(void)
{
    click(92, 41);
    run_for(SETTLE);
    click(600, 200);
    click(600, 312);
    click(600, 88);
    shoot("setlist");

    tSetlistSong song = {.preset = 2, .scene = 2, .bpm = 120};
    snprintf(song.title, sizeof(song.title), "%s", ui_language_is_english() ? "Opening song" : "첫 곡");
    setlist_set_song(0, &song);
    click(150, 88);
    shoot("song");
    display_dialog_close();
    run_for(SETTLE);
    click(255, 30);
    shoot("setlists");
    display_dialog_close();
    run_for(SETTLE);
    click(625, 30);
    shoot("performance_setlist");
    click(708, 41);
    shoot("lock");
    hold(400, 415, 2000);
    run_for(SETTLE);
}

static void shoot_performance(void)
{
    display_performance_open();
    click(302, 288);
    run_for(4000);
    shoot("performance");
    click(694, 288);
    shoot("performance_boost");
    click(694, 288);
    shoot_setlist();
    hold(400, 420, 800);
    run_for(SETTLE);
}

static void shoot_scenes(void)
{
    uint16_t preset = (uint16_t)control_get_current_preset_index();

    usb_modify_parameter(TONEX_PARAM_NOISE_GATE_ENABLE, 1);
    usb_modify_parameter(TONEX_PARAM_MODEL_AMP_ENABLE, 1);
    lv_scr_load(objects.screen1);
    run_for(SETTLE);
    hold(89, 334, 800);
    usb_modify_parameter(TONEX_PARAM_DELAY_ENABLE, 1);
    usb_modify_parameter(TONEX_PARAM_MODEL_GAIN, 8);
    click(726, 334);
    shoot("save_lead");
    display_dialog_close();
    run_for(SETTLE);
    hold(252, 334, 800);
    run_for(4000);
    shoot("scenes");
    usb_modify_parameter(TONEX_PARAM_REVERB_ENABLE, 1);
    usb_modify_parameter(TONEX_PARAM_COMP_ENABLE, 1);
    hold(415, 334, 800);
    run_for(4000);
    click(578, 334);
    shoot("scenes_boost");
    click(578, 334);
    click(726, 334);
    shoot("save");
    display_dialog_close();
    run_for(SETTLE);
    display_backup_open();
    shoot("backup");
    display_dialog_close();
    run_for(SETTLE);
    shoot_performance();

    tone_memory_reset();
    tone_memory_preset_loaded(preset, "A");
    tone_memory_keep_pedal(preset);
    usb_modify_parameter(TONEX_PARAM_EQ_BASS_FREQ, 100);
    usb_modify_parameter(TONEX_PARAM_EQ_TREBLE_FREQ, 1200);
    tone_memory_ask(TONE_MEMORY_DIFFERENT);
    shoot("tone_differs");
    tone_memory_stop_asking();
    usb_modify_parameter(TONEX_PARAM_EQ_BASS_FREQ, 300);
    usb_modify_parameter(TONEX_PARAM_EQ_TREBLE_FREQ, 1900);
    run_for(SETTLE);
    printf("scenes of preset %d\n", preset);
}

int take_manual_shots(const char* directory)
{
    output = directory;
    control_request_preset_index(2);
    fill_in_tone();
    shoot("main");
    shoot_note_and_picture();

    preset_favorites_set(2, true);
    preset_favorites_set(3, true);
    display_preset_list_open();
    shoot("list");
    click(720, 33);
    display_help_open(HELP_MAIN);
    shoot("help_main");
    display_dialog_close();

    shoot_scenes();
    shoot_settings();

    lv_scr_load(objects.screen1);
    run_for(SETTLE);
    lv_obj_add_state(objects.ui_modulation_post_switch, LV_STATE_CHECKED);
    lv_obj_add_state(objects.ui_delay_post_switch, LV_STATE_CHECKED);
    fake_controller_show_skin(30);
    shoot("main_post");

    lv_tabview_set_act(objects.ui_settings_tab_view, TAB_AMP, LV_ANIM_OFF);
    lv_scr_load(objects.settings);
    run_for(SETTLE);
    control_request_preset_index(4);
    shoot("notice");
    return get_text_problems() == 0 ? 0 : 1;
}
