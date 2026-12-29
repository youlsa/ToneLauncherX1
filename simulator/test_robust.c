// What nobody thinks of: missing letters, cut off text, memory that is lost, and senseless touches
#include <malloc.h>
#include <stdio.h>
#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "display_dialog.h"
#include "display_performance.h"
#include "display_preset_list.h"
#include "display_device.h"
#include "fonts/ui_fonts.h"
#include "sim_screen.h"
#include "test_tools.h"
#include "tests.h"

#define TILE_TEXT_WIDTH     92
#define WARM_UP             3
#define REPEATS             40
#define MAX_LOST_BYTES      2000        // of all repeats together
#define MONKEY_TOUCHES      6000
#define MONKEY_CHECK        250
#define MAX_POPUPS          1

static uint32_t random_state = 20261228;

// the same on every PC
static uint32_t get_random(uint32_t limit)
{
    random_state = random_state * 1103515245u + 12345u;
    return (random_state >> 16) % limit;
}

static size_t get_used_memory(void)
{
#ifdef __linux__
    struct mallinfo2 info = mallinfo2();
    return info.uordblks + info.hblkhd;
#else
    _HEAPINFO entry = {0};
    size_t used = 0;

#ifdef __SANITIZE_ADDRESS__
    return 0;                   // has its own heap
#endif
    while (_heapwalk(&entry) == _HEAPOK)
    {
        used += (entry._useflag == _USEDENTRY) ? entry._size : 0;
    }
    return used;
#endif
}

static int test_tile_texts(void)
{
    lv_obj_t* const lists[] = {objects.ui_cabinet_model_dropdown, objects.ui_modulation_model_dropdown, objects.ui_delay_model_dropdown,
        objects.ui_reverb_model_dropdown};
    bool fits = true;

    for (uint32_t list = 0; list < sizeof(lists) / sizeof(lists[0]); list++)
    {
        uint16_t selected = lv_dropdown_get_selected(lists[list]);
        for (uint16_t option = 0; option < lv_dropdown_get_option_cnt(lists[list]); option++)
        {
            char text[40];
            lv_point_t size;

            lv_dropdown_set_selected(lists[list], option);
            lv_dropdown_get_selected_str(lists[list], text, sizeof(text));
            lv_txt_get_size(&size, text, &ui_font_16, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            if (size.x > TILE_TEXT_WIDTH)
            {
                printf("  \"%s\" is %d wide\n", text, (int)size.x);
                fits = false;
            }
        }
        lv_dropdown_set_selected(lists[list], selected);
    }
    return check(fits, "all models fit on a tile of the main screen");
}

static void open_and_close_all(void)
{
    display_device_open();
    run_for(200);
    display_dialog_close();
    run_for(200);
    display_preset_list_open();
    run_for(200);
    click(720, 30);
    display_performance_open();
    run_for(200);
    hold(400, 420, 800);
    click(356, 25);
    display_dialog_close();
    run_for(200);
    display_toast("Tones backed up");
    run_for(4000);

    // knob, graph, and back
    click(700, 430);
    click(150, 40);
    click(200, 200);
    click(86, 429);
    click(300, 360);
    click(718, 30);
    click(745, 450);
    run_for(200);
}

static int test_memory(void)
{
    int failures = 0;

    for (int count = 0; count < WARM_UP; count++)
    {
        open_and_close_all();
    }
    size_t before = get_used_memory();
    for (int count = 0; count < REPEATS; count++)
    {
        open_and_close_all();
    }
    long lost = (long)get_used_memory() - (long)before;
    printf("  %ld bytes more after opening everything %d times, of %ld\n", lost, REPEATS, (long)before);
    failures += check(lv_scr_act() == objects.screen1, "all pages close again");
    failures += check(lost < MAX_LOST_BYTES, "no memory is lost");
    return failures;
}

static void touch_somewhere(void)
{
    uint32_t moves = get_random(6);

    sim_pointer.x = (lv_coord_t)get_random(WIDTH);
    sim_pointer.y = (lv_coord_t)get_random(HEIGHT);
    sim_is_pressed = true;
    run_for((get_random(8) == 0) ? 700 : 40);
    for (uint32_t move = 0; move < moves; move++)
    {
        // the macro uses its values more than once
        int x = sim_pointer.x + (int)get_random(161) - 80;
        int y = sim_pointer.y + (int)get_random(161) - 80;
        sim_pointer.x = (lv_coord_t)LV_CLAMP(0, x, WIDTH - 1);
        sim_pointer.y = (lv_coord_t)LV_CLAMP(0, y, HEIGHT - 1);
        run_for(20);
    }
    sim_is_pressed = false;
    run_for(20 + get_random(200));
}

static int test_monkey(void)
{
    bool is_complete = true;
    bool has_few_popups = true;

    for (uint32_t count = 1; count <= MONKEY_TOUCHES; count++)
    {
        touch_somewhere();
        if (get_random(20) == 0)
        {
            // from a footswitch or the pedal, at any moment
            control_request_preset_index(get_random(20));
        }
        if (count % MONKEY_CHECK == 0)
        {
            has_few_popups &= lv_obj_get_child_cnt(lv_layer_top()) <= MAX_POPUPS;
            run_for(5000);
            is_complete &= is_screen_complete();
            check_texts("random touches");
        }
    }
    return check(has_few_popups, "popups don't pile up") + check(is_complete, "the screen is complete after random touches");
}

int test_robust(void)
{
    int failures = 0;

    failures += test_tile_texts();
    failures += test_memory();
    failures += test_monkey();
    failures += check(get_text_problems() == 0, "all text can be read");
    return failures;
}
