#include "display_ws349.h"

#ifdef HAS_WS349_UI
#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "screens.h"
#include "control.h"
#include "cabinet_choice.h"
#include "usb_comms.h"
#include "display_details.h"
#include "display_help.h"
#include "display_korean.h"
#include "display_performance.h"
#include "display_preset_list.h"
#include "display_save.h"
#include "display_scene_row.h"
#include "display_stage.h"
#include "display_widgets.h"
#include "ui_language.h"

// The panel compresses Y 2.23 times more than X. Resample the existing 4-bit
// font one glyph at a time, including the Montserrat check and close symbols.
// The smaller font also includes syllables absent from the UI subset.
static bool source_glyph(const lv_font_t* font, lv_font_glyph_dsc_t* g, uint32_t ch, uint32_t next)
{
    if (lv_font_get_glyph_dsc(font->dsc, g, ch, next)) return true;
    return font->dsc == &ui_font_korean_24 && lv_font_get_glyph_dsc(&ui_font_korean_20, g, ch, next);
}

static bool strip_metrics(const lv_font_t* font, lv_font_glyph_dsc_t* g, uint32_t ch, uint32_t next)
{
    if (!source_glyph(font, g, ch, next) || g->bpp != 4)
        return false;

    bool large = font == &strip_large;
    int sx = large ? 15 : 10;
    int sy = large ? 33 : 22;
    g->adv_w = (g->adv_w * sx + 5) / 10;
    g->box_w = (g->box_w * sx + 5) / 10;
    g->box_h = (g->box_h * sy + 5) / 10;
    g->ofs_x = g->ofs_x * sx / 10;
    g->ofs_y = g->ofs_y * sy / 10;
    return g->box_w <= 48 && g->box_h <= 96;
}

static const uint8_t* strip_bitmap(const lv_font_t* font, uint32_t ch)
{
    static uint8_t pixels[48 * 96 / 2];
    lv_font_glyph_dsc_t src, dst;
    if (!strip_metrics(font, &dst, ch, 0) ||
        !source_glyph(font, &src, ch, 0))
        return NULL;
    const uint8_t* data = lv_font_get_glyph_bitmap(src.resolved_font, ch);
    if (!data) return NULL;

    int out = 0;
    for (int y = 0; y < dst.box_h; y++)
    {
        int row = (2 * y + 1) * src.box_h / (2 * dst.box_h);
        for (int x = 0; x < dst.box_w; x++, out++)
        {
            int i = row * src.box_w + (2 * x + 1) * src.box_w / (2 * dst.box_w);
            uint8_t value = (i & 1) ? data[i / 2] & 15 : data[i / 2] >> 4;
            if (out & 1) pixels[out / 2] |= value;
            else pixels[out / 2] = value << 4;
        }
    }
    return pixels;
}

const lv_font_t strip_compact = {
    .dsc = &ui_font_korean_20, .get_glyph_dsc = strip_metrics, .get_glyph_bitmap = strip_bitmap, .line_height = 49, .base_line = 9
};
const lv_font_t strip_small = {
    .dsc = &ui_font_korean_24, .get_glyph_dsc = strip_metrics, .get_glyph_bitmap = strip_bitmap, .line_height = 60, .base_line = 11
};
const lv_font_t strip_large = {
    .dsc = &ui_font_korean_24, .get_glyph_dsc = strip_metrics, .get_glyph_bitmap = strip_bitmap, .line_height = 90, .base_line = 17
};

const lv_font_t strip_digits = {
    .dsc = &ui_font_48, .get_glyph_dsc = strip_metrics, .get_glyph_bitmap = strip_bitmap,
    .line_height = 117, .base_line = 22
};

