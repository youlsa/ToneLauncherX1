// Tones that were changed without the controller, sudden loss of power, and what is noted down. Part of module_tests.exe
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "esp_err.h"
#include "esp_system.h"
#include "bluetooth_log.h"
#include "bluetooth_name.h"
#include "control.h"
#include "crash_record.h"
#include "event_log.h"
#include "midi_actions.h"
#include "nvs.h"
#include "restart_reason.h"
#include "solo_boost.h"
#include "tone_memory.h"
#include "tone_scenes.h"
#include "tone_snapshot.h"
#include "tone_sync.h"

#define PRESET  4
#define QUIET   3000

static int failures;
static tModellerParameter* params;
static uint32_t sync_setting;
static uint32_t scene_saves;
static uint32_t log_saves;
static uint32_t now;
static esp_reset_reason_t reset_reason;
uint32_t fake_preset;

esp_reset_reason_t esp_reset_reason(void) { return reset_reason; }
uint32_t control_get_config_item_int(uint32_t item) { return (item == CONFIG_ITEM_TONE_SYNC) ? sync_setting : 0; }
void control_request_save_scenes(uint16_t preset) { scene_saves++; }
void control_request_save_tone_memory(uint16_t preset) { tone_memory_save(preset); }
uint32_t control_get_current_preset_index(void) { return fake_preset; }
void control_request_save_boost(void) { solo_boost_save(); }
void control_request_save_event_log(void) { log_saves++; event_log_save(); }

static void check(bool passed, const char* name)
{
    printf("%s: %s\n", passed ? "PASS" : "FAIL", name);
    failures += passed ? 0 : 1;
}

static void set_tone(float value)
{
    for (int index = 0; index < TONEX_PARAM_LAST; index++)
    {
        params[index].Value = value;
    }
}

static void wait(uint32_t time_ms)
{
    now += time_ms;
    tone_sync_run(PRESET, now);
}

static void load(const char* name)
{
    tone_snapshot_reset();
    tone_snapshot_preset_loaded(PRESET);
    tone_sync_preset_loaded(PRESET, name);
}

static void switch_on(const char* name)
{
    tone_memory_load();
    load(name);
}

static tToneMemoryResult get_question(void)
{
    uint16_t preset;
    return tone_memory_get_question(&preset);
}

static bool has_noted(tLogType type)
{
    tLogEntry entries[EVENT_LOG_SIZE];
    uint16_t count = event_log_get_all(entries);

    for (uint16_t index = 0; index < count; index++)
    {
        if (entries[index].type == type)
        {
            return true;
        }
    }
    return false;
}

static void send_all(void)
{
    uint16_t index;
    float value;

    while (tone_snapshot_get_next_change(&index, &value))
    {
        params[index].Value = value;
    }
}

static void test_following(void)
{
    set_tone(1);
    switch_on("A");
    check(get_question() == TONE_MEMORY_SAME, "the first time there is nothing to compare");
    wait(QUIET);
    wait(QUIET);

    params[3].Value = 5;
    wait(300);
    wait(QUIET);
    switch_on("A");
    check(get_question() == TONE_MEMORY_SAME, "changes made with the controller are no difference after a restart");

    wait(300);
    params[3].Value = 6;
    tone_sync_preset_loaded(PRESET, "A");
    check(get_question() == TONE_MEMORY_SAME, "a preset that is sent again after a knob was turned is no difference");
    wait(300);
    wait(QUIET);
}

static void test_question(void)
{
    char text[80];
    float values[TONEX_PARAM_LAST];

    params[3].Value = 9;
    strcpy(params[3].Name, "GAIN");
    switch_on("A");
    check((get_question() == TONE_MEMORY_DIFFERENT) && has_noted(LOG_TONE_DIFFERENT), "a change made without the controller is noticed and noted");
    tone_memory_describe(PRESET, text, sizeof(text));
    check(strcmp(text, "GAIN") == 0, "it is named");
    uint32_t number = tone_memory_get_question_number();
    tone_sync_preset_loaded(PRESET, "A");
    check((get_question() == TONE_MEMORY_DIFFERENT) && (number == tone_memory_get_question_number()), "the question stays when the preset is sent again");

    wait(QUIET);
    check(tone_memory_get(PRESET, values) && (values[3] == 6), "nothing is overwritten before the answer");
    tone_sync_answer(PRESET + 1, TONE_ANSWER_CONTROLLER, PRESET + 1);
    tone_sync_answer(PRESET, TONE_ANSWER_CONTROLLER, PRESET + 1);
    check(!tone_snapshot_is_restoring(), "a late answer changes no other preset");

    tone_sync_answer(PRESET, TONE_ANSWER_CONTROLLER, PRESET);
    params[7].Value += 0.0001f;
    send_all();
    check((params[3].Value == 6) && (get_question() == TONE_MEMORY_SAME), "the tone of the controller is sent");

    params[3].Value = 2;
    switch_on("A");
    tone_sync_answer(PRESET, TONE_ANSWER_LATER, PRESET);
    wait(QUIET);
    switch_on("A");
    check(get_question() == TONE_MEMORY_DIFFERENT, "after Later it asks again the next time");
    tone_sync_answer(PRESET, TONE_ANSWER_PEDAL, PRESET);
    wait(300);
    tone_memory_save(PRESET);
    switch_on("A");
    check((get_question() == TONE_MEMORY_SAME) && (params[3].Value == 2), "the tone of the pedal is kept");
}

