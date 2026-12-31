#include "sdkconfig.h"


#include "esp_err.h"
#include "lvgl.h"
#include "screens.h"
#include "control.h"
#include "display_help.h"
#include "display_main_top.h"
#include "display_stage.h"
#include "display_tool.h"
#include "display_widgets.h"

#define COLOR_ICON_OFF          0x5A595A
#define TOP_HEIGHT              50
#define TAP_WIDTH               172
#define TAP_PADDING             12
#define TAP_HEIGHT              40
#define HELP_LEFT               328
#define HELP_WIDTH              56
#define ICON_COUNT              4
#define HUB_ICON                3
#define ICON_GAP                44

// The status objects of screens.c are out of sight, but still tell the state
typedef struct
{
    const char* text;
    lv_obj_t** connected;       // shown while there is a connection
    lv_obj_t* label;
} tIcon;

static tIcon Icons[ICON_COUNT] =
{
    {LV_SYMBOL_USB, &objects.ui_usb_status_ok, NULL},
    {LV_SYMBOL_BLUETOOTH, &objects.ui_bt_status_conn, NULL},
    {LV_SYMBOL_WIFI, &objects.ui_wi_fi_status_conn, NULL},
    {"HUB", &objects.ui_hub_status_conn, NULL}
};

// on press, a release comes too late for the beat
static void tempo_tapped(lv_event_t* e)
{
    control_trigger_tap_tempo();
}

static void help_clicked(lv_event_t* e)
{
    display_help_open(HELP_MAIN);
}

void display_main_style_text(lv_obj_t* label, const lv_font_t* font, uint32_t color)
{
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, lv_color_hex(color), LV_PART_MAIN);
}

// a small title and its value next to each other, in the top bar
static void arrange_value(lv_obj_t* container, lv_coord_t x, lv_coord_t width, lv_obj_t* title, lv_obj_t* value, lv_coord_t value_left)
{
    lv_obj_set_pos(container, x, 0);
    lv_obj_set_size(container, width, TOP_HEIGHT);
    lv_obj_clear_flag(container, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_set_width(title, LV_SIZE_CONTENT);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);
    display_main_style_text(title, &ui_font_korean_20, COLOR_MUTED);
    lv_obj_set_width(value, LV_SIZE_CONTENT);
    lv_obj_align(value, LV_ALIGN_LEFT_MID, value_left, 0);
    display_main_style_text(value, &ui_font_korean_24, COLOR_TEXT);
}

void display_main_top_refresh(void)
{
    for (uint32_t index = 0; index < ICON_COUNT; index++)
    {
        const tIcon* icon = &Icons[index];
        bool is_connected = !lv_obj_has_flag(*icon->connected, LV_OBJ_FLAG_HIDDEN);
        lv_color_t color = lv_color_hex(is_connected ? COLOR_ACCENT : COLOR_ICON_OFF);

        // few use one, so it only shows up when it is there
        display_set_hidden(icon->label, (index == HUB_ICON) && !is_connected);

        if (lv_obj_get_style_text_color(icon->label, LV_PART_MAIN).full != color.full)
        {
            lv_obj_set_style_text_color(icon->label, color, LV_PART_MAIN);
        }
    }
}

static void create_icons(void)
{
    lv_obj_t* const pictures[] = {objects.ui_usb_status_fail, objects.ui_usb_status_ok, objects.ui_bt_status_disconn,
        objects.ui_bt_status_conn, objects.ui_wi_fi_status_disconn, objects.ui_wi_fi_status_conn, objects.ui_hub_status_disconn,
        objects.ui_hub_status_conn};

    for (uint32_t index = 0; index < sizeof(pictures) / sizeof(pictures[0]); index++)
    {
        lv_obj_set_y(pictures[index], LV_VER_RES);
    }
    for (uint32_t index = 0; index < ICON_COUNT; index++)
    {
        Icons[index].label = lv_label_create(objects.ui_touch_gesture_container);
        lv_label_set_text_static(Icons[index].label, Icons[index].text);
        display_main_style_text(Icons[index].label, &ui_font_korean_24, COLOR_ICON_OFF);
        lv_obj_align(Icons[index].label, LV_ALIGN_TOP_RIGHT, -SCREEN_MARGIN - (lv_coord_t)index * ICON_GAP, (TOP_HEIGHT - ui_font_korean_24.line_height) / 2);
    }
}

void display_main_top_init(void)
{
    lv_obj_set_height(objects.ui_top_panel, TOP_HEIGHT);
    lv_obj_set_style_bg_color(objects.ui_top_panel, lv_color_hex(COLOR_CHAIN), LV_PART_MAIN);
    lv_obj_set_style_border_color(objects.ui_top_panel, lv_color_hex(COLOR_CHAIN), LV_PART_MAIN);

    arrange_value(objects.ui_bank_container, SCREEN_MARGIN + 4, 110, objects.ui_bank_title_label, objects.ui_bank_value_label, 60);
    arrange_value(objects.ui_bpm_container, 136, TAP_WIDTH, objects.ui_bpm_title_label, objects.ui_bpm_value_label, 56);

    // tap tempo
    lv_obj_t* tap = objects.ui_bpm_container;
    lv_obj_set_y(tap, (TOP_HEIGHT - TAP_HEIGHT) / 2);
    lv_obj_set_height(tap, TAP_HEIGHT);
    lv_obj_set_style_pad_left(tap, TAP_PADDING, LV_PART_MAIN);
    lv_obj_set_style_radius(tap, CORNER_RADIUS, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(tap, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(tap, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(tap, lv_color_hex(COLOR_BUTTON), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(tap, 0, LV_PART_MAIN);
    display_tool_add_line(tap);
    lv_obj_set_x(lv_obj_get_child(tap, lv_obj_get_child_cnt(tap) - 1), -TAP_PADDING);
    lv_obj_set_ext_click_area(tap, 12);
    lv_obj_add_flag(tap, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(tap, DISPLAY_TEMPO_TARGET);
    lv_obj_add_event_cb(tap, tempo_tapped, LV_EVENT_PRESSED, NULL);
    lv_obj_clear_flag(objects.ui_bpm_indicator, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(objects.ui_bpm_indicator, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(objects.ui_bpm_indicator, 18, 18);
    lv_obj_align(objects.ui_bpm_indicator, LV_ALIGN_LEFT_MID, 126, 0);
    lv_obj_set_style_bg_color(objects.ui_bpm_indicator, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    lv_obj_set_style_bg_grad_dir(objects.ui_bpm_indicator, LV_GRAD_DIR_NONE, LV_PART_MAIN);
    lv_obj_set_style_border_width(objects.ui_bpm_indicator, 0, LV_PART_MAIN);

    lv_obj_t* help = display_create_tool(lv_obj_get_parent(tap), "", "?", HELP_LEFT, HELP_WIDTH, TAP_HEIGHT, help_clicked);
    lv_obj_set_y(help, (TOP_HEIGHT - TAP_HEIGHT) / 2);
    display_tool_add_line(help);
    create_icons();
}
