#include "sdkconfig.h"


#include "esp_log.h"
#include "lvgl.h"
#include "screens.h"
#include "display_case.h"
#include "display_dial.h"
#include "display_front.h"
#include "display_knob_tap.h"
#include "display_knob_zoom.h"
#include "display_widgets.h"
#include "images/ui_images.h"

#define MAX_KNOBS               32
#define MAX_LAMPS               8
#define KNOBS_LEFT              22
#define KNOBS_WIDTH             688
#define KNOBS_WIDE_LEFT         20          // without a side
#define KNOBS_WIDE_WIDTH        760
#define KNOB_SIZE               167
#define KNOB_TOP                16
#define NAME_TOP                166
#define NAME_HEIGHT             58
#define VALUE_WIDTH             116         // the same for all
#define VALUE_PADDING           3           // centers the text
#define VALUE_GAP               2
#define KNOB_LIST_WIDTH         150
#define LAMP_LEFT               704
#define LAMP_TOP                66
#define SIDE_WIDTH              84
#define PEDAL_SIDE_LEFT         694
#define PEDAL_SIDE_TOP          60
#define PEDAL_SIDE_HEIGHT       180
#define LED_SIZE                18
#define COLOR_LED_ON            0xFF4A2A
#define COLOR_LED_OFF           0x3A1210

typedef struct
{
    lv_obj_t* slider;
    lv_obj_t* dial_obj;
    lv_obj_t* caption;          // the name and the value
    lv_obj_t* name;
    lv_obj_t* value;
    tFinish finish;
    tDial dial;
} tKnob;

typedef struct
{
    lv_obj_t* old_switch;
    lv_obj_t* image;            // NULL for a pedal
    lv_obj_t* led;
} tLamp;

typedef struct
{
    lv_obj_t* tab;
    tFinish finish;
    lv_coord_t knobs_left;
    lv_coord_t knobs_width;
} tFront;

typedef struct
{
    tFront front;
    lv_obj_t* list;             // at the place of the first knob
    uint8_t first;
    uint8_t count;
    uint8_t columns;            // that are shown now
} tSpread;

static const char* TAG = "app_front";

static tKnob Knobs[MAX_KNOBS];
static uint8_t knob_count;
static tLamp Lamps[MAX_LAMPS];
static uint8_t lamp_count;
static tFront front;                        // that is being made
static tSpread spread;

