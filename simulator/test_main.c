#include <stdio.h>
#include <time.h>
#include "skin_order.h"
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
#include "sim_screen.h"
#include "test_tools.h"
#include "sim_screen.h"
#include "esp_partition.h"
#include "skin_image.h"
#include "tests.h"
#include "ui_language.h"

#define CHAIN_Y     249
#define SETTINGS_BAR_Y 425
#define SAVE_LINE_X 180
#define TILE(place) (50 + 100 * (place))

// without Post: Gate, Comp, Mod, Delay, EQ, Amp, Cab, Reverb
enum { GATE, COMP, MOD, DELAY, EQ, AMP, CAB, REVERB };

static int test_keyboard(const char* directory);

static int test_chain(const char* directory)
{
    int failures = 0;

    split_tap(TILE(AMP), CHAIN_Y);
    failures += check(lv_obj_has_state(objects.ui_amp_enable_switch, LV_STATE_CHECKED), "a tap switches the amplifier on");
    click(TILE(CAB), CHAIN_Y);
    failures += check(lv_dropdown_get_selected(objects.ui_cabinet_model_dropdown) == 2, "a tap switches the cabinet off");
    click(TILE(CAB), CHAIN_Y);
    uint16_t type = lv_dropdown_get_selected(objects.ui_cabinet_model_dropdown);
    lv_dropdown_set_selected(objects.ui_cabinet_model_dropdown, TONEX_CABINET_VIR);
    click(TILE(CAB), CHAIN_Y);
    failures += check(lv_dropdown_get_selected(objects.ui_cabinet_model_dropdown) == TONEX_CABINET_DISABLED, "also a VIR cabinet");
    click(TILE(CAB), CHAIN_Y);
    failures += check(lv_dropdown_get_selected(objects.ui_cabinet_model_dropdown) == TONEX_CABINET_VIR, "which is a VIR cabinet again after the next tap");
    lv_dropdown_set_selected(objects.ui_cabinet_model_dropdown, type);
    click(TILE(GATE), CHAIN_Y);
    click(TILE(DELAY), CHAIN_Y);
    run_for(200);
    failures += check(is_screen_complete(), "main screen after switching effects");
    save_screenshot(directory, "main_effects_on");

    broken_hold(TILE(DELAY), CHAIN_Y);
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
    split_tap(220, 25);
    failures += check(fake_controller_tempo_taps() == taps + 1, "one beat across a contact gap");
    sim_pointer = (lv_point_t){220, 25};
    sim_is_pressed = true;
    run_for(100);
    sim_is_pressed = false;
    run_for(150);
    hold(220, 25, 100);
    failures += check(fake_controller_tempo_taps() == taps + 3, "two distinct beats at 240 BPM");
    broken_hold(220, 25);
    failures += check(fake_controller_tempo_taps() == taps + 4, "a broken hold adds only one beat");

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
    if (sim_compact)
    {
        interrupted_click(745, 450, 100, 100);
        failures += check(lv_scr_act() == objects.screen1, "Global Close cannot reopen Settings");
        lv_scr_load(objects.screen1);
        run_for(500);
        interrupted_click(745, 450, 650, 320);
        failures += check(lv_scr_act() == objects.settings, "Settings cannot activate the newly exposed Close");
        lv_scr_load(objects.settings);
        run_for(500);
        click(745, 450);
        click(745, 450);
        failures += check(lv_scr_act() == objects.settings, "separate Close and Settings taps still work");
    }
    lv_tabview_set_act(objects.ui_settings_tab_view, 0, LV_ANIM_OFF);
    lv_scr_load(objects.screen1);
    run_for(200);
    return failures;
}

