// Lock and setlist of the performance mode, and the choice of the language
#include <stdio.h>
#include <string.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "display_dialog.h"
#include "display_language.h"
#include "display_lock.h"
#include "display_performance.h"
#include "setlist.h"
#include "ui_language.h"
#include "test_tools.h"
#include "tests.h"

static int test_lock(const char* directory)
{
    int failures = 0;
    uint32_t preset = control_get_current_preset_order_index();

    click(710, 40);
    failures += check(display_lock_is_open(), "Lock button");
    save_screenshot(directory, "lock");
    click(650, 410);
    click(100, 280);
    swipe(600, 200, 100);
    hold(80, 40, 800);
    failures += check((control_get_current_preset_order_index() == preset) && display_lock_is_open(), "touches do nothing while it is locked");
    failures += check(lv_obj_get_child_cnt(lv_layer_top()) == 0, "and open nothing");
    control_request_preset_up();
    run_for(300);
    failures += check(control_get_current_preset_order_index() == preset + 1, "a footswitch still works");
    broken_hold(400, 410);
    failures += check(!display_lock_is_open() && display_performance_is_open(), "holding unlocks, and doesn't exit");
    click(150, 410);
    failures += check(control_get_current_preset_order_index() == preset, "touches work again");
    return failures;
}

static bool get_popup(lv_area_t* box)
{
    lv_obj_t* backdrop = lv_obj_get_child(lv_layer_top(), 0);

    if (backdrop == NULL)
    {
        return false;
    }
    lv_obj_get_coords(lv_obj_get_child(backdrop, 0), box);
    return true;
}

static lv_obj_t* find_keyboard(void)
{
    lv_obj_t* cover = lv_obj_get_child(lv_obj_get_child(lv_layer_top(), 0), 1);

    return (cover != NULL) ? lv_obj_get_child(cover, 2) : NULL;
}

// the settings of a song are open
static int test_song_title(const char* directory, int y)
{
    int failures = 0;
    tSetlistSong song;

    click(400, y);
    lv_obj_t* keyboard = find_keyboard();
    failures += check(keyboard != NULL, "the title is written with the keyboard");
    if (keyboard == NULL)
    {
        return failures;
    }
    if (ui_language_is_english())
    {
        tap_keys(keyboard, (const char* const[]){"한글"}, 1);
    }
    tap_keys(keyboard, (const char* const[]){" ", "ㅊ", "ㅓ", "ㅅ"}, 4);
    run_for(1000);
    tap_keys(keyboard, (const char* const[]){"ㄱ", "ㅗ", "ㄱ", " "}, 4);
    save_screenshot(directory, "song_title");
    tap_keys(keyboard, (const char* const[]){LV_SYMBOL_OK}, 1);
    failures += check(find_keyboard() == NULL, "OK closes the keyboard");
    save_screenshot(directory, "song_titled");
    click(400, y);
    keyboard = find_keyboard();
    for (int count = 0; count < 30; count++)
    {
        tap_keys(keyboard, (const char* const[]){(ui_language_is_english()) ? "a" : "ㅁ"}, 1);
    }
    failures += check(strlen(lv_textarea_get_text(lv_keyboard_get_textarea(keyboard))) < SETLIST_TEXT_LENGTH, "a long title stops at the length that can be saved");
    tap_keys(keyboard, (const char* const[]){LV_SYMBOL_KEYBOARD}, 1);
    failures += check((find_keyboard() == NULL) && setlist_get_song(1, &song) && (song.title[0] == 0), "nothing is saved before Done");
    return failures;
}

static uint32_t count_rows(void)
{
    lv_obj_t* overlay = lv_obj_get_child(objects.screen1, -1);

    return lv_obj_get_child_cnt(lv_obj_get_child(overlay, -1));
}

// the web page saves the setlist while it is open here
static int test_change_meanwhile(void)
{
    int failures = 0;
    lv_area_t box;
    tSetlistSong before[SETLIST_MAX];
    tSetlistSong song = {.preset = 7, .title = "From the web"};
    uint8_t count = setlist_get_count();

    for (uint8_t index = 0; index < count; index++)
    {
        setlist_get_song(index, &before[index]);
    }
    click(150, 60 + 28);
    get_popup(&box);
    click(box.x1 + 24 + 200, box.y2 - 60 - 8 - 36 - 72);
    setlist_replace_list(0, "", &song, 1);
    click(400, box.y2 - 30);
    setlist_get_song(0, &song);
    failures += check((song.preset == 7) && (strcmp(song.title, "From the web") == 0), "a song that was changed on the web page is not overwritten");
    run_for(1000);
    failures += check(count_rows() == 1, "the list on the screen follows the web page");
    setlist_replace_list(0, "", before, count);
    run_for(4000);
    failures += check(count_rows() == count, "and back");
    return failures;
}