static void test_power_cut_while_sending(void)
{
    uint16_t index;
    float value;

    wait(300);
    wait(QUIET);
    params[3].Value = 8;
    params[5].Value = 8;
    switch_on("A");
    tone_sync_answer(PRESET, TONE_ANSWER_CONTROLLER, PRESET);
    tone_snapshot_get_next_change(&index, &value);
    params[index].Value = value;
    wait(QUIET);
    switch_on("A");
    check(get_question() == TONE_MEMORY_DIFFERENT, "a half sent tone is noticed after a loss of power");
    tone_sync_answer(PRESET, TONE_ANSWER_CONTROLLER, PRESET);
    send_all();
    check((params[3].Value == 2) && (params[5].Value == 1), "and can be sent again completely");
}

static void test_settings(void)
{
    float values[TONEX_PARAM_LAST];

    wait(300);
    wait(QUIET);
    sync_setting = TONE_SYNC_CONTROLLER;
    params[3].Value = 7;
    switch_on("A");
    check((get_question() == TONE_MEMORY_SAME) && tone_snapshot_is_restoring(), "always the controller");
    send_all();
    check(params[3].Value == 2, "without asking");

    sync_setting = TONE_SYNC_PEDAL;
    params[3].Value = 7;
    switch_on("A");
    check((get_question() == TONE_MEMORY_SAME) && tone_memory_get(PRESET, values) && (values[3] == 7), "always the pedal");
    sync_setting = TONE_SYNC_ASK;
}

static void test_scenes(void)
{
    float values[TONEX_PARAM_LAST];

    wait(300);
    tone_memory_save(PRESET);
    params[3].Value = 7;
    tone_scenes_capture(PRESET, 0);
    params[9].Value = 4;
    params[3].Value = 1;
    tone_scenes_capture(PRESET, 1);
    params[9].Value = 1;
    params[3].Value = 10;
    switch_on("A");
    tone_sync_answer(PRESET, TONE_ANSWER_PEDAL_AND_SCENES, PRESET);
    check(tone_scenes_get(PRESET, 0, values) && (values[3] == 10), "the change goes into the scenes too");
    check(tone_scenes_get(PRESET, 1, values) && (values[3] == 1) && (values[9] == 4), "but not over what a scene has of its own");
    check((scene_saves == 1) && has_noted(LOG_SCENES_CHANGED), "the scenes are saved");

    tone_memory_save(PRESET);
    switch_on("B");
    check(get_question() == TONE_MEMORY_REPLACED, "another preset in this place, with old scenes");
    tone_sync_answer(PRESET, TONE_ANSWER_CLEAR_SCENES, PRESET);
    check(!tone_scenes_has_any(PRESET), "the old scenes can be cleared");
    tone_memory_save(PRESET);
    sync_setting = TONE_SYNC_CONTROLLER;
    set_tone(0);
    switch_on("C");
    check((get_question() == TONE_MEMORY_SAME) && !tone_snapshot_is_restoring(), "the old tone is never sent to another preset");
    sync_setting = TONE_SYNC_ASK;
}

static void test_boost(void)
{
    float* volume = &params[TONEX_GLOBAL_MASTER_VOLUME].Value;

    params[TONEX_GLOBAL_MASTER_VOLUME].Max = 3;
    params[TONEX_GLOBAL_MASTER_VOLUME].Min = -40;
    *volume = -10;
    solo_boost_pedal_connected();
    solo_boost_set(true);
    solo_boost_load();
    *volume = 0;
    solo_boost_volume_received(-7);
    *volume = -7;
    check(solo_boost_is_on() && has_noted(LOG_BOOST_LEFT_ON), "Boost is still on after a loss of power");
    solo_boost_set(false);
    check(*volume == -10, "and returns to the old volume");

    solo_boost_set(true);
    solo_boost_load();
    solo_boost_volume_received(-20);
    check(!solo_boost_is_on(), "another volume of the pedal means that Boost is off");
    *volume = -10;
    solo_boost_set(true);
    solo_boost_load();
    *volume = 0;
    solo_boost_set(false);
    check(*volume == -10, "off before the pedal has told its volume");
}