static int test_skin_scroll(const char* directory, lv_obj_t* popup)
{
    int failures = 0;
    lv_obj_t* list = lv_obj_get_child(popup, -1);
    const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "skins");
    bool rows = part && part->size >= 56 && memcmp(part->data + 32, "ROW1", 4) == 0;
    drag(300, 180, 440);
    failures += check(lv_obj_is_valid(popup), "a swipe in a short list doesn't choose a picture");
    drag(300, 420, 150);
    failures += check(lv_obj_is_valid(popup) && (lv_obj_get_scroll_y(list) <= 1), "a short list stays where it is");
    swipe(500, 200, 200);
    failures += check(lv_obj_is_valid(popup), "a swipe sideways doesn't choose a picture");
    if (!lv_obj_is_valid(popup))
    {
        return failures;
    }
    click(400, 84);
    run_for(600);
    failures += check(lv_obj_get_child_cnt(list) == 2, "one cached surface even with older skin rows");
    // it opens at the picture that is selected
    int bottom = lv_obj_get_scroll_y(list) + lv_obj_get_scroll_bottom(list);
    clock_t start = clock();
    for (int i = 1; i <= 60; i++)
    {
        lv_obj_scroll_to_y(list, i * bottom / 60, LV_ANIM_OFF);
        run_for(32);
    }
    printf("Skin list %s 60 scroll steps %.2f ms CPU\n", rows ? "rows" : "legacy", 1000.0 * (clock() - start) / CLOCKS_PER_SEC);
    failures += check(is_screen_complete(), "all rows after scrolling to the end");
    save_screenshot(directory, "skin_list_end");
    uint32_t section = 2;
    while (rows && section < SKIN_SECTIONS - 1 && (skin_section_start(section + 1) - skin_section_start(section)) % 4 == 0)
    {
        section++;
    }
    if (rows)
    {
        click(80 + section * 160, 84);
        run_for(600);
        lv_obj_scroll_to_y(list, lv_obj_get_scroll_y(list) + lv_obj_get_scroll_bottom(list), LV_ANIM_OFF);
        run_for(200);
        click(700, 440);
        failures += check(lv_obj_is_valid(popup), "the empty last cell is ignored");
        click(400, 84);
        run_for(600);
        lv_obj_scroll_to_y(list, bottom, LV_ANIM_OFF);
        run_for(200);
    }
    if (sim_compact)
    {
        // the bass amps, the longest section
        click(560, 84);
        run_for(600);
        const int end = lv_obj_get_scroll_y(list) + lv_obj_get_scroll_bottom(list);
        lv_obj_scroll_to_y(list, end, LV_ANIM_OFF);
        run_for(200);
        // A brief gap before the first motion must not select the cell under the finger.
        sim_pointer = (lv_point_t){300, 180};
        sim_is_pressed = true;
        run_for(90);
        sim_is_pressed = false;
        run_for(40);
        sim_is_pressed = true;
        sim_pointer.y = 250;
        run_for(90);
        sim_pointer.y = 310;
        run_for(60);
        release();
        failures += check(lv_obj_is_valid(popup) && lv_obj_get_scroll_y(list) < end,
            "interrupted list drag scrolls without selecting a skin");
        if (!lv_obj_is_valid(popup))
            return failures;
        lv_obj_scroll_to_y(list, end, LV_ANIM_OFF);
        run_for(200);
        sim_pointer = (lv_point_t){300, 160};
        sim_is_pressed = true;
        run_for(90);
        for (int i = 0; i < 4; i++)
        {
            sim_pointer.y += 12;
            run_for(10);
        }
        sim_is_pressed = false;
        run_for(45);
        failures += check(lv_obj_is_scrolling(list), "flick keeps moving after release");
        click(300, 180);
        failures += check(lv_obj_is_valid(popup) && !lv_obj_is_scrolling(list),
            "stationary contact stops inertia without selecting a skin");
        if (!lv_obj_is_valid(popup))
            return failures;
        click(400, 84);
        run_for(600);
        lv_obj_scroll_to_y(list, bottom, LV_ANIM_OFF);
        run_for(200);
    }
    drag(300, 180, 440);
    failures += check(lv_obj_is_valid(popup) && lv_obj_get_scroll_y(list) < bottom,
        "dragging the list scrolls without choosing a picture");
    lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
    run_for(200);
    failures += check(is_screen_complete(), "first rows after the cache wraps");
    hold(300, 28, 650);
    failures += check(lv_obj_get_child_cnt(lv_layer_sys()) > 0, "long press in the header shows timings");
    run_for(4000);
    click(240, 84);
    run_for(300);
    return failures;
}