// Compensate for the unequal framebuffer scales once per skin change. Keep
// the original partition data and the skin picker's thumbnails untouched.
void ws349_fit_skin(lv_img_dsc_t* image)
{
    enum { WIDTH = 328, HEIGHT = 245 };
    static uint8_t* pixels;
    if (!pixels)
        pixels = heap_caps_malloc(WIDTH * HEIGHT * 3, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!pixels) return;

    int width = image->header.w * WIDTH / 397;
    for (int y = 0; y < HEIGHT; y++)
    {
        int row = (2 * y + 1) * image->header.h / (2 * HEIGHT);
        for (int x = 0; x < width; x++)
        {
            int col = (2 * x + 1) * image->header.w / (2 * width);
            memcpy(pixels + 3 * (y * width + x), image->data + 3 * (row * image->header.w + col), 3);
        }
    }
    image->header.w = width;
    image->header.h = HEIGHT;
    image->data = pixels;
    image->data_size = width * HEIGHT * 3;
}

typedef enum { HOME, EFFECTS, SCENES, MORE, PAGE_COUNT } tPage;
static lv_obj_t* pages[PAGE_COUNT];
static lv_obj_t *divider, *number, *name, *bank, *tempo, *usb, *connections, *tap;
static lv_obj_t* effects[8];

lv_obj_t* ws349_text(lv_obj_t* parent, const char* text, int x, int y, uint32_t color)
{
    lv_obj_t* obj = display_create_label(parent, text, color);
    lv_obj_set_style_text_font(obj, &strip_small, 0);
    lv_obj_set_pos(obj, strip_x(x), strip_y(y));
    return obj;
}

lv_obj_t* ws349_key(lv_obj_t* parent, int x, int y, int w, int h, const char* text, lv_event_cb_t cb)
{
    lv_obj_t* obj = display_create_button(parent, text, strip_x(w), strip_y(h), cb);
    lv_obj_set_pos(obj, strip_x(x), strip_y(y));
    lv_obj_set_style_radius(obj, 9, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x272c30), 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_text_font(lv_obj_get_child(obj, 0), &strip_small, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_GESTURE_BUBBLE);
    return obj;
}

static void refresh(lv_timer_t* timer);

static void show_page(tPage page)
{
    for (int i = EFFECTS; i < PAGE_COUNT; i++)
        display_set_hidden(pages[i], i != page);
}

void ws349_return_from_settings(bool effects)
{
    show_page(effects ? EFFECTS : HOME);
}

static void navigate(lv_event_t* e)
{
    show_page((tPage)(uintptr_t)lv_obj_get_user_data(lv_event_get_target(e)));
    refresh(NULL);
}

static void list_clicked(lv_event_t* e) { display_preset_list_open(); }
static void perform_clicked(lv_event_t* e) { display_performance_open(); }
static void save_clicked(lv_event_t* e) { display_save_open(); }
static void help_clicked(lv_event_t* e) { display_help_open(HELP_MAIN); }
static void tap_pressed(lv_event_t* e) { control_trigger_tap_tempo(); }

// SCREEN_LOADED runs synchronously. Select the destination before it
// lays out the dials and the matching toolbar, including on first entry.
static void open_knobs(tStageId stage)
{
    lv_tabview_set_act(objects.ui_settings_tab_view, stage == STAGE_CAB ? STAGE_AMP : stage, LV_ANIM_OFF);
    lv_event_send(objects.ui_settings_image, LV_EVENT_PRESSED, NULL);
}

static void settings_clicked(lv_event_t* e)
{
    show_page(HOME);
    open_knobs(STAGE_GLOBAL);
}

