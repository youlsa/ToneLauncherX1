#ifndef _DISPLAY_SKIN_H
#define _DISPLAY_SKIN_H

#include "lvgl.h"

// front of the amplifier, or paint of a pedal
typedef enum
{
    FINISH_AMP,
    FINISH_GATE,
    FINISH_COMP,
    FINISH_EQ,
    FINISH_MOD,
    FINISH_DELAY,
    FINISH_REVERB,
    FINISH_GLOBAL,
    FINISH_COUNT
} tFinish;

typedef enum
{
    KNOB_GOLD,
    KNOB_BLACK,
    KNOB_TYPE_COUNT
} tKnobType;

// call once, before anything is drawn. Prepares the knob in the sizes that the zoom animation needs
void display_skin_init(void);

// The largest prepared knob that isn't wider than "size", NULL if there is none. It is a square without transparency,
// which saves half a megabyte: draw it through a round mask
const lv_img_dsc_t* display_skin_get_knob(tKnobType type, lv_coord_t size);

uint32_t display_skin_get_color(tFinish finish);

// Gets darker to the bottom. "height" is the height of the object. Dim is a quiet background in the same color
void display_skin_panel(lv_obj_t* obj, tFinish finish, bool is_dim, lv_coord_t height);
void display_skin_tile(lv_obj_t* obj, const lv_img_dsc_t* image);

#endif
