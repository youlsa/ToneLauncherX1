#include "sdkconfig.h"


#include "esp_log.h"
#include "lvgl.h"
#include "display_front.h"
#include "display_toggle.h"
#include "display_widgets.h"
#include "images/ui_images.h"

#define MAX_TOGGLES         16
#define MAX_ROWS            2
#define MAX_BUTTONS         6
#define ROW_TOP             240
#define ROW_HEIGHT          60          // for fingers
#define METAL_CENTER        20
#define NAME_CENTER         48
#define LABEL_DISTANCE      25          // from the middle of the metal
#define BUTTON_SIZE         30
#define BUTTON_CENTER       18
#define COLOR_BUTTON_EDGE   0xA0A0A4
#define COLOR_BUTTON_OFF    0x2A2C2E
#define OPACITY_OTHER       LV_OPA_70

typedef struct
{
    lv_obj_t* old_control;
    lv_obj_t* metal;
    lv_obj_t* labels[2];
} tToggle;

typedef struct
{
    lv_obj_t* old_list;
    lv_obj_t* buttons[MAX_BUTTONS];
    lv_obj_t* labels[MAX_BUTTONS];
    uint8_t group_size;
    uint8_t count;
    uint8_t shown;
} tRow;

static const char* TAG = "app_toggle";

static tToggle Toggles[MAX_TOGGLES];
static uint8_t toggle_count;
static tRow Rows[MAX_ROWS];
static uint8_t row_count;

static bool is_list(lv_obj_t* control)
{
    return lv_obj_check_type(control, &lv_dropdown_class);
}

static bool is_right(const tToggle* toggle)
{
    return is_list(toggle->old_control) ? (lv_dropdown_get_selected(toggle->old_control) != 0) : lv_obj_has_state(toggle->old_control, LV_STATE_CHECKED);
}

