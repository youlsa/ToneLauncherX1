#ifndef _DISPLAY_WIDGETS_H
#define _DISPLAY_WIDGETS_H

#include <stdbool.h>
#include "lvgl.h"
#include "fonts/ui_fonts.h"

#define CORNER_RADIUS           2           // machined, not soft

// how far something moves down while it is touched
#define PRESS_DEPTH             2

#define COLOR_BACKGROUND        0x101010
#define COLOR_PANEL             0x212021
#define COLOR_BUTTON            0x313031
#define COLOR_EDGE              0x525152        // around a button
#define COLOR_DARK_PANEL        0x181818
#define COLOR_ACCENT            0x4BE36B
#define COLOR_SECOND            0x5AB0FF        // the other microphone, the second point of a graph
#define COLOR_THIRD             0xC79BFF
#define COLOR_CREAM             0xF4F0E4
#define COLOR_GOLD              0xD2AB5A
#define COLOR_ENGRAVED          0x1A1208        // on gold
#define COLOR_TEXT              0xFFFFFF
#define COLOR_MUTED             0xA0A0A0
#define COLOR_SOFT              0xCFCFCF        // text of second rank
#define COLOR_ON_LIGHT          0x181818        // text on a lit area
#define COLOR_LINE              0x3A3A3A
#define COLOR_DANGER            0xB02A20
#define COLOR_DANGER_TEXT       0xFF7A66

// all text is English, and shown in Korean if there is a translation
lv_obj_t* display_create_label(lv_obj_t* parent, const char* text, uint32_t color);
lv_obj_t* display_create_button(lv_obj_t* parent, const char* text, lv_coord_t width, lv_coord_t height, lv_event_cb_t callback);

// plain area without any style, that doesn't react to touch
lv_obj_t* display_create_box(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, lv_coord_t width, lv_coord_t height);

// these redraw only when something changes
void display_set_text(lv_obj_t* label, const char* text);

// in the first font that has room for all of it, the largest comes first. If none has, dots replace the end
void display_fit_text(lv_obj_t* label, const char* text, const lv_font_t* const* fonts, uint32_t count, lv_coord_t width, lv_coord_t height);
void display_set_hidden(lv_obj_t* obj, bool is_hidden);

// dark window that lies deeper than its surroundings
void display_style_sunken(lv_obj_t* obj);

// title of a page or a popup, with a mark at the left
void display_style_title(lv_obj_t* label);

// light around something that is on
#define GLOW_WIDTH              12
#define GLOW_OPACITY            LV_OPA_50
void display_style_glow(lv_obj_t* obj, bool is_lit);

// covers the whole parent, and doesn't pass swipes on to it
lv_obj_t* display_create_overlay(lv_obj_t* parent);

// The same for all of them: the title at the left, the way out at the right, and a line below
#define HEADER_HEIGHT           60
#define SCREEN_MARGIN           12
// "?" in the header, left of the close button
#define HEADER_CLOSE_WIDTH      110
#define HELP_BUTTON_RIGHT       HEADER_CLOSE_WIDTH
lv_obj_t* display_create_help_button(lv_obj_t* overlay, lv_coord_t right, lv_event_cb_t callback);

// returns the button that closes
lv_obj_t* display_create_header(lv_obj_t* overlay, const char* title, lv_event_cb_t close_callback);

// next to the one that closes. "right" is the distance from the right edge
lv_obj_t* display_create_header_button(lv_obj_t* overlay, const char* icon, const char* text, lv_coord_t right, lv_coord_t width, lv_event_cb_t callback);

// a button that is on, filled with the accent color
void display_style_lit(lv_obj_t* button, bool is_lit);

// Extra hit targets drawn as ordinary objects, and controls with their own timing.
#define DISPLAY_TAP_TARGET LV_OBJ_FLAG_USER_1
#define DISPLAY_TEMPO_TARGET LV_OBJ_FLAG_USER_2
#define DISPLAY_TRACKED_TARGET LV_OBJ_FLAG_USER_3
void display_use_compact_buttons(void);
bool display_compact_buttons(void);
void display_bind_tap_hold(lv_obj_t* button, unsigned columns, lv_event_cb_t tap, lv_event_cb_t hold, void* context);

// AXS15231B button contact filtering. Only a real sample may confirm a hold.
void display_guard_button(lv_obj_t* button);
void display_button_touch(lv_indev_data_t* data);
void display_hold_key(lv_obj_t* button, lv_event_cb_t action, lv_coord_t height);
bool display_button_recent_release(lv_coord_t bottom, uint32_t duration);
bool display_button_held(void);
bool display_button_take_hold(uint32_t duration);

#endif
