#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim_screen.h"
#include "test_tools.h"

static int text_problems;

void run_for(uint32_t duration)
{
    for (uint32_t elapsed = 0; elapsed < duration; elapsed += STEP_MS)
    {
        sim_test_time += STEP_MS;
        lv_timer_handler();
    }
}

void click(int x, int y)
{
    sim_pointer.x = (lv_coord_t)x;
    sim_pointer.y = (lv_coord_t)y;
    sim_is_pressed = true;
    run_for(100);
    sim_is_pressed = false;
    run_for(300);
}

// One physical press reported as two contacts by the touch panel.
void interrupted_click(int x, int y, uint32_t duration, uint32_t gap)
{
    sim_pointer = (lv_point_t){x, y};
    sim_is_pressed = true;
    run_for(duration);
    sim_is_pressed = false;
    run_for(gap);
    hold(x + 3, y + 2, 550);
    run_for(300);
}

void hold(int x, int y, uint32_t duration)
{
    sim_pointer.x = (lv_coord_t)x;
    sim_pointer.y = (lv_coord_t)y;
    sim_is_pressed = true;
    run_for(duration);
    sim_is_pressed = false;
    run_for(300);
}

// Simulate missed samples and slight movement when contact resumes.
static void interrupted_press(int x, int y, int pieces, uint32_t duration)
{
    if (!sim_compact)
    {
        hold(x, y, pieces * duration);
        return;
    }
    sim_pointer = (lv_point_t){x, y};
    for (int i = 1; i < pieces; i++)
    {
        sim_is_pressed = true;
        run_for(duration);
        sim_is_pressed = false;
        run_for(150);
    }
    hold(x + 1, y + 1, duration);
}

void split_tap(int x, int y)
{
    interrupted_press(x, y, 2, 90);
}

void broken_hold(int x, int y)
{
    interrupted_press(x, y, 3, 270);
}

void drag_to(int from_x, int from_y, int to_x, int to_y)
{
    sim_is_pressed = true;
    for (int step = 0; step <= 10; step++)
    {
        sim_pointer.x = (lv_coord_t)(from_x + (to_x - from_x) * step / 10);
        sim_pointer.y = (lv_coord_t)(from_y + (to_y - from_y) * step / 10);
        run_for(30);
    }
    sim_is_pressed = false;
    run_for(1500);
}

void drag(int x, int from_y, int to_y)
{
    drag_to(x, from_y, x, to_y);
}

void press(int x, int y)
{
    sim_pointer.x = (lv_coord_t)x;
    sim_pointer.y = (lv_coord_t)y;
    sim_is_pressed = true;
    run_for(400);
}

void slide(int to_y)
{
    while (sim_pointer.y != to_y)
    {
        int rest = to_y - sim_pointer.y;
        sim_pointer.y += (lv_coord_t)LV_CLAMP(-4, rest, 4);
        run_for(30);
    }
    // until the last place is read
    run_for(60);
}

void release(void)
{
    sim_is_pressed = false;
    run_for(400);
}

void drag_knob(int x, int from, int to)
{
    press(x, from);
    slide(to);
    release();
}

void swipe(int from, int to, int y)
{
    int step = (to > from) ? 10 : -10;

    sim_pointer.y = (lv_coord_t)y;
    for (int x = from; (step > 0) ? (x <= to) : (x >= to); x += step)
    {
        sim_pointer.x = (lv_coord_t)x;
        sim_is_pressed = true;
        // A 10 ms poll must see continuous motion, not two stationary samples.
        if (sim_compact && abs(to - x) >= 10)
        {
            for (int i = 0; i < 3; i++)
            {
                sim_pointer.x = (lv_coord_t)(x + i * step / 3);
                run_for(10);
            }
        }
        else run_for(30);
    }
    sim_is_pressed = false;
    run_for(300);
}

void turn_slider(lv_obj_t* slider, int32_t from, int32_t to)
{
    for (int32_t value = from; value <= to; value++)
    {
        lv_slider_set_value(slider, value, LV_ANIM_OFF);
        lv_event_send(slider, LV_EVENT_VALUE_CHANGED, NULL);
        run_for(10);
    }
}