static void test_event_log(void)
{
    tLogEntry entries[EVENT_LOG_SIZE];

    event_log_load();
    uint16_t start = event_log_get_start();
    event_log_add(LOG_SAVE_FAILED, 0);
    event_log_add(LOG_SAVE_FAILED, 0);
    event_log_get_all(entries);
    check((entries[0].type == LOG_SAVE_FAILED) && (entries[0].count == 2) && (entries[0].seconds == 65), "the same event twice is one line");
    event_log_load();
    check((event_log_get_start() == start + 1) && has_noted(LOG_SAVE_FAILED), "the log is there after a loss of power");
    log_saves = 0;
    for (int index = 0; index < 1000; index++)
    {
        event_log_add(LOG_BLUETOOTH_FAILED, 0);
    }
    event_log_get_all(entries);
    check((log_saves == 10) && (entries[0].count == 1000), "what fails again and again is seldom saved");
    for (int index = 0; index < EVENT_LOG_SIZE + 50; index++)
    {
        event_log_add(LOG_TONE_DIFFERENT, (uint8_t)index);
    }
    check((event_log_get_all(entries) == EVENT_LOG_SIZE) && (entries[0].value == (uint8_t)(EVENT_LOG_SIZE + 49)) && (entries[EVENT_LOG_SIZE - 1].value == 50),
        "only the newest are kept");

    reset_reason = ESP_RST_POWERON;
    bool is_right = restart_reason_get() == RESTART_NORMAL;
    reset_reason = ESP_RST_BROWNOUT;
    is_right &= restart_reason_get() == RESTART_POWER;
    reset_reason = ESP_RST_TASK_WDT;
    check(is_right && (restart_reason_get() == RESTART_ERROR), "reasons of a restart");
}

static bool is_newest(tLogType type, uint8_t value, uint16_t detail, uint16_t count)
{
    tLogEntry entries[EVENT_LOG_SIZE];

    event_log_get_all(entries);
    return (entries[0].type == type) && (entries[0].value == value) && (entries[0].detail == detail) && (entries[0].count == count);
}

static void test_bluetooth_log(void)
{
    event_log_add(LOG_PEDAL_LOST, 0);
    bluetooth_log_failed(BLUETOOTH_STEP_TIMEOUT, 0, 5);
    check(is_newest(LOG_PEDAL_LOST, 0, 0, 1), "no failure without a footswitch");
    bluetooth_log_found(24);
    bluetooth_log_failed(BLUETOOTH_STEP_OPEN, 133, 29);
    check(is_newest(LOG_BLUETOOTH_FAILED, BLUETOOTH_STEP_OPEN, 133 << 8 | 24, 1), "a failure tells the step, the reason and the search");
    bluetooth_log_disconnected(22, 29);
    check(is_newest(LOG_BLUETOOTH_FAILED, BLUETOOTH_STEP_OPEN, 133 << 8 | 24, 1), "the disconnect that follows is no second failure");
    bluetooth_log_found(31);
    bluetooth_log_failed(BLUETOOTH_STEP_OPEN, 0x100, 36);
    check(is_newest(LOG_BLUETOOTH_FAILED, BLUETOOTH_STEP_OPEN, 255 << 8 | 2, 2), "the same step again is one line, with the last reason");
    bluetooth_log_found(37);
    bluetooth_log_disconnected(62, 38);
    check(is_newest(LOG_BLUETOOTH_FAILED, BLUETOOTH_STEP_DISCONNECTED, 62 << 8 | 1, 1), "lost before it was ready");
    bluetooth_log_found(47);
    bluetooth_log_ready();
    check(is_newest(LOG_BLUETOOTH_FAILED, BLUETOOTH_STEP_DISCONNECTED, 62 << 8 | 1, 1), "a short search is nothing to note");
    bluetooth_log_disconnected(8, 100);
    check(is_newest(LOG_BLUETOOTH_FAILED, BLUETOOTH_STEP_DISCONNECTED, 62 << 8 | 1, 1), "losing a footswitch that was ready is no failure");
    bluetooth_log_found(500);
    bluetooth_log_ready();
    check(is_newest(LOG_BLUETOOTH_SEARCHED, 0, 255, 1), "a long search is noted, as 255 seconds at most");
    event_log_load();
    check(is_newest(LOG_BLUETOOTH_SEARCHED, 0, 255, 1), "it is there after a loss of power");
}

