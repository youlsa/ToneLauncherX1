#ifndef _DISPLAY_MIC_FIELD_H
#define _DISPLAY_MIC_FIELD_H

#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

#define MIC_COUNT               2

// Speaker seen from the upper right with the two microphones in front of it, which can be moved with a finger
lv_obj_t* display_mic_field_create(lv_obj_t* parent, lv_coord_t x, lv_coord_t y);

// call regularly, shows the positions of the pedal
void display_mic_field_refresh(void);
void display_mic_field_get_position(uint8_t mic, float* x, float* z);


// Frees the picture of the speaker, it comes back with the next refresh. False if there is none
bool display_mic_field_release(void);

#endif