// the setlist is open, with presets 3, 5 and 1
static int test_songs(const char* directory)
{
    int failures = 0;
    lv_area_t box;
    tSetlistSong song;

    click(150, 60 + 56 + 28);
    failures += check(get_popup(&box), "tapping a song opens its settings");
    save_screenshot(directory, "song");
    failures += test_song_title(directory, box.y2 - 60 - 2 * 72 - 36);
    // from below: Done, tempo, scenes
    int tempo = box.y2 - 60 - 8 - 36;
    int scenes = tempo - 72;
    click(box.x1 + 24 + 200, scenes);
    click(box.x2 - 80, tempo);
    for (int count = 0; count < 3; count++)
    {
        click(box.x1 + 24 + 115 + 8 + 32, tempo);
    }
    save_screenshot(directory, "song_changed");
    click(400, box.y2 - 30);
    failures += check((lv_obj_get_child_cnt(lv_layer_top()) == 0) && setlist_get_song(1, &song) && (song.scene == 1) && (song.bpm != 0), "with its scene and tempo");
    failures += check(strcmp(song.title, "첫곡") == 0, "and its title, without the spaces around it");
    printf("song: scene %d, %d BPM\n", song.scene, song.bpm);
    strcpy(song.title, "\xEC\xB2\xAB \xEA\xB3\xA1 Opener");
    setlist_set_song(0, &song);
    setlist_replace_list(1, "\xED\x86\xA0\xEC\x9A\x94\xEC\x9D\xBC \xEA\xB3\xB5\xEC\x97\xB0", &song, 1);

    failures += test_change_meanwhile();
    click(250, 30);
    failures += check(get_popup(&box), "the name of the setlist opens the others");
    save_screenshot(directory, "setlists");
    click(400, box.y2 - 60 - 3 * 72 + 36);
    failures += check((setlist_get_selected() == 1) && (setlist_get_count() == 1), "another setlist");
    save_screenshot(directory, "setlist_second");
    click(250, 30);
    get_popup(&box);
    click(400, box.y2 - 60 - 4 * 72 + 36);
    failures += check((setlist_get_selected() == 0) && (setlist_get_count() == 3), "and back");
    song.preset = 2;
    setlist_set_song(0, &song);
    return failures;
}

static int test_setlist(const char* directory)
{
    int failures = 0;

    click(80, 40);
    save_screenshot(directory, "setlist_empty");
    click(625, 30);
    failures += check(!setlist_is_started(), "an empty setlist doesn't start");
    run_for(4000);

    // presets 5, 1, 3, 1
    split_tap(600, 60 + 56 * 4 + 28);
    click(600, 60 + 28);
    click(600, 60 + 56 * 2 + 28);
    click(600, 60 + 28);
    failures += check((setlist_get_count() == 4) && (setlist_get(0) == 4) && (setlist_get(2) == 2) && (setlist_get(3) == 0), "tapping presets adds them");
    click(310, 60 + 56 * 2 + 28);
    failures += check((setlist_get(1) == 2) && (setlist_get(2) == 0), "up");
    click(362, 60 + 28);
    failures += check((setlist_get(0) == 2) && (setlist_get(1) == 4), "down");
    click(414, 60 + 56 * 3 + 28);
    failures += check(setlist_get_count() == 3, "remove");
    failures += test_songs(directory);
    save_screenshot(directory, "setlist");

    click(625, 30);
    run_for(300);
    save_screenshot(directory, "performance_setlist");
    failures += check(setlist_is_started() && (control_get_current_preset_index() == 2), "Start selects the first one");
    click(650, 410);
    failures += check(control_get_current_preset_index() == 4, "Next follows the setlist");
    click(650, 410);
    run_for(300);
    save_screenshot(directory, "performance_last");
    click(650, 410);
    failures += check((control_get_current_preset_index() == 0) && (setlist_get_position() == 2), "and stops at its end");

    click(80, 40);
    save_screenshot(directory, "setlist_started");
    click(720, 30);
    hold(400, 410, 800);
    failures += check(!display_performance_is_open() && !setlist_is_started(), "leaving stops the setlist");
    return failures;
}

static int test_full_setlist(const char* directory)
{
    int failures = 0;

    display_performance_open();
    run_for(200);
    click(80, 40);
    for (int count = 0; count < SETLIST_MAX; count++)
    {
        click(600, 60 + 28);
    }
    failures += check(setlist_get_count() == SETLIST_MAX, "stops at the maximum");
    save_screenshot(directory, "setlist_full");
    click(495, 30);
    save_screenshot(directory, "setlist_clear");
    lv_area_t box;
    lv_obj_get_coords(lv_obj_get_child(lv_obj_get_child(lv_layer_top(), 0), 0), &box);
    click(box.x2 - 50, box.y2 - 30);
    failures += check(setlist_get_count() == 0, "Clear empties it");
    click(720, 30);
    hold(400, 410, 800);
    failures += check(!display_performance_is_open(), "all closed again");
    return failures;
}

static int test_language(const char* directory)
{
    int failures = 0;
    tLanguage language = ui_language_get();

    run_for(4000);
    display_language_open();
    run_for(200);
    save_screenshot(directory, "language");
    lv_area_t box;
    lv_obj_get_coords(lv_obj_get_child(lv_obj_get_child(lv_layer_top(), 0), 0), &box);
    click(box.x2 - 100, box.y2 - 110);
    failures += check(ui_language_get() == LANGUAGE_ENGLISH, "the right button is English");
    run_for(200);
    display_language_open();
    run_for(200);
    click(box.x1 + 100, box.y2 - 110);
    failures += check((ui_language_get() == LANGUAGE_KOREAN) && (lv_obj_get_child_cnt(lv_layer_top()) == 0), "the left one is Korean");
    ui_language_save(language);
    run_for(200);
    return failures;
}

int test_stage(const char* directory)
{
    int failures = 0;

    control_request_preset_index(10);
    display_performance_open();
    run_for(300);
    failures += test_lock(directory);
    failures += test_setlist(directory);
    failures += test_full_setlist(directory);
    failures += test_language(directory);
    return failures;
}
