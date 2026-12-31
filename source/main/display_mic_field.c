#include "sdkconfig.h"


#include <math.h>
#include "esp_err.h"
#include "lvgl.h"
#include "control.h"
#include "tonex_params.h"
#include "usb_comms.h"
#include "display_mic_field.h"
#include "display_mic_icon.h"
#include "display_param.h"
#include "display_speaker.h"
#include "display_widgets.h"
#include "mic_perspective.h"

#define SEND_INTERVAL           50          // msec
#define SETTLE_TIME             400         // msec, until the pedal has the last position

#define RETRY_INTERVAL          1000        // msec, if there was no memory for the speaker

#define FIELD_WIDTH             552
#define FIELD_HEIGHT            396

typedef struct
{
    uint16_t type_param;
    uint16_t x_param;
    uint16_t z_param;
    tMicIcon icon;
} tMic;

static tMic Mics[MIC_COUNT] =
{
    {TONEX_PARAM_VIR_MIC_1, TONEX_PARAM_VIR_MIC_1_X, TONEX_PARAM_VIR_MIC_1_Z, {.number = 1, .color = COLOR_ACCENT}},
    {TONEX_PARAM_VIR_MIC_2, TONEX_PARAM_VIR_MIC_2_X, TONEX_PARAM_VIR_MIC_2_Z, {.number = 2, .color = COLOR_SECOND}},
};

static lv_obj_t* field;
static lv_obj_t* speaker_image = NULL;
static uint32_t last_speaker_time;
static tMic* dragged_mic = NULL;
static lv_point_t grab_offset;
static uint32_t last_send_time;
static uint32_t last_move_time;
static uint32_t dragged_preset;
static bool has_moved = false;

// the one nearer to the viewer covers the other
static void sort_mics(void)
{
    float distances[MIC_COUNT];

    for (uint8_t index = 0; index < MIC_COUNT; index++)
    {
        distances[index] = mic_perspective_project(mic_perspective_get_place(Mics[index].icon.x, Mics[index].icon.z, 0)).unit;
    }
    uint8_t front = (distances[1] >= distances[0]) ? 1 : 0;

    if (lv_obj_get_index(Mics[front].icon.obj) < lv_obj_get_index(Mics[1 - front].icon.obj))
    {
        lv_obj_swap(Mics[0].icon.obj, Mics[1].icon.obj);
    }
}

static void show_mic(tMic* mic, float x, float z, uint8_t type)
{
    // nothing is drawn again if nothing changed
    if ((mic->icon.x != x) || (mic->icon.z != z) || (mic->icon.type != type))
    {
        mic->icon.x = x;
        mic->icon.z = z;
        mic->icon.type = type;
        display_mic_icon_update(&mic->icon);
        sort_mics();
    }
}

static void send_position(const tMic* mic)
{
    if (control_get_current_preset_index() == dragged_preset)
    {
        usb_modify_parameter(mic->x_param, mic->icon.x);
        usb_modify_parameter(mic->z_param, mic->icon.z);
        last_send_time = lv_tick_get();
    }
}

static lv_point_t get_finger(void)
{
    lv_point_t point;

    lv_indev_get_point(lv_indev_get_act(), &point);
    point.x -= field->coords.x1;
    point.y -= field->coords.y1;
    return point;
}

static int32_t get_distance(lv_point_t finger, lv_point_t point)
{
    int32_t x = finger.x - point.x;
    int32_t y = finger.y - point.y;

    return x * x + y * y;
}

static void grab_nearest_mic(void)
{
    lv_point_t finger = get_finger();
    int32_t nearest = INT32_MAX;

    for (uint8_t index = 0; index < MIC_COUNT; index++)
    {
        tMicPoint center = mic_perspective_project(mic_perspective_get_place(Mics[index].icon.x, Mics[index].icon.z, 0));
        lv_point_t capsule = {lroundf(center.x), lroundf(center.y)};
        // the body can be held as well
        int32_t distance = LV_MIN(get_distance(finger, capsule), get_distance(finger, Mics[index].icon.badge));

        if (distance < nearest)
        {
            nearest = distance;
            dragged_mic = &Mics[index];
            grab_offset = (lv_point_t){finger.x - capsule.x, finger.y - capsule.y};
        }
    }
    dragged_preset = control_get_current_preset_index();
}

