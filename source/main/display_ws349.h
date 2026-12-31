#pragma once
#include "sdkconfig.h"
#include "lvgl.h"

#if CONFIG_BOARD_WS349 || defined(SIMULATOR_WS349)
#define HAS_WS349_UI 1
static inline bool ws349_active(void)
{
#ifdef SIMULATOR_WS349
    return sim_ws349;
#else
    return true;
#endif
}

// Physical panel coordinates to the common LVGL framebuffer.
static inline lv_coord_t strip_x(int x) { return (x * 800 + 320) / 640; }
static inline lv_coord_t strip_y(int y) { return (y * 480 + 86) / 172; }

extern const lv_font_t strip_compact, strip_small, strip_large, strip_digits;
lv_obj_t* ws349_text(lv_obj_t* parent, const char* text, int x, int y, uint32_t color);
void ws349_card(lv_obj_t* card, const char* title, const char* body);
lv_obj_t* ws349_key(lv_obj_t* parent, int x, int y, int w, int h, const char* text, lv_event_cb_t cb);
lv_obj_t* ws349_toast(const char* text, const char* number, uint32_t duration);
void ws349_knobs_init(lv_obj_t* menu);
bool ws349_turning(void);
void ws349_return_from_settings(bool effects);
void ws349_guard_button(lv_obj_t* button);
void ws349_hold_key(lv_obj_t* button, lv_event_cb_t action);
bool ws349_recent_header_release(void);
void ws349_list_touch(lv_indev_data_t* data);
void ws349_main_init(void);
void ws349_fit_skin(lv_img_dsc_t* image);
#endif