static int test_skin_list(const char* directory)
{
    int failures = 0;

    const uint8_t second_row = SkinOrder[skin_section_start(1) + 5];
    const uint32_t last_section = SKIN_SECTIONS - 1;
    unsigned children = lv_obj_get_child_cnt(lv_scr_act());
    uint32_t preset = control_get_current_preset_order_index();
    // A momentary loss of contact must not turn the first sample into a tap.
    sim_pointer = (lv_point_t){220, 140};
    sim_is_pressed = true;
    run_for(90);
    if (sim_compact)
    {
        sim_is_pressed = false;
        run_for(30);
    }
    sim_pointer.x = 180;
    sim_is_pressed = true;
    run_for(90);
    sim_pointer.x = 220;
    run_for(90);
    release();
    failures += check(control_get_current_preset_order_index() == preset + 1 &&
        lv_obj_get_child_cnt(lv_scr_act()) == children && !lv_obj_get_child_cnt(lv_layer_top()),
        "a picture swipe that returns to its start changes preset once without a tap");
    swipe(110, 310, 140);
    failures += check(control_get_current_preset_order_index() == preset, "right picture swipe goes back once");
    drag_to(210, 140, 190, 140);
    failures += check(control_get_current_preset_order_index() == preset &&
        lv_obj_get_child_cnt(lv_scr_act()) == children && !lv_obj_get_child_cnt(lv_layer_top()),
        "a short picture drag neither opens the list nor changes preset");
    click(200, 150);
    run_for(1500);
    lv_obj_t* parent = lv_obj_get_child_cnt(lv_scr_act()) > children ? lv_scr_act() : lv_layer_top();
    lv_obj_t* popup = lv_obj_get_child(parent, -1);
    save_screenshot(directory, "skin_list");
    if (!popup)
    {
        return check(false, "picture opens a list");
    }
    failures += test_skin_scroll(directory, popup);
    if (!lv_obj_is_valid(popup))
        return failures;
    failures += check(lv_obj_is_valid(popup), "touching the picture shows all of them");
    click(300, 240);
    run_for(300);
    failures += check((control_get_current_skin() == second_row) && (lv_obj_get_child_cnt(lv_scr_act()) == children && lv_obj_get_child_cnt(lv_layer_top()) == 0), "choosing one closes the list");
    uint32_t order_index = control_get_current_preset_order_index();
    click(200, 150);
    control_request_preset_index((uint8_t)(order_index + 1));
    click(500, 240);
    run_for(300);
    failures += check(control_get_current_skin() == second_row, "a picture isn't given to another preset");
    control_request_preset_index((uint8_t)order_index);
    run_for(4000);
    click(200, 150);
    run_for(50);
    click(620, 30);
    run_for(300);
    failures += check((control_get_current_skin() == 0) && (lv_obj_get_child_cnt(lv_scr_act()) == children && lv_obj_get_child_cnt(lv_layer_top()) == 0), "back to the one that fits, before all are loaded");
    // The last row must stay selectable after a full scroll and reopen.
    click(200, 150);
    run_for(1200);
    popup = lv_obj_get_child(parent, -1);
    lv_obj_t* list = lv_obj_get_child(popup, -1);
    for (uint32_t section = 0; section < SKIN_SECTIONS; section++)
    {
        char name[24];

        snprintf(name, sizeof(name), "skin_section_%u", (unsigned)section);
        click(80 + section * 160, 84);
        run_for(600);
        save_screenshot(directory, name);
        failures += check(is_screen_complete() && lv_obj_is_valid(popup) && lv_obj_get_scroll_y(list) == 0, name);
    }
    lv_obj_scroll_to_y(list, lv_obj_get_scroll_y(list) + lv_obj_get_scroll_bottom(list), LV_ANIM_OFF);
    run_for(200);
    click(110 + ((SkinOrderCount - 1 - skin_section_start(last_section)) % 4) * 194, 440);
    failures += check(control_get_current_skin() == SkinOrder[SkinOrderCount - 1], "last pedal after scrolling");
    click(200, 150);
    run_for(150);
    popup = lv_obj_get_child(parent, -1);
    list = lv_obj_get_child(popup, -1);
    failures += check(lv_obj_get_scroll_bottom(list) <= 3, "the selected pedal is visible after reopening");
    save_screenshot(directory, "skin_reopened");
    click(240, 84);
    run_for(300);
    click(110, 150);
    run_for(300);
    failures += check(control_get_current_skin() == SkinOrder[skin_section_start(1)], "first picture of another section");
    click(200, 150);
    run_for(150);
    click(620, 30);
    run_for(300);
    return failures;
}

// Mutate only the in-memory copy. Leave legacy packs usable for UI tests.
static int test_skin_blocks(void)
{
    const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "skins");
    if (!part || part->size < 816 || memcmp(part->data, "TLZ4", 4) != 0)
    {
        return 0;
    }
    tSkinImage main_slot = {0};
    tSkinImage temporary = {0};
    lv_img_header_t header;
    uint8_t* data = part->data;
    uint32_t offset;
    memcpy(&offset, data + 800, sizeof(offset));
    if (!skin_image_open(&main_slot, 0, &header) || offset > part->size - 3)
    {
        skin_image_close(&main_slot);
        return check(false, "first compressed picture is valid");
    }
    int failures = 0;
    uint8_t original[3];
    memcpy(original, data + offset, sizeof(original));
    memset(data + offset, 0, sizeof(original));
    failures += check(!skin_image_open(&temporary, 0, &header), "reject zero match distance");
    memcpy(data + offset, original, sizeof(original));

    // Version, count, file size, block offset, stored size, raw size, CRC.
    const size_t fields[] = {8, 16, 24, 800, 804, 808, 812};
    bool rejected = true;
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
    {
        data[fields[i] + 3] ^= 0x80;
        rejected &= skin_image_open(&temporary, 0, &header) == NULL;
        data[fields[i] + 3] ^= 0x80;
    }
    failures += check(rejected, "reject damaged skin metadata and checksums");
    failures += check(skin_image_open(&temporary, 0, &header) && temporary.buffer != main_slot.buffer
        && memcmp(main_slot.buffer, temporary.buffer, 4 + header.w * header.h * 3) == 0,
        "separate display and thumbnail buffers survive a failed load");
    skin_image_close(&temporary);
    skin_image_close(&main_slot);
    return failures;
}