static bool has_rare_letters;

void allow_rare_letters(bool is_allowed)
{
    has_rare_letters = is_allowed;
}

static void report_text(const char* place, const char* problem, const char* text)
{
    text_problems++;
    printf("FAIL: %s: %s \"%s\"\n", place, problem, text);
}

static void check_label(const lv_obj_t* label, const char* place)
{
    const char* text = lv_label_get_text(label);
    const lv_font_t* font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    const lv_obj_t* parent = lv_obj_get_parent(label);
    uint32_t index = 0;

    while (text[index] != 0)
    {
        lv_font_glyph_dsc_t glyph;
        uint32_t letter = _lv_txt_encoded_next(text, &index);

        if (has_rare_letters && (letter >= 0xAC00) && (letter <= 0xD7A3))
        {
            continue;
        }
        if ((letter >= ' ') && (!lv_font_get_glyph_dsc(font, &glyph, letter, 0) || glyph.is_placeholder))
        {
            report_text(place, "missing letter in", text);
            return;
        }
    }

    bool is_inside = (label->coords.x1 >= parent->coords.x1) && (label->coords.x2 <= parent->coords.x2);
    if ((text[0] != 0) && !is_inside && !lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE))
    {
        report_text(place, "sticks out:", text);
    }
}

static void check_tree(lv_obj_t* obj, const char* place)
{
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN))
    {
        return;
    }
    // the heading of the preset only carries the text, and is transparent
    bool is_transparent = lv_obj_get_style_text_opa(obj, LV_PART_MAIN) == LV_OPA_TRANSP;
    if (lv_obj_check_type(obj, &lv_label_class) && lv_obj_is_visible(obj) && !is_transparent)
    {
        check_label(obj, place);
    }
    for (uint32_t index = 0; index < lv_obj_get_child_cnt(obj); index++)
    {
        check_tree(lv_obj_get_child(obj, index), place);
    }
}

void check_texts(const char* place)
{
    lv_obj_update_layout(lv_scr_act());
    check_tree(lv_scr_act(), place);
    check_tree(lv_layer_top(), place);
    check_tree(lv_layer_sys(), place);
}

int get_text_problems(void)
{
    return text_problems;
}

void save_screenshot(const char* directory, const char* name)
{
    char path[4096];
    check_texts(name);
    if (snprintf(path, sizeof(path), "%s/%s.bmp", directory, name) >= (int)sizeof(path))
    {
        fprintf(stderr, "Screenshot path too long\n");
        exit(1);
    }
#ifdef _WIN32
    BITMAPFILEHEADER header = {0x4D42, sizeof(header) + sizeof(sim_bitmap_info) + sizeof(sim_framebuffer), 0, 0, sizeof(header) + sizeof(sim_bitmap_info)};

    FILE* file = fopen(path, "wb");
    if (file == NULL)
    {
        printf("Can't write %s\n", path);
        exit(1);
    }
    fwrite(&header, sizeof(header), 1, file);
    fwrite(&sim_bitmap_info, sizeof(sim_bitmap_info), 1, file);
    fwrite(sim_framebuffer, sizeof(sim_framebuffer), 1, file);
    fclose(file);
#else
    SDL_Surface* frame = sim_surface();
    if (!frame || SDL_SaveBMP(frame, path) != 0)
    {
        fprintf(stderr, "Cannot save %s: %s\n", path, SDL_GetError());
        exit(1);
    }
    SDL_FreeSurface(frame);
#endif
}

void tap_keys(lv_obj_t* keyboard, const char* const* names, int count)
{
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

int check(bool passed, const char* name)
{
    printf("%s: %s\n", passed ? "PASS" : "FAIL", name);
    return passed ? 0 : 1;
}

// only parts are drawn again while a knob turns. The result must be the same as a complete redraw
bool is_screen_complete(void)
{
    static lv_color_t shown[WIDTH * HEIGHT];

    // a blinking cursor changes now, not between the two pictures
    lv_refr_now(NULL);
    memcpy(shown, sim_framebuffer, sizeof(shown));
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(NULL);
    return memcmp(shown, sim_framebuffer, sizeof(shown)) == 0;
}