// Hiding the parent instead of the objects: their own hidden flag tells if the pedal has this parameter now
void display_front_hide(lv_obj_t* obj)
{
    static lv_obj_t* holder = NULL;

    if (holder == NULL)
    {
        holder = display_create_box(objects.settings, 0, 0, 1, 1);
        lv_obj_add_flag(holder, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_parent(obj, holder);
}

void display_front_style_label(lv_obj_t* label, uint32_t color)
{
    lv_obj_set_style_text_font(label, &ui_font_korean_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, lv_color_hex(color), LV_PART_MAIN);
}

// large and lit in a dark window, to tell it from the name at a glance
static void set_value_style(lv_obj_t* value)
{
    lv_obj_set_style_text_font(value, &ui_font_korean_24, LV_PART_MAIN);
    lv_obj_set_style_text_color(value, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_pad_ver(value, VALUE_PADDING, LV_PART_MAIN);
    display_style_sunken(value);
}

static void show_knob(tKnob* knob)
{
    bool is_hidden = lv_obj_has_flag(knob->slider, LV_OBJ_FLAG_HIDDEN);

    if (is_hidden != lv_obj_has_flag(knob->dial_obj, LV_OBJ_FLAG_HIDDEN))
    {
        if (is_hidden)
        {
            lv_obj_add_flag(knob->dial_obj, LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_clear_flag(knob->dial_obj, LV_OBJ_FLAG_HIDDEN);
        }
    }
    display_dial_set(knob->dial_obj, lv_slider_get_min_value(knob->slider), lv_slider_get_max_value(knob->slider),
        lv_slider_get_value(knob->slider));
}

static lv_coord_t get_center(const tFront* row, uint8_t column, uint8_t columns)
{
    return row->knobs_left + row->knobs_width * (2 * column + 1) / (2 * columns);
}

static void place_knob(const tKnob* knob, const tFront* row, uint8_t column, uint8_t columns)
{
    lv_coord_t center = get_center(row, column, columns);
    lv_coord_t width = row->knobs_width / columns;

    lv_obj_align(knob->dial_obj, LV_ALIGN_TOP_LEFT, center - KNOB_SIZE / 2, KNOB_TOP);
    lv_obj_set_pos(knob->caption, center - width / 2, NAME_TOP);
    lv_obj_set_width(knob->caption, width);
}

static void show_spread(void)
{
    if (spread.count == 0)
    {
        return;
    }

    bool is_last_hidden = lv_obj_has_flag(Knobs[spread.first + spread.count - 1].slider, LV_OBJ_FLAG_HIDDEN);
    uint8_t columns = is_last_hidden ? spread.count - 1 : spread.count;
    if (columns == spread.columns)
    {
        return;
    }

    spread.columns = columns;
    for (uint8_t column = 0; column < columns; column++)
    {
        place_knob(&Knobs[spread.first + column], &spread.front, column, columns);
    }
    lv_obj_set_x(spread.list, get_center(&spread.front, 0, columns) - KNOB_LIST_WIDTH / 2);
}

void display_front_spread_knobs(uint8_t count, lv_obj_t* list)
{
    spread = (tSpread){front, list, knob_count - count, count, count};
    show_spread();
}

static void show_lamp(tLamp* lamp)
{
    bool is_on = lv_obj_has_state(lamp->old_switch, LV_STATE_CHECKED);

    if (lamp->image == NULL)
    {
        lv_color_t color = lv_color_hex(is_on ? COLOR_LED_ON : COLOR_LED_OFF);
        if (lv_obj_get_style_bg_color(lamp->led, LV_PART_MAIN).full != color.full)
        {
            lv_obj_set_style_bg_color(lamp->led, color, LV_PART_MAIN);
        }
        return;
    }

    const lv_img_dsc_t* image = is_on ? &ui_img_lamp_on : &ui_img_lamp_off;
    if (lv_img_get_src(lamp->image) != image)
    {
        lv_img_set_src(lamp->image, image);
    }
}

void display_front_refresh(void)
{
    for (uint8_t index = 0; index < knob_count; index++)
    {
        show_knob(&Knobs[index]);
    }
    show_spread();
    for (uint8_t index = 0; index < lamp_count; index++)
    {
        show_lamp(&Lamps[index]);
    }
}

static void knob_touched(lv_event_t* e)
{
    tKnob* knob = lv_event_get_user_data(e);

    if (lv_event_get_code(e) == LV_EVENT_SHORT_CLICKED)
    {
        display_knob_tapped(knob->value);
    }
    if (!display_knob_zoom_is_held(e, false))
    {
        return;
    }

    tZoomTarget target = {knob->dial_obj, knob->slider, knob->value, lv_label_get_text(knob->name), knob->finish, false};

    show_knob(knob);
    display_knob_zoom_open(&target);
}

static void lamp_clicked(lv_event_t* e)
{
    tLamp* lamp = lv_event_get_user_data(e);

    // as if the switch was touched: it toggles, then its own event handler sends the state
    lv_event_send(lamp->old_switch, LV_EVENT_RELEASED, NULL);
    show_lamp(lamp);
}

void display_front_create(lv_obj_t* tab, tFinish finish, bool has_side)
{
    front = (tFront){tab, finish, has_side ? KNOBS_LEFT : KNOBS_WIDE_LEFT, has_side ? KNOBS_WIDTH : KNOBS_WIDE_WIDTH};

    lv_obj_set_style_border_width(tab, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(tab, LV_OPA_COVER, LV_PART_MAIN);

    if (finish == FINISH_AMP)
    {
        display_skin_tile(tab, &ui_img_leather);
        display_case_create_amplifier(tab, finish);
    }
    else
    {
        lv_obj_set_style_bg_color(tab, lv_color_hex(COLOR_DARK_PANEL), LV_PART_MAIN);
        display_case_create_pedal(tab, finish);
    }
}

lv_obj_t* display_front_get_tab(void)
{
    return front.tab;
}

tFinish display_front_get_finish(void)
{
    return front.finish;
}

static uint32_t get_text_color(void)
{
    return (front.finish == FINISH_AMP) ? COLOR_ENGRAVED : COLOR_CREAM;
}

static lv_coord_t get_column_center(uint8_t column, uint8_t columns)
{
    return get_center(&front, column, columns);
}

void display_front_add_knob(lv_obj_t* name, lv_obj_t* slider, lv_obj_t* value, int32_t divider, uint8_t column, uint8_t columns)
{
    if (knob_count >= MAX_KNOBS)
    {
        ESP_LOGE(TAG, "Too many knobs");
        return;
    }

    tKnob* knob = &Knobs[knob_count++];

    knob->slider = slider;
    knob->name = name;
    knob->value = value;
    knob->finish = front.finish;
    knob->dial.type = (front.finish == FINISH_AMP) ? KNOB_GOLD : KNOB_BLACK;
    knob->dial.scale_color = get_text_color();
    knob->dial.divider = divider;
    display_front_hide(slider);

    knob->dial_obj = display_dial_create(front.tab, &knob->dial);
    lv_obj_set_size(knob->dial_obj, KNOB_SIZE, KNOB_SIZE);
    lv_obj_add_event_cb(knob->dial_obj, knob_touched, LV_EVENT_ALL, knob);

    lv_obj_t* caption = display_create_box(front.tab, 0, NAME_TOP, VALUE_WIDTH, NAME_HEIGHT);
    knob->caption = caption;
    place_knob(knob, &front, column, columns);
    lv_obj_set_flex_flow(caption, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(caption, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(caption, VALUE_GAP, LV_PART_MAIN);

    lv_obj_set_parent(name, caption);
    display_front_style_label(name, get_text_color());
    lv_obj_set_style_text_font(name, &ui_font_16, LV_PART_MAIN);

    // touching the number still opens the keyboard
    lv_obj_set_parent(value, caption);
    lv_obj_set_width(value, VALUE_WIDTH);
    lv_obj_set_ext_click_area(value, 8);
    display_knob_zoom_bind_value(value);
    set_value_style(value);
    show_knob(knob);
}

void display_front_add_knob_list(lv_obj_t* list, uint8_t column, uint8_t columns)
{
    // the panel was made after it
    lv_obj_move_foreground(list);
    lv_obj_set_width(list, KNOB_LIST_WIDTH);
    lv_obj_align(list, LV_ALIGN_TOP_LEFT, get_column_center(column, columns) - KNOB_LIST_WIDTH / 2, KNOB_TOP + 60);
}

static lv_obj_t* create_amplifier_lamp(tLamp* lamp)
{
    lv_obj_t* box = display_create_box(front.tab, LAMP_LEFT, LAMP_TOP, 78, 100);

    lamp->image = lv_img_create(box);
    lv_obj_align(lamp->image, LV_ALIGN_TOP_MID, 0, 5);
    return box;
}

static lv_obj_t* create_stomp_switch(tLamp* lamp)
{
    lv_obj_t* box = display_create_box(front.tab, PEDAL_SIDE_LEFT, PEDAL_SIDE_TOP, SIDE_WIDTH, PEDAL_SIDE_HEIGHT);

    lamp->led = display_create_box(box, (SIDE_WIDTH - LED_SIZE) / 2, 8, LED_SIZE, LED_SIZE);
    lv_obj_set_style_radius(lamp->led, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(lamp->led, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(lamp->led, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(lamp->led, lv_color_hex(0xA0A0A4), LV_PART_MAIN);

    lv_obj_t* stomp = lv_img_create(box);
    lv_img_set_src(stomp, &ui_img_stomp);
    lv_obj_align(stomp, LV_ALIGN_CENTER, 0, 10);
    return box;
}

void display_front_add_enable(lv_obj_t* name, lv_obj_t* old_switch)
{
    if (lamp_count >= MAX_LAMPS)
    {
        ESP_LOGE(TAG, "Too many lamps");
        return;
    }

    tLamp* lamp = &Lamps[lamp_count++];
    lv_obj_t* box = (front.finish == FINISH_AMP) ? create_amplifier_lamp(lamp) : create_stomp_switch(lamp);

    lamp->old_switch = old_switch;
    display_front_hide(old_switch);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(box, DISPLAY_TAP_TARGET);
    lv_obj_add_event_cb(box, lamp_clicked, LV_EVENT_CLICKED, lamp);
    show_lamp(lamp);

    lv_obj_set_parent(name, box);
    display_front_style_label(name, get_text_color());
    lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, -6);
}