static void tool(int x, int w, const char* symbol, const char* text, lv_event_cb_t cb, tPage page)
{
    lv_obj_t* button = ws349_key(pages[HOME], x, 112, w, 52, text, cb);
    lv_obj_set_user_data(button, (void*)(uintptr_t)page);
    if (symbol)
    {
        lv_obj_set_flex_flow(button, LV_FLEX_FLOW_ROW_REVERSE);
        lv_obj_set_flex_align(button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(button, 9, 0);
        ws349_text(button, symbol, 0, 0, COLOR_ACCENT);
    }
}

#define EFFECT_HOLD_MS 400
#define HEADER_RELEASE_MS 150

void ws349_guard_button(lv_obj_t* button)
{
    display_guard_button(button);
}

void ws349_hold_key(lv_obj_t* button, lv_event_cb_t action)
{
    display_hold_key(button, action, strip_y(4));
}

// Measure from the first missing sample, not from the debounced click.
// Only dial presses consult this guard, so neighboring switches stay usable.
bool ws349_recent_header_release(void)
{
    return display_button_recent_release(strip_y(56), HEADER_RELEASE_MS);
}

static void effect_event(lv_event_t* e)
{
    tStageId id = (tStageId)(uintptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    if (display_button_held()) return;
    if (lv_event_get_code(e) == LV_EVENT_PRESSING)
    {
        // Only a real touch sample can confirm a hold. The grace period
        // after lifting a finger must never push a short tap over the limit.
        if (!display_button_take_hold(EFFECT_HOLD_MS)) return;
        lv_indev_wait_release(lv_indev_get_act());
        open_knobs(id);
    }
    else if (id == STAGE_EQ)
    {
        // EQ has no bypass parameter.
        open_knobs(id);
    }
    else if (usb_get_connected_modeller_type() != AMP_MODELLER_NONE)
    {
        // Use the same controls as the knob screen: update the visible state
        // and send once, without waiting for the pedal to echo the last tap.
        lv_obj_t* toggle = display_stage_enable_switch(id);
        if (toggle) lv_event_send(toggle, LV_EVENT_RELEASED, NULL);
        else if (id == STAGE_CAB)
        {
            lv_obj_t* cab = objects.ui_cabinet_model_dropdown;
            uint16_t type = cabinet_choice_toggle(control_get_current_preset_index(), lv_dropdown_get_selected(cab));
            lv_dropdown_set_selected(cab, type);
            lv_event_send(cab, LV_EVENT_VALUE_CHANGED, NULL);
        }
        lv_obj_t* button = lv_event_get_target(e);
        if (display_stage_is_on(id)) lv_obj_add_state(button, LV_STATE_CHECKED);
        else lv_obj_clear_state(button, LV_STATE_CHECKED);
    }
}

static void refresh_effects(void)
{
    static const char* const names[STAGE_COUNT] = {
        [STAGE_GATE]="Gate", [STAGE_COMP]="Comp", [STAGE_AMP]="Amp", [STAGE_CAB]="Cab",
        [STAGE_EQ]="EQ", [STAGE_MOD]="Mod", [STAGE_DELAY]="Delay", [STAGE_REVERB]="Reverb"
    };
    uint8_t order[STAGE_COUNT];
    uint32_t count = display_stage_get_order(order);
    for (unsigned i = 0; i < count && i < 8; i++)
    {
        lv_obj_t* button = effects[i];
        tStageId id = order[i];
        if (!lv_obj_has_state(button, LV_STATE_PRESSED))
        {
            lv_obj_set_user_data(button, (void*)(uintptr_t)id);
            display_set_text(lv_obj_get_child(button, 0), names[id]);
        }
        if (display_stage_is_on(id)) lv_obj_add_state(button, LV_STATE_CHECKED);
        else lv_obj_clear_state(button, LV_STATE_CHECKED);
    }
}

static void create_pages(void)
{
    const char* fx = ui_language_is_english() ? "Effects" : "이펙트";
    const char* perform = ui_language_is_english() ? "Perform" : "공연";
    const char* titles[] = {"", fx, "Scene  /  Boost", ""};
    tool(8, 128, LV_SYMBOL_LIST, "List", list_clicked, HOME);
    tool(142, 128, LV_SYMBOL_SHUFFLE, fx, navigate, EFFECTS);
    tool(276, 128, LV_SYMBOL_DIRECTORY, "Scene", navigate, SCENES);
    tool(410, 158, LV_SYMBOL_PLAY, perform, perform_clicked, HOME);
    tool(574, 58, NULL, "...", navigate, MORE);

    for (int i = EFFECTS; i < PAGE_COUNT; i++)
    {
        lv_obj_t* page = display_create_box(pages[HOME], 0, 0, LV_HOR_RES, LV_VER_RES);
        pages[i] = page;
        lv_obj_set_style_bg_color(page, lv_color_hex(0x0d1012), 0);
        lv_obj_set_style_bg_opa(page, LV_OPA_COVER, 0);
        lv_obj_add_flag(page, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(page, LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_t* heading = ws349_text(page, titles[i], 14, 19, COLOR_TEXT);
        if (i == MORE) connections = heading;
        else display_style_title(heading);
        ws349_key(page, 524, 6, 108, 46, "Close", navigate);
    }
    for (int i = 0; i < 8; i++)
    {
        lv_obj_t* button = ws349_key(pages[EFFECTS], 8 + 157 * (i % 4), 58 + 56 * (i / 4), 151, 50, "", effect_event);
        effects[i] = button;
        ws349_guard_button(button);
        lv_obj_add_event_cb(button, effect_event, LV_EVENT_PRESSING, NULL);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x196947), LV_STATE_CHECKED);
    }
    display_scene_row_create(pages[SCENES], &(lv_area_t){10, 162, 789, 457}, SCENE_ROW_EDIT);
    ws349_key(pages[MORE], 8, 60, 151, 104, "Settings", settings_clicked);
    ws349_key(pages[MORE], 165, 60, 151, 104, "Save", save_clicked);
    tap = ws349_key(pages[MORE], 322, 60, 151, 104, "", tap_pressed);
    lv_obj_remove_event_cb(tap, tap_pressed);
    lv_obj_add_flag(tap, DISPLAY_TEMPO_TARGET);
    lv_obj_add_event_cb(tap, tap_pressed, LV_EVENT_PRESSED, NULL);
    ws349_key(pages[MORE], 479, 60, 153, 104, "Help", help_clicked);
    show_page(HOME);
}

static void refresh_preset(void)
{
    static char previous[96];
    static int last_note = -1;
    const char* text = lv_label_get_text(objects.ui_preset_heading_label);
    display_details_refresh();
    int note = display_details_get_height();
    if (last_note == note && !strcmp(previous, text)) return;
    last_note = note;
    snprintf(previous, sizeof(previous), "%s", text);
    const char* sep = strstr(text, ": ");
    bool numbered = sep && sep > text && sep - text <= 3 && strspn(text, "0123456789") == (size_t)(sep - text);
    char digits[5] = "";
    if (numbered)
    {
        snprintf(digits, sizeof(digits), "%s%.*s", sep == text + 1 ? "0" : "", (int)(sep - text), text);
        text = sep + 2;
    }
    lv_obj_set_style_text_font(number, strlen(digits) <= 2 ? &strip_digits : &strip_large, 0);
    display_set_text(number, digits);
    display_set_hidden(divider, !numbered);
    int left = numbered ? 365 : 296;
    int height = strip_y(70) - note;
    static const lv_font_t* const sizes[] = {&strip_large, &strip_small};
    display_fit_text(name, text, sizes, 2, strip_x(632 - left), height);
    lv_obj_set_pos(name, strip_x(left), strip_y(34) + (height - lv_obj_get_style_height(name, 0)) / 2);
}

static bool online(lv_obj_t* indicator)
{
    return !lv_obj_has_flag(indicator, LV_OBJ_FLAG_HIDDEN);
}

static void refresh(lv_timer_t* timer)
{
    if (lv_scr_act() != objects.screen1) return;
    if (!lv_obj_has_flag(pages[EFFECTS], LV_OBJ_FLAG_HIDDEN))
    {
        refresh_effects();
        return;
    }
    refresh_preset();
    char text[80];
    snprintf(text, sizeof(text), "BANK %s", lv_label_get_text(objects.ui_bank_value_label));
    display_set_text(bank, text);
    const char* bpm = lv_label_get_text(objects.ui_bpm_value_label);
    snprintf(text, sizeof(text), "%s BPM", bpm);
    display_set_text(tempo, text);
    bool connected = online(objects.ui_usb_status_ok);
    display_set_text(usb, connected ? LV_SYMBOL_USB " USB" : "USB OFF");
    lv_color_t color = lv_color_hex(connected ? COLOR_ACCENT : COLOR_GOLD);
    if (lv_obj_get_style_text_color(usb, 0).full != color.full)
        lv_obj_set_style_text_color(usb, color, 0);
    if (!lv_obj_has_flag(pages[MORE], LV_OBJ_FLAG_HIDDEN))
    {
        snprintf(text, sizeof(text), "USB %s   BT %s   WiFi %s   HUB %s", connected ? "ON":"OFF",
            online(objects.ui_bt_status_conn) ? "ON":"OFF", online(objects.ui_wi_fi_status_conn) ? "ON":"OFF",
            online(objects.ui_hub_status_conn) ? "ON":"OFF");
        display_set_text(connections, text);
        snprintf(text, sizeof(text), "TAP  %s", bpm);
        display_set_text(lv_obj_get_child(tap, 0), text);
    }
}

void ws349_main_init(void)
{
    lv_obj_t* parent = objects.ui_touch_gesture_container;
    lv_obj_t* home = display_create_box(parent, 0, 0, LV_HOR_RES, LV_VER_RES);
    pages[HOME] = home;
    lv_obj_set_style_bg_color(home, lv_color_hex(0x0d1012), 0);
    lv_obj_set_style_bg_opa(home, LV_OPA_COVER, 0);
    lv_obj_add_flag(home, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(home, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_t* skin = objects.ui_skins;
    lv_obj_set_parent(skin, home);
    lv_obj_set_pos(skin, strip_x(8), strip_y(8));
    lv_obj_set_size(skin, strip_x(274), strip_y(98));
    lv_obj_set_style_bg_color(skin, lv_color_hex(0x202326), 0);
    lv_obj_set_style_bg_opa(skin, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(skin, 9, 0);
    static lv_img_dsc_t initial;
    const lv_img_dsc_t* source = lv_img_get_src(objects.ui_skin_image);
    if (source && source->header.w == 397 && source->header.h == 133 && source->header.cf == LV_IMG_CF_TRUE_COLOR_ALPHA)
    {
        initial = *source;
        ws349_fit_skin(&initial);
        lv_img_set_src(objects.ui_skin_image, &initial);
    }

    bank = ws349_text(home, "", 296, 11, COLOR_SOFT);
    tempo = ws349_text(home, "", 420, 11, COLOR_SOFT);
    usb = ws349_text(home, "", 0, 0, COLOR_ACCENT);
    lv_obj_align(usb, LV_ALIGN_TOP_RIGHT, -strip_x(14), strip_y(11));
    number = ws349_text(home, "", 0, 0, COLOR_ACCENT);
    lv_obj_align(number, LV_ALIGN_LEFT_MID, strip_x(294), strip_y(69) - LV_VER_RES / 2);
    divider = display_create_box(home, strip_x(355), strip_y(43), 2, strip_y(52));
    lv_obj_set_style_bg_color(divider, lv_color_hex(0x3d484f), 0);
    lv_obj_set_style_bg_opa(divider, LV_OPA_COVER, 0);
    name = ws349_text(home, "", 365, 34, COLOR_TEXT);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

    lv_obj_t* heading = objects.ui_preset_heading_label;
    lv_obj_set_parent(heading, home);
    lv_obj_set_pos(heading, strip_x(290), strip_y(34));
    lv_obj_set_size(heading, strip_x(342), strip_y(72));
    lv_obj_set_parent(objects.ui_preset_details_text_area, home);
    display_details_init(&(lv_area_t){strip_x(365), strip_y(104) - strip_small.line_height, strip_x(632)-1, strip_y(104)-1});
    create_pages();
    lv_timer_create(refresh, 100, NULL);
    refresh(NULL);
}
#endif