// the log of version 0.1.3 had 40 entries
static void test_old_log(void)
{
    struct
    {
        uint32_t version;
        uint16_t start;
        uint16_t next;
        tLogEntry entries[40];
    } old = {.version = 1, .start = 12, .next = 5};
    tLogEntry entries[EVENT_LOG_SIZE];
    nvs_handle_t handle;

    for (int age = 0; age < 40; age++)
    {
        old.entries[(old.next + age) % 40] = (tLogEntry){.start = 3, .count = 1, .type = LOG_TONE_DIFFERENT, .value = (uint8_t)age};
    }
    nvs_open_from_partition("scenes", "eventlog", NVS_READWRITE, &handle);
    nvs_set_blob(handle, "log", &old, sizeof(old));
    event_log_load();
    event_log_add(LOG_PEDAL_LOST, 0);
    check((event_log_get_start() == 13) && (event_log_get_all(entries) == 41) && (entries[0].type == LOG_PEDAL_LOST)
        && (entries[1].value == 39) && (entries[40].value == 0), "an update keeps the old log");
}

// as crash_catch.c does it
static void crash(const char* reason)
{
    if (crash_record_is_ready())
    {
        snprintf(crash_caught.reason, sizeof(crash_caught.reason), "%s", reason);
        snprintf(crash_caught.task, sizeof(crash_caught.task), "Dsp");
        crash_caught.seconds = 65;
        crash_caught.addresses[0] = 0x42001234;
        crash_caught.addresses[1] = 0x4200abcd;
        crash_record_close();
    }
}

static void test_crash(void)
{
    char text[CRASH_TEXT_LENGTH] = "";

    memset(&crash_caught, 0xA5, sizeof(crash_caught));
    crash_record_load("1.0 aaa");
    check(!crash_record_get_text(text, sizeof(text)), "no crash after the power was off");

    crash("LoadProhibited");
    event_log_load();
    crash_record_load("1.1 bbb");
    check(crash_record_get_text(text, sizeof(text)) && (strcmp(text, "1.0 aaa | Dsp | LoadProhibited | 65 s | 0x42001234 0x4200abcd") == 0),
        "a crash is noted, with the firmware that crashed");
    check(crash_record_get_start() == (uint16_t)(event_log_get_start() - 1), "and in which start it was");

    memset(&crash_caught, 0x5A, sizeof(crash_caught));
    crash_record_load("1.1 bbb");
    check(crash_record_get_text(text, sizeof(text)) && (strstr(text, "LoadProhibited") != NULL), "it is there after a loss of power");

    crash("abort");
    crash_caught.addresses[1] ^= 1;
    crash_record_load("1.1 bbb");
    check(crash_record_get_text(text, sizeof(text)) && (strstr(text, "LoadProhibited") != NULL), "a damaged note is ignored");

    char reason[CRASH_REASON_LENGTH];
    memset(reason, 'x', sizeof(reason) - 1);
    reason[sizeof(reason) - 1] = 0;
    for (int index = 0; index < 100; index++)
    {
        crash(reason);
        for (int depth = 0; depth < CRASH_DEPTH; depth++)
        {
            crash_caught.addresses[depth] = 0x42001234;
        }
        crash_record_close();
        crash_record_load("0.1.13 123456789");
    }
    check(crash_record_get_text(text, sizeof(text)) && (strlen(text) < sizeof(text) - 1) && (strcmp(&text[strlen(text) - 10], "0x42001234") == 0),
        "the longest note is complete, and replaces the one before");
}

static void test_footswitch(void)
{
    uint8_t control = 0;
    uint8_t value = 0;

    check(!midi_action_is_valid(127) && midi_action_is_valid(200) && midi_action_is_valid(213) && !midi_action_is_valid(214), "numbers of the functions");
    check(!midi_action_get(200, false, &control, &value), "a button can do nothing");
    check(midi_action_get(203, true, &control, &value) && (control == 96) && (value == 0), "Boost off");
    check(midi_action_get(203, false, &control, &value) && (value == 127), "Boost on");
    check(midi_action_get(206, false, &control, &value) && (control == 97) && (value == TONE_SCENE_COUNT - 1), "the last scene");

    check(bluetooth_name_is((const uint8_t*)"FootCtrlXYZ", 8, "FootCtrl"), "name without an end");
    check(bluetooth_name_is((const uint8_t*)"FootCtrl\0\0", 10, "FootCtrl"), "name filled up with zeros");
    check(!bluetooth_name_is((const uint8_t*)"F", 1, "FootCtrl") && !bluetooth_name_is((const uint8_t*)"", 0, "FootCtrl")
        && !bluetooth_name_is((const uint8_t*)"FootCtrlPlus", 12, "FootCtrl"), "other devices");
}

int test_sync(void)
{
    tonex_params_get_locked_access(&params);
    tonex_params_release_locked_access();
    event_log_load();
    test_following();
    test_question();
    test_power_cut_while_sending();
    test_settings();
    test_scenes();
    test_boost();
    test_event_log();
    test_bluetooth_log();
    test_old_log();
    test_crash();
    test_footswitch();
    return failures;
}
