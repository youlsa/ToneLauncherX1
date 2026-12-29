// The same screens with different people in front of them. Each has habits that a careful tester doesn't have
#include <stdio.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "usb_comms.h"
#include "display_dialog.h"
#include "display_lock.h"
#include "display_performance.h"
#include "fake_controller.h"
#include "sim_screen.h"
#include "test_tools.h"
#include "tests.h"

#define CHECK_PERIOD    200
#define MAX_POPUPS      1
#define KNOB_AREA_TOP   70
#define KNOB_AREA_BOTTOM 400

typedef struct
{
    const char* name;
    void (*act)(void);
} tPersona;

static uint32_t random_state;

static uint32_t get_random(uint32_t limit)
{
    random_state = random_state * 1103515245u + 12345u;
    return (random_state >> 16) % limit;
}

static void persona_press(int x, int y, uint32_t down, uint32_t up)
{
    sim_pointer.x = (lv_coord_t)LV_CLAMP(0, x, WIDTH - 1);
    sim_pointer.y = (lv_coord_t)LV_CLAMP(0, y, HEIGHT - 1);
    sim_is_pressed = true;
    run_for(down);
    sim_is_pressed = false;
    run_for(up);
}

static void persona_slide(int x, int y, int steps, int speed)
{
    sim_is_pressed = true;
    for (int step = 0; step < steps; step++)
    {
        x += (int)get_random(2 * speed + 1) - speed;
        y += (int)get_random(2 * speed + 1) - speed;
        x = LV_CLAMP(0, x, WIDTH - 1);
        y = LV_CLAMP(0, y, HEIGHT - 1);
        sim_pointer.x = (lv_coord_t)x;
        sim_pointer.y = (lv_coord_t)y;
        run_for(10);
    }
    sim_is_pressed = false;
    run_for(20);
}

static void go_to_main(void)
{
    if (!display_performance_is_open())
    {
        lv_scr_load(objects.screen1);
    }
}

// doesn't wait for anything, and taps again if nothing happens
static void act_hasty(void)
{
    int x = (int)get_random(WIDTH);
    int y = (int)get_random(HEIGHT);

    for (uint32_t taps = 1 + get_random(7); taps > 0; taps--)
    {
        persona_press(x + (int)get_random(9), y + (int)get_random(9), 10 + get_random(30), 10 + get_random(40));
    }
}

// sweat, sleeves and cables: long wipes that start and end anywhere
static void act_sweaty(void)
{
    persona_slide((int)get_random(WIDTH), (int)get_random(HEIGHT), 5 + (int)get_random(60), 10 + (int)get_random(60));
}

// only turns knobs. The pedal changes the preset and the values below the finger
static void act_tweaker(void)
{
    if (lv_scr_act() != objects.settings)
    {
        lv_scr_load(objects.settings);
        run_for(100);
    }
    if (get_random(6) == 0)
    {
        persona_press(50 + 100 * (int)get_random(8), 35, 50, 50);
    }
    sim_pointer.x = (lv_coord_t)get_random(WIDTH);
    sim_pointer.y = (lv_coord_t)(KNOB_AREA_TOP + get_random(KNOB_AREA_BOTTOM - KNOB_AREA_TOP));
    sim_is_pressed = true;
    run_for(40);
    for (uint32_t moves = get_random(25); moves > 0; moves--)
    {
        int y = sim_pointer.y + (int)get_random(61) - 30;
        sim_pointer.y = (lv_coord_t)LV_CLAMP(0, y, HEIGHT - 1);
        run_for(15);
        if (get_random(20) == 0)
        {
            fake_controller_change_values();
        }
        if (get_random(60) == 0)
        {
            control_request_preset_index((uint8_t)get_random(20));
        }
    }
    sim_is_pressed = false;
    run_for(20 + get_random(150));
}

