#include "sdkconfig.h"


#include "lvgl.h"
#include "display_lock.h"
#include "display_ws349.h"
#include "display_tool.h"
#include "display_widgets.h"

static lv_obj_t* shield = NULL;

static void unlock_clicked(lv_event_t* e)
{
    // needs a long press, see below
}

static void unlock_long_pressed(lv_event_t* e)
{
    if (shield != NULL)
    {
        lv_obj_del_async(shield);
        shield = NULL;

        // or the finger would press the button below
        lv_indev_wait_release(lv_indev_get_act());
    }
}

bool display_lock_is_open(void)
{
    return shield != NULL;
}

void display_lock_open(lv_obj_t* screen, lv_coord_t bar_height)
{
    if (shield != NULL)
    {
        return;
    }

    shield = display_create_box(screen, 0, 0, LV_HOR_RES, LV_VER_RES);
    lv_obj_add_flag(shield, LV_OBJ_FLAG_CLICKABLE);
    // or swiping would change the preset
    lv_obj_clear_flag(shield, LV_OBJ_FLAG_GESTURE_BUBBLE);

#ifdef HAS_WS349_UI
    if (ws349_active())
    {
        lv_obj_set_style_bg_color(shield, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(shield, LV_OPA_30, 0);
        lv_obj_t* key = ws349_key(shield, 6, 118, 628, 48, "Locked. Hold to unlock", unlock_clicked);
        lv_obj_set_style_text_color(lv_obj_get_child(key, 0), lv_color_hex(0xffc66b), 0);
        ws349_hold_key(key, unlock_long_pressed);
        return;
    }
#endif
    lv_obj_t* bar = display_create_bar(shield, LV_VER_RES - bar_height, bar_height, false);
    lv_obj_t* unlock = display_create_tool(bar, "", "Locked. Hold to unlock", 0, LV_HOR_RES, bar_height, unlock_clicked);
    lv_obj_set_style_text_font(lv_obj_get_child(unlock, 0), &ui_font_korean_24, LV_PART_MAIN);
    if (display_compact_buttons()) display_hold_key(unlock, unlock_long_pressed, 5);
    else lv_obj_add_event_cb(unlock, unlock_long_pressed, LV_EVENT_LONG_PRESSED, NULL);
}
