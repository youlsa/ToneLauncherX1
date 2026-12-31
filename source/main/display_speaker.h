#ifndef _DISPLAY_SPEAKER_H
#define _DISPLAY_SPEAKER_H

#include "lvgl.h"

// Picture of a speaker in its cabinet with the plane of the microphones. It is calculated once, which saves flash.
// NULL if there isn't enough memory
const lv_img_dsc_t* display_speaker_get_picture(lv_coord_t width, lv_coord_t height);

// false if there was none
bool display_speaker_release(void);

#endif