// plays: footswitches and touches together, locks and unlocks
static void act_on_stage(void)
{
    if (!display_performance_is_open())
    {
        go_to_main();
        display_performance_open();
        run_for(50);
    }
    switch (get_random(8))
    {
        case 0: persona_press(720, 30, 60, 30); break;                                              // lock
        case 1: persona_press(400, 460, 500 + get_random(600), 30); break;                          // unlock, or leave
        case 2: control_request_preset_up(); break;
        case 3: control_request_preset_down(); break;
        case 4: usb_request_scene(control_get_current_preset_index(), (uint8_t)get_random(5)); break;
        case 5: persona_press(80 + 640 * (int)get_random(2), 420, 20 + get_random(100), get_random(60)); break;
        case 6: persona_press(100 + 200 * (int)get_random(4), 280, 20 + get_random(900), get_random(100)); break;
        default: persona_press(80, 30, 60, 100); break;                                             // setlist
    }
    run_for(get_random(100));
}

// opens everything, reads nothing, and says yes to all questions
static void act_curious(void)
{
    static const int Bars[][2] = {{100, 430}, {300, 430}, {500, 430}, {700, 430}, {240, 25}, {130, 25}, {745, 450}, {745, 30}, {660, 450}, {640, 30}};
    uint32_t bar = get_random(sizeof(Bars) / sizeof(Bars[0]) + 3);

    if (bar < sizeof(Bars) / sizeof(Bars[0]))
    {
        persona_press(Bars[bar][0], Bars[bar][1], 30 + ((get_random(4) == 0) ? 700 : 0), get_random(300));
    }
    else
    {
        // where the popups have their buttons
        persona_press(150 + (int)get_random(500), 180 + (int)get_random(280), 40, get_random(200));
    }
    if (get_random(25) == 0)
    {
        display_toast("Tones backed up");
    }
}

static const tPersona Personas[] = {
    {"hasty", act_hasty}, {"sweaty", act_sweaty}, {"tweaker", act_tweaker}, {"on stage", act_on_stage}, {"curious", act_curious}
};

static int test_persona(const tPersona* persona, uint32_t actions)
{
    char text[100];
    bool is_complete = true;
    bool has_few_popups = true;
    uint32_t wrong_before = fake_controller_wrong_values();
    int texts_before = get_text_problems();

    for (uint32_t count = 1; count <= actions; count++)
    {
        persona->act();
        if (get_random(40) == 0)
        {
            control_request_preset_index((uint8_t)get_random(20));
        }
        if (count % CHECK_PERIOD == 0)
        {
            uint32_t popups = lv_obj_get_child_cnt(lv_layer_top());
            run_for(5000);
            bool is_drawn = is_screen_complete();
            if ((popups > MAX_POPUPS) || !is_drawn)
            {
                printf("%s, action %u: %u popups, screen %s\n", persona->name, (unsigned)count, (unsigned)popups, is_drawn ? "complete" : "not complete");
            }
            has_few_popups &= popups <= MAX_POPUPS;
            is_complete &= is_drawn;
            check_texts(persona->name);
        }
    }

    // it must always be possible to get out again by hand
    if (display_lock_is_open())
    {
        hold(400, 440, 1200);
    }
    bool is_unlocked = !display_lock_is_open();
    for (int tries = 0; (tries < 3) && display_performance_is_open(); tries++)
    {
        display_dialog_close();
        run_for(300);
        persona_press(760, 30, 100, 300);           // closes the setlist, if it is open
        if (display_lock_is_open())
        {
            hold(400, 440, 1200);
        }
        hold(400, 430, 1200);
    }

    snprintf(text, sizeof(text), "%s: screen complete, popups don't pile up, texts readable", persona->name);
    int failures = check(is_complete && has_few_popups && (get_text_problems() == texts_before), text);
    snprintf(text, sizeof(text), "%s: only values in the range of the pedal are sent", persona->name);
    failures += check(fake_controller_wrong_values() == wrong_before, text);
    snprintf(text, sizeof(text), "%s: gets out of the lock and the performance mode", persona->name);
    failures += check(is_unlocked && !display_performance_is_open(), text);
    display_dialog_close();
    run_for(300);
    lv_scr_load(objects.screen1);
    run_for(300);
    return failures;
}

int test_personas(uint32_t seed, uint32_t actions)
{
    int failures = 0;

    random_state = seed;
    for (size_t index = 0; index < sizeof(Personas) / sizeof(Personas[0]); index++)
    {
        failures += test_persona(&Personas[index], actions);
    }
    return failures;
}