static void move_mic(void)
{
    lv_point_t finger = get_finger();
    float x;
    float z;

    mic_perspective_unproject(finger.x - grab_offset.x, finger.y - grab_offset.y, &x, &z);
    if ((x == dragged_mic->icon.x) && (z == dragged_mic->icon.z))
    {
        return;
    }

    has_moved = true;
    last_move_time = lv_tick_get();
    show_mic(dragged_mic, x, z, dragged_mic->icon.type);
    if (lv_tick_elaps(last_send_time) >= SEND_INTERVAL)
    {
        send_position(dragged_mic);
    }
}

static void field_event(lv_event_t* e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_PRESSED)
    {
        grab_nearest_mic();
    }
    else if ((code == LV_EVENT_PRESSING) && (dragged_mic != NULL))
    {
        move_mic();
    }
    else if (((code == LV_EVENT_RELEASED) || (code == LV_EVENT_PRESS_LOST)) && (dragged_mic != NULL))
    {
        if (has_moved)
        {
            send_position(dragged_mic);
        }
        dragged_mic = NULL;
    }
}

static void create_marker(const char* text, float x, float z, lv_coord_t x_offset, lv_coord_t y_offset)
{
    tMicPoint point = mic_perspective_project(mic_perspective_get_place(x, z, 0));
    lv_obj_t* label = lv_label_create(field);

    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &ui_font_korean_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, lv_color_hex(COLOR_CREAM), LV_PART_MAIN);
    lv_obj_set_pos(label, lroundf(point.x) + x_offset, lroundf(point.y) + y_offset);
}

static void show_speaker(void)
{
    last_speaker_time = lv_tick_get();
    lv_img_set_src(speaker_image, display_speaker_get_picture(FIELD_WIDTH, FIELD_HEIGHT));
}

bool display_mic_field_release(void)
{
    if (speaker_image != NULL)
    {
        lv_img_set_src(speaker_image, NULL);
        last_speaker_time = lv_tick_get() - RETRY_INTERVAL;
    }
    return display_speaker_release();
}

lv_obj_t* display_mic_field_create(lv_obj_t* parent, lv_coord_t x, lv_coord_t y)
{
    field = display_create_box(parent, x, y, FIELD_WIDTH, FIELD_HEIGHT);
    lv_obj_set_style_bg_opa(field, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(field, lv_color_hex(COLOR_DARK_PANEL), LV_PART_MAIN);
    lv_obj_add_flag(field, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(field, field_event, LV_EVENT_ALL, NULL);

    speaker_image = lv_img_create(field);
    show_speaker();

    create_marker("Center", 0, MIC_RANGE / 2, -88, -22);
    create_marker("Edge", MIC_RANGE, MIC_RANGE / 2, 14, 4);
    create_marker("Near", MIC_RANGE * 0.6f, 0, 18, -26);
    create_marker("Far", MIC_RANGE / 2, MIC_RANGE, -52, 4);

    for (uint8_t index = 0; index < MIC_COUNT; index++)
    {
        display_mic_icon_create(field, &Mics[index].icon);
    }
    return field;
}

void display_mic_field_get_position(uint8_t mic, float* x, float* z)
{
    *x = Mics[mic].icon.x;
    *z = Mics[mic].icon.z;
}

void display_mic_field_refresh(void)
{
    if ((lv_img_get_src(speaker_image) == NULL) && (lv_tick_elaps(last_speaker_time) >= RETRY_INTERVAL))
    {
        show_speaker();
    }

    // the finger is ahead of the pedal
    if (has_moved && (control_get_current_preset_index() == dragged_preset)
        && ((dragged_mic != NULL) || (lv_tick_elaps(last_move_time) < SETTLE_TIME)))
    {
        return;
    }

    for (uint8_t index = 0; index < MIC_COUNT; index++)
    {
        tMic* mic = &Mics[index];
        float x;
        float z;
        float type;

        if (display_param_get(mic->x_param, &x) && display_param_get(mic->z_param, &z) && display_param_get(mic->type_param, &type))
        {
            show_mic(mic, x, z, (uint8_t)type);
        }
    }
}
