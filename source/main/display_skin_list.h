#ifndef _DISPLAY_SKIN_LIST_H
#define _DISPLAY_SKIN_LIST_H

#include <stdbool.h>
#include "lvgl.h"

void display_skin_list_filter_touch(lv_indev_data_t *data);

// Preload the current section into the row cache after startup.
void display_skin_list_warm(void);

// all pictures of amps and pedals, to choose one for the current preset
void display_skin_list_open(void);
bool display_skin_list_is_open(void);

// Frees the prepared rows for something else. They are read again when the list opens. False if there are none, or if it is open
bool display_skin_list_release(void);

#endif
