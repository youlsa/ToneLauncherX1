#pragma once
// Finger, clock and screenshots for the tests. The time is virtual
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

void run_for(uint32_t duration);
void click(int x, int y);
void interrupted_click(int x, int y, uint32_t duration, uint32_t gap);
void split_tap(int x, int y);
void broken_hold(int x, int y);
void hold(int x, int y, uint32_t duration);
void drag(int x, int from_y, int to_y);
// a finger that stays down, until release()
void press(int x, int y);
void slide(int to_y);
void release(void);
void drag_to(int from_x, int from_y, int to_x, int to_y);
void drag_knob(int x, int from, int to);     // opens a small knob, turns it and lets go
void swipe(int from, int to, int y);
void turn_slider(lv_obj_t* slider, int32_t from, int32_t to);

// Looks for letters that the font doesn't have, and for text that sticks out of its parent. Done with every screenshot
void check_texts(const char* place);
// for random typing: the font only has the 2350 common Korean letters
void allow_rare_letters(bool is_allowed);
int get_text_problems(void);

void save_screenshot(const char* directory, const char* name);

// by the text on the keys
void tap_keys(lv_obj_t* keyboard, const char* const* names, int count);

// returns the number of failures, 0 or 1
int check(bool passed, const char* name);

// only parts are drawn again while something moves. The result must be the same as a complete redraw
bool is_screen_complete(void);