static void show_toggle(tToggle* toggle)
{
    bool is_at_right = is_right(toggle);
    const lv_img_dsc_t* image = is_at_right ? &ui_img_toggle_right : &ui_img_toggle_left;

    if (lv_img_get_src(toggle->metal) != image)
    {
        lv_img_set_src(toggle->metal, image);
        lv_obj_set_style_text_opa(toggle->labels[0], is_at_right ? OPACITY_OTHER : LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_text_opa(toggle->labels[1], is_at_right ? LV_OPA_COVER : OPACITY_OTHER, LV_PART_MAIN);
    }
}

static void light_button(tRow* row, uint8_t index, bool is_lit)
{
    bool is_inside = index < row->group_size;

    lv_obj_set_style_bg_color(row->buttons[index], lv_color_hex(is_lit ? COLOR_ACCENT : COLOR_BUTTON_OFF), LV_PART_MAIN);
    lv_obj_set_style_text_opa(row->labels[index], (is_lit || is_inside) ? LV_OPA_COVER : OPACITY_OTHER, LV_PART_MAIN);
    lv_obj_set_style_text_color(row->labels[index], lv_color_hex((is_lit && is_inside) ? COLOR_ON_LIGHT : COLOR_CREAM), LV_PART_MAIN);
}

static void show_row(tRow* row)
{
    uint8_t chosen = (uint8_t)lv_dropdown_get_selected(row->old_list);

    if ((chosen != row->shown) && (chosen < row->count))
    {
        light_button(row, row->shown, false);
        light_button(row, chosen, true);
        row->shown = chosen;
    }
}

static void choose(lv_obj_t* list, uint16_t entry)
{
    if (lv_dropdown_get_selected(list) != entry)
    {
        lv_dropdown_set_selected(list, entry);
        lv_event_send(list, LV_EVENT_VALUE_CHANGED, NULL);
    }
}

static void toggle_clicked(lv_event_t* e)
{
    tToggle* toggle = lv_event_get_user_data(e);

    if (is_list(toggle->old_control))
    {
        choose(toggle->old_control, is_right(toggle) ? 0 : 1);
    }
    else
    {
        // as if the switch was touched: it toggles, then its own event handler sends the state
        lv_event_send(toggle->old_control, LV_EVENT_RELEASED, NULL);
    }
    show_toggle(toggle);
}

static void button_clicked(lv_event_t* e)
{
    tRow* row = lv_event_get_user_data(e);

    choose(row->old_list, (uint16_t)lv_obj_get_index(lv_event_get_current_target(e)));
    show_row(row);
}

static lv_obj_t* create_label(lv_obj_t* parent, const char* text, lv_align_t align, lv_coord_t x, lv_coord_t center)
{
    lv_obj_t* label = lv_label_create(parent);

    lv_label_set_text_static(label, text);
    display_front_style_label(label, COLOR_CREAM);
    lv_obj_set_style_text_font(label, &ui_font_16, LV_PART_MAIN);
    lv_obj_align(label, align, x, center - ROW_HEIGHT / 2);
    return label;
}

void display_toggle_add(lv_obj_t* old_label, lv_obj_t* old_control, const tToggleLook* look)
{
    if (toggle_count >= MAX_TOGGLES)
    {
        ESP_LOGE(TAG, "Too many toggles");
        return;
    }

    tToggle* toggle = &Toggles[toggle_count++];
    lv_obj_t* box = display_create_box(display_front_get_tab(), look->x, ROW_TOP, look->width, ROW_HEIGHT);
    lv_coord_t beside = look->width / 2 + LABEL_DISTANCE;

    toggle->old_control = old_control;
    display_front_hide(old_label);
    display_front_hide(old_control);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(box, DISPLAY_TAP_TARGET);
    lv_obj_add_event_cb(box, toggle_clicked, LV_EVENT_CLICKED, toggle);

    toggle->metal = lv_img_create(box);
    lv_obj_align(toggle->metal, LV_ALIGN_CENTER, 0, METAL_CENTER - ROW_HEIGHT / 2);
    toggle->labels[0] = create_label(box, look->left, LV_ALIGN_RIGHT_MID, -beside, METAL_CENTER);
    toggle->labels[1] = create_label(box, look->right, LV_ALIGN_LEFT_MID, beside, METAL_CENTER);
    create_label(box, look->name, LV_ALIGN_CENTER, 0, NAME_CENTER);
    show_toggle(toggle);
}

void display_toggle_add_buttons(lv_obj_t* old_label, lv_obj_t* old_list, const tButtonsLook* look)
{
    if (row_count >= MAX_ROWS)
    {
        ESP_LOGE(TAG, "Too many rows");
        return;
    }

    tRow* row = &Rows[row_count++];
    lv_obj_t* box = display_create_box(display_front_get_tab(), look->x, ROW_TOP, look->width, ROW_HEIGHT);

    row->old_list = old_list;
    row->group_size = look->group_size;
    row->count = (uint8_t)LV_MIN(lv_dropdown_get_option_cnt(old_list), MAX_BUTTONS);
    display_front_hide(old_label);
    display_front_hide(old_list);
    for (uint8_t index = 0; index < row->count; index++)
    {
        lv_coord_t cell_width = look->width / row->count;
        lv_obj_t* cell = display_create_box(box, index * cell_width, 0, cell_width, ROW_HEIGHT);
        lv_obj_t* button = display_create_box(cell, (cell_width - BUTTON_SIZE) / 2, BUTTON_CENTER - BUTTON_SIZE / 2, BUTTON_SIZE, BUTTON_SIZE);

        lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(cell, DISPLAY_TAP_TARGET);
        lv_obj_add_event_cb(cell, button_clicked, LV_EVENT_CLICKED, row);
        lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_width(button, 3, LV_PART_MAIN);
        lv_obj_set_style_border_color(button, lv_color_hex(COLOR_BUTTON_EDGE), LV_PART_MAIN);
        row->buttons[index] = button;
        row->labels[index] = create_label(cell, look->names[index], LV_ALIGN_CENTER, 0, (index < look->group_size) ? BUTTON_CENTER : NAME_CENTER);
        light_button(row, index, false);
    }
    if (look->group != NULL)
    {
        lv_coord_t center = look->width * look->group_size / row->count / 2;
        create_label(box, look->group, LV_ALIGN_CENTER, center - look->width / 2, NAME_CENTER);
    }
    light_button(row, 0, true);
    show_row(row);
}

void display_toggle_refresh(void)
{
    for (uint8_t index = 0; index < toggle_count; index++)
    {
        show_toggle(&Toggles[index]);
    }
    for (uint8_t index = 0; index < row_count; index++)
    {
        show_row(&Rows[index]);
    }
}