static int test_skins(const char* directory)
{
    int failures = 0;
    bool is_valid = true;
    failures += test_skin_blocks();

    for (uint32_t skin = 0; skin < SKIN_MAX; skin++)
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

static void tap_note_keys(const char* const* names, int count)
{
    tap_keys(objects.ui_entry_keyboard, names, count);
}

static bool is_typed(const char* const* names, int count, const char* expected)
{
    tap_note_keys(names, count);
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
    if (ui_language_is_english())
    {
        // it starts with the letters of the language
        tap_note_keys((const char* const[]){"한글"}, 1);
    }
    lv_textarea_set_text(objects.ui_preset_details_text_area, "");
    int failures = check(TYPED("한글 톤", "ㅎ", "ㅏ", "ㄴ", "ㄱ", "ㅡ", "ㄹ", " ", "ㅌ", "ㅗ", "ㄴ"), "typing Korean");
    save_screenshot(directory, "main_keyboard_korean");
    failures += check(TYPED("한글 토", LV_SYMBOL_BACKSPACE), "Backspace takes back one key");
    failures += check(TYPED("한글 토꺼", LV_SYMBOL_UP, "ㄱ", "ㄲ", "ㅓ", "ㅓ", LV_SYMBOL_BACKSPACE), "shift is for one letter");
    failures += check(TYPED("한글 토꺼aB", "영어", "a", LV_SYMBOL_UP, "B"), "switching to English");
    save_screenshot(directory, "main_keyboard_english");
    failures += check(TYPED("한글 토꺼aB1!ㅏ", "한글", "1#", "1", "!", LV_SYMBOL_LOOP, "ㅏ"), "signs, and back to Korean");
    tap_note_keys((const char* const[]){"1#"}, 1);
    save_screenshot(directory, "main_keyboard_signs");
    tap_note_keys((const char* const[]){LV_SYMBOL_LOOP}, 1);
    for (int count = 0; count < 40; count++)
    {
        tap_note_keys((const char* const[]){"ㅁ", "ㅏ"}, 2);
    }
    size_t length = strlen(lv_textarea_get_text(objects.ui_preset_details_text_area));
    failures += check((length <= 63) && (length > 60), "the text stops at the length that can be saved");
    return failures;
}

// first row of the line left of a button in the bar of the settings
static int find_line_top(int x)
{
    int y = SETTINGS_BAR_Y;

    // its color changes while the button is touched
    while ((y < HEIGHT) && (sim_framebuffer[y * WIDTH + x].full == sim_framebuffer[(y - 1) * WIDTH + x].full))
    {
        y++;
    }
    return y;
}

// too short for a long press
static void touch(int x, int y)
{
    sim_pointer.x = (lv_coord_t)x;
    sim_pointer.y = (lv_coord_t)y;
    sim_is_pressed = true;
    run_for(150);
}

// what is touched moves down, but nothing else, and nothing stays behind
static int test_press(const char* directory)
{
    int failures = 0;

    for (int count = 0; count < 2; count++)
    {
        touch(TILE(DELAY), CHAIN_Y);
        failures += check(is_screen_complete(), "a touched effect is drawn completely");
        release();
        failures += check(is_screen_complete(), "and after letting go");
    }

    hold(TILE(DELAY), CHAIN_Y, 800);
    run_for(200);
    int top = find_line_top(SAVE_LINE_X);
    touch(SAVE_LINE_X + 80, 450);
    save_screenshot(directory, "press_save");
    failures += check((top < HEIGHT) && (find_line_top(SAVE_LINE_X) == top), "the line next to a touched button stays");
    failures += check(is_screen_complete(), "a touched button is drawn completely");
    release();
    failures += check(is_screen_complete(), "and after letting it go");
    display_dialog_close();
    run_for(200);
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 0, "nothing covers the tabs");

    touch(TILE(GATE), 40);
    failures += check(is_screen_complete(), "a touched tab is drawn completely");
    release();
    failures += check(is_screen_complete(), "and the page that it opens");
    lv_scr_load(objects.screen1);
    run_for(200);
    return failures;
}

int test_main(const char* directory)
{
    int failures = 0;

    run_for(500);
    failures += test_chain(directory);
    failures += test_buttons(directory);
    failures += test_skins(directory);
    failures += test_press(directory);

    // as before, for the tests that follow
    lv_obj_clear_state(objects.ui_amp_enable_switch, LV_STATE_CHECKED);
    lv_obj_clear_state(objects.ui_noise_gate_switch, LV_STATE_CHECKED);
    lv_obj_clear_state(objects.ui_delay_enable_switch, LV_STATE_CHECKED);
    return failures;
}
