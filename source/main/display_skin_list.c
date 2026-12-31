#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "lvgl.h"
#include "control.h"
#include "display_dialog.h"
#include "display_mic_field.h"
#include "display_skin_list.h"
#include "display_skin_tabs.h"
#include "display_tool.h"
#include "display_widgets.h"
#include "display_ws349.h"
#include "ui_language.h"
#include "skin_choice.h"
#include "skin_image.h"
#include "skin_merge.h"
#include "skin_order.h"

#define COLUMNS             SKIN_COLUMNS
#define CELL_WIDTH          ((LV_HOR_RES - 2 * SCREEN_MARGIN) / COLUMNS)
#define CELL_HEIGHT         84
#define GAP                 6
#define FULL_WIDTH          397         // of the picture of an amp
#define SMALL_WIDTH         176
#define LOAD_PERIOD_MS      10          // one after the other, so that the list opens at once
#define AUTOMATIC_WIDTH     150

static lv_obj_t* overlay = NULL;
static lv_obj_t* cells[SKIN_MAX];
static lv_img_dsc_t images[SKIN_MAX];
static lv_timer_t* loader = NULL;
static tSkinImage thumbnail;
static lv_obj_t* list;
static uint8_t section, selected;            // the one that is shown, and the place of the current picture
static uint8_t next_position;
static uint32_t opened_preset;

// Count completed LVGL refreshes, not touch samples or partial flushes.
static uint32_t opened_at, first_ms, scroll_start, scroll_frames, scroll_fps;
static bool scrolling, waiting_for_frame;
static void (*previous_monitor)(lv_disp_drv_t*, uint32_t, uint32_t);

// Filter only touches that start inside the grid. The header has its own buttons.
#define GRID_RELEASE_MS 80
#define GRID_TAP_SLOP 10
static lv_obj_t *grid;
static bool tracking_grid, cancel_selection;

#define MAX_TAP_MOVE    20          // sideways. Up and down it scrolls
static lv_coord_t press_x;

#ifdef HAS_WS349_UI
// Only the current preview and its immediate neighbours live in PSRAM.
static lv_obj_t* strip_tabs[SKIN_SECTIONS];
static lv_obj_t *counter, *previous_key, *next_key, *apply_key;
static int preview, load_index;
static lv_point_t grid_origin, grid_last;
static int swipe_step;

// Require actual idle samples before rearming the same arrow. A long frame
// while loading a skin must not count as continuous finger-up time.
#define ARROW_IDLE_MS 120
#define ARROW_HELD_IDLE_MS 170
#define ARROW_IDLE_SAMPLES 3
#define ARROW_STEP_MS 260
static lv_obj_t* latched_arrow;
static uint32_t idle_since, last_step;
static unsigned idle_samples;

static void strip_arrow_sample(const lv_indev_data_t* data)
{
    if (!latched_arrow) return;
    if (data->state == LV_INDEV_STATE_RELEASED)
    {
        if (idle_samples++ == 0) idle_since = lv_tick_get();
    }
    // Measure the repeat interval from the accepted step. A rejected echo
    // must not restart that interval or lock out a string of normal taps.
    // Short, deliberate taps may repeat faster than a broken sustained hold.
    unsigned idle_ms = idle_since - last_step >= ARROW_STEP_MS ? ARROW_HELD_IDLE_MS : ARROW_IDLE_MS;
    if (idle_samples >= ARROW_IDLE_SAMPLES && lv_tick_elaps(idle_since) >= idle_ms &&
        lv_tick_elaps(last_step) >= ARROW_STEP_MS)
        latched_arrow = NULL;
    if (data->state == LV_INDEV_STATE_PRESSED) idle_samples = 0;
}

static void strip_touch(lv_indev_data_t* data)
{
    static uint32_t gap_start;
    static bool gap;
    if (data->state == LV_INDEV_STATE_PRESSED)
    {
        if (!tracking_grid)
        {
            if (!lv_obj_hit_test(grid, &data->point)) return;
            tracking_grid = true;
            grid_origin = data->point;
            swipe_step = 0;
        }
        gap = false;
        grid_last = data->point;
        int dx = grid_last.x - grid_origin.x;
        int dy = grid_last.y - grid_origin.y;
        if (!swipe_step && abs(dx) >= strip_x(34) && abs(dx) * 640 / 800 > abs(dy) * 172 / 480)
            swipe_step = dx < 0 ? 1 : -1;
    }
    else if (tracking_grid)
    {
        // Bridge brief losses of contact even mid-swipe: one finger, one page.
        if (!gap) gap_start = lv_tick_get();
        gap = true;
        if (lv_tick_elaps(gap_start) < 100)
        {
            data->point = grid_last;
            data->state = LV_INDEV_STATE_PRESSED;
        }
        else
            tracking_grid = false;
    }
}
#endif

void display_skin_list_filter_touch(lv_indev_data_t *data)
{
    static lv_point_t start, last;
    static uint32_t last_contact;
    if (!grid)
        return;
#ifdef HAS_WS349_UI
    if (ws349_active())
    {
        strip_arrow_sample(data);
        strip_touch(data);
        return;
    }
#endif

    if (data->state == LV_INDEV_STATE_PRESSED)
    {
        if (!tracking_grid)
        {
            if (!lv_obj_hit_test(grid, &data->point))
                return;
            tracking_grid = true;
            start = data->point;
            // LVGL stops inertia before dispatching PRESSED to the new item.
            cancel_selection = lv_obj_is_scrolling(grid);
        }
        last = data->point;
        last_contact = lv_tick_get();
        if (abs(last.y - start.y) >= GRID_TAP_SLOP || abs(last.x - start.x) >= GRID_TAP_SLOP)
            cancel_selection = true;
    }
    else if (tracking_grid)
    {
        // Once scrolling starts, release immediately to preserve flick velocity.
        if (!lv_obj_is_scrolling(grid) && !cancel_selection && lv_tick_elaps(last_contact) < GRID_RELEASE_MS)
        {
            data->point = last;
            data->state = LV_INDEV_STATE_PRESSED;
        }
        else
            tracking_grid = false;
    }
}

static void frame_ready(lv_disp_drv_t* driver, uint32_t elapsed, uint32_t pixels)
{
    if (waiting_for_frame)
    {
        first_ms = lv_tick_elaps(opened_at);
        waiting_for_frame = false;
    }
    if (scrolling)
    {
        scroll_frames++;
    }
    if (previous_monitor)
    {
        previous_monitor(driver, elapsed, pixels);
    }
}

static void track_scroll(lv_event_t* e)
{
    if (lv_event_get_code(e) == LV_EVENT_SCROLL_BEGIN)
    {
        if (!scrolling)
        {
            scrolling = true;
            scroll_start = lv_tick_get();
            scroll_frames = 0;
        }
    }
    else if (scrolling)
    {
        uint32_t duration = lv_tick_elaps(scroll_start);
        if (duration >= 100)
        {
            scroll_fps = scroll_frames * 1000 / duration;
        }
        scrolling = false;
    }
}

static void list_deleted(lv_event_t* e)
{
    lv_obj_get_disp(overlay)->driver->monitor_cb = previous_monitor;
    scrolling = false;
    if (loader != NULL)
    {
        lv_timer_del(loader);
        loader = NULL;
    }
    skin_image_close(&thumbnail);
    for (uint32_t skin = 0; skin < SKIN_MAX; skin++)
    {
        lv_img_cache_invalidate_src(&images[skin]);
        heap_caps_free((void*)images[skin].data);
        images[skin].data = NULL;
    }
    grid = NULL;
    tracking_grid = cancel_selection = false;
    overlay = NULL;
}

static void close_clicked(lv_event_t* e)
{
    if (overlay != NULL)
    {
        lv_obj_del_async(overlay);
    }
}

static void choose_skin(uint8_t skin)
{
    if (display_check_preset(opened_preset))
    {
        control_request_skin(skin);
    }
    close_clicked(NULL);
}

static lv_coord_t get_finger_x(void)
{
    lv_point_t point;
    lv_indev_get_point(lv_indev_get_act(), &point);
    return point.x;
}

static void picture_pressed(lv_event_t* e)
{
    press_x = get_finger_x();
}

static bool is_tap(void)
{
    return !cancel_selection && (LV_ABS(get_finger_x() - press_x) <= MAX_TAP_MOVE);
}

static void skin_clicked(lv_event_t* e)
{
    uint8_t skin = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    if (skin == SKIN_AUTOMATIC || is_tap())
        choose_skin(skin);
}

static lv_color_t get_color(const uint8_t* pixel)
{
    lv_color_t color;

    memcpy((void*)&color, pixel, sizeof(color));
    return color;
}

// takes the average of four pixels for each one, on the color of the cell. Without transparency it is drawn much faster
static lv_color_t* shrink(const uint8_t* pixels, const lv_img_header_t* from, const lv_img_header_t* to)
{
    lv_color_t* small = heap_caps_malloc(to->w * to->h * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    lv_color_t* next = small;

    for (uint32_t y = 0; (small != NULL) && (y < to->h); y++)
    {
        const uint8_t* row = &pixels[(y * (from->h - 1) / to->h) * from->w * LV_IMG_PX_SIZE_ALPHA_BYTE];
        const uint8_t* below = &row[from->w * LV_IMG_PX_SIZE_ALPHA_BYTE];

        for (uint32_t x = 0; x < to->w; x++)
        {
            uint32_t left = (x * (from->w - 1) / to->w) * LV_IMG_PX_SIZE_ALPHA_BYTE;
            uint32_t right = left + LV_IMG_PX_SIZE_ALPHA_BYTE;
            lv_color_t upper = lv_color_mix(get_color(&row[left]), get_color(&row[right]), LV_OPA_50);
            lv_color_t lower = lv_color_mix(get_color(&below[left]), get_color(&below[right]), LV_OPA_50);
            lv_color_t color = lv_color_mix(upper, lower, LV_OPA_50);

            *next++ = lv_color_mix(color, lv_color_hex(COLOR_PANEL), row[left + sizeof(color)]);
        }
    }
    return small;
}

static void load_next(lv_timer_t* timer)
{
    uint8_t skin = SkinOrder[next_position];
    lv_img_header_t header;
    lv_img_dsc_t* image = &images[skin];
    // still there from the last time this section was shown
    const bool is_loaded = image->data != NULL;
    const uint8_t* pixels = is_loaded ? NULL : skin_image_open(&thumbnail, skin, &header);

    if ((pixels == NULL) && !is_loaded)
    {
        // the pictures are older than the firmware. The main screen shows this one too
        pixels = skin_image_open(&thumbnail, skin_get_older(skin), &header);
    }
    if (pixels != NULL)
    {
        image->header = header;
        image->header.cf = LV_IMG_CF_TRUE_COLOR;
        image->header.w = header.w * SMALL_WIDTH / FULL_WIDTH;
        image->header.h = header.h * SMALL_WIDTH / FULL_WIDTH;
        image->data_size = image->header.w * image->header.h * sizeof(lv_color_t);
        image->data = (const uint8_t*)shrink(pixels, &header, &image->header);
    }
    if (image->data != NULL)
    {
        lv_obj_t* picture = lv_img_create(cells[skin]);
        lv_img_set_src(picture, image);
        lv_obj_center(picture);
    }

    next_position++;
    if (next_position >= skin_section_start(section + 1))
    {
        lv_timer_del(loader);
        loader = NULL;
        skin_image_close(&thumbnail);
    }
}

static void create_cell(uint8_t position)
{
    uint8_t skin = SkinOrder[position];
    uint8_t place = position - skin_section_start(section);
    lv_obj_t* cell = display_create_box(list, (place % COLUMNS) * CELL_WIDTH + GAP / 2, (place / COLUMNS) * CELL_HEIGHT + GAP / 2,
        CELL_WIDTH - GAP, CELL_HEIGHT - GAP);

    lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(cell, lv_color_hex(COLOR_PANEL), LV_PART_MAIN);
    lv_obj_set_style_border_width(cell, 0, LV_PART_MAIN);
    lv_obj_set_style_border_color(cell, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    lv_obj_set_style_radius(cell, CORNER_RADIUS, LV_PART_MAIN);
    lv_obj_add_event_cb(cell, picture_pressed, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(cell, skin_clicked, LV_EVENT_CLICKED, (void*)(uintptr_t)skin);
    cells[skin] = cell;
}

bool display_skin_list_is_open(void)
{
    return overlay != NULL;
}

// ROW1 is optional. Older packs build equivalent rows in the same PSRAM cache.
#define ROW_WIDTH       776
#define ROW_BYTES       (ROW_WIDTH * CELL_HEIGHT * sizeof(lv_color_t))
#define CACHE_ROWS      8   // up to six visible, one on each side
#define ROW_COUNT       ((SKIN_MAX + COLUMNS - 1) / COLUMNS + SKIN_SECTIONS)
#define NO_ROW          255

typedef struct
{
    uint8_t ids[COLUMNS];
    uint32_t crc;
} tRowEntry;

typedef struct
{
    uint8_t number;
    lv_img_dsc_t image;
} tRow;

static const esp_partition_t* partition;
static bool packed_rows;
static lv_timer_t* warmup;
static int warm_index;
static tRowEntry entries[ROW_COUNT];
static size_t pixels_start;
static tRow cache[CACHE_ROWS];
static uint8_t row_count, first_row, last_row;     // of all, and those of the section
static bool row_failed;
static uint32_t row_reads;

// Long-press the empty part of the header to see timings on the device.
static void show_stats(lv_event_t* e)
{
    char text[96];
    snprintf(text, sizeof(text), "%s  %lu ms   %lu fps   %lu reads",
        partition ? (packed_rows ? "Rows" : "RAM rows") : "Legacy", (unsigned long)first_ms, (unsigned long)scroll_fps, (unsigned long)row_reads);
#ifdef ESP_PLATFORM
    size_t length = strlen(text);
    snprintf(text + length, sizeof(text) - length, "\nPSRAM free   %lu KiB",
        (unsigned long)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
#endif
    display_toast(text);
}

static void release_rows(void)
{
    for (unsigned i = 0; i < CACHE_ROWS; i++)
    {
        lv_img_cache_invalidate_src(&cache[i].image);
        heap_caps_free((void*)cache[i].image.data);
        cache[i].image.data = NULL;
        cache[i].number = NO_ROW;
    }
    partition = NULL;
}

// A firmware-only update may have changed the order or added pictures.
static bool is_same_order(void)
{
    for (uint32_t index = 0; index < SKIN_SECTIONS; index++)
    {
        uint32_t position = skin_section_start(index);
        uint32_t end = skin_section_start(index + 1);

        for (uint32_t row = skin_section_first_row(index); row < skin_section_first_row(index + 1); row++)
        {
            for (uint32_t column = 0; column < COLUMNS; column++, position++)
            {
                if (entries[row].ids[column] != (position < end ? SkinOrder[position] : NO_ROW))
                {
                    return false;
                }
            }
        }
    }
    return true;
}

static bool allocate_rows(void)
{
    for (unsigned i = 0; i < CACHE_ROWS; i++)
    {
        lv_img_dsc_t* image = &cache[i].image;
        image->data = heap_caps_malloc(ROW_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!image->data)
        {
            release_rows();
            return false;
        }
        image->header.cf = LV_IMG_CF_TRUE_COLOR;
        image->header.w = ROW_WIDTH;
        image->header.h = CELL_HEIGHT;
        image->data_size = ROW_BYTES;
        cache[i].number = NO_ROW;
    }
    return true;
}

static bool prepare_cache(void)
{
    if (partition)
    {
        return true;
    }
    const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "skins");
    uint32_t info[14] = {0};
    row_count = skin_section_first_row(SKIN_SECTIONS);
    if (ROW_WIDTH != CELL_WIDTH * COLUMNS || LV_VER_RES != 480 || !part || row_count > ROW_COUNT)
        return false;
    packed_rows = esp_partition_read(part, 0, info, sizeof(info)) == ESP_OK &&
        !memcmp(info, "TLZ4", 4) && info[2] == 1 && info[4] <= 255 && info[6] <= part->size &&
        !memcmp(&info[8], "ROW1", 4) && info[12] == row_count &&
        info[10] >= 800 + info[4] * 16 && info[10] <= info[6] &&
        info[6] - info[10] == row_count * (sizeof(tRowEntry) + ROW_BYTES) &&
        esp_partition_read(part, info[10], entries, row_count * sizeof(tRowEntry)) == ESP_OK && is_same_order();
    if (!allocate_rows() && !(display_mic_field_release() && allocate_rows()))
    {
        return false;
    }
    pixels_start = info[10] + row_count * sizeof(tRowEntry);
    partition = part;
    return true;
}

// The firmware may be newer than the skin partition. Rebuild in display
// order, mapping missing IDs to the same older pictures as the home screen.
static bool build_row(int number, lv_color_t* dest)
{
    int column_width = ROW_WIDTH / COLUMNS;
    int position = skin_section_start(section) + (number - first_row) * COLUMNS;
    int end = skin_section_start(section + 1);
    lv_color_fill(dest, lv_color_hex(COLOR_BACKGROUND), ROW_WIDTH * CELL_HEIGHT);
    for (int col = 0; col < COLUMNS && position < end; col++, position++)
    {
        lv_img_header_t header;
        uint8_t skin = SkinOrder[position];
        const uint8_t* pixels = skin_image_open(&thumbnail, skin, &header);
        if (!pixels) pixels = skin_image_open(&thumbnail, skin_get_older(skin), &header);
        if (!pixels) continue;

        lv_img_header_t size = {.w = header.w * SMALL_WIDTH / FULL_WIDTH, .h = header.h * SMALL_WIDTH / FULL_WIDTH};
        lv_color_t* small = shrink(pixels, &header, &size);
        if (!small) return false;
        int x = col * column_width;
        for (int y = GAP / 2; y < CELL_HEIGHT - GAP / 2; y++)
        {
            int inset = GAP / 2 + (y == GAP / 2 || y == CELL_HEIGHT - GAP / 2 - 1);
            lv_color_fill(dest + y * ROW_WIDTH + x + inset, lv_color_hex(COLOR_PANEL), column_width - 2 * inset);
        }
        int origin = (CELL_HEIGHT - size.h) / 2 * ROW_WIDTH + x + (column_width - size.w) / 2;
        for (int y = 0; y < size.h; y++)
            memcpy(dest + origin + y * ROW_WIDTH, small + y * size.w, size.w * sizeof(*small));
        heap_caps_free(small);
    }
    return true;
}

static void read_row(int number)
{
    if (number < first_row || number > last_row || row_failed)
    {
        return;
    }
    tRow* row = &cache[number % CACHE_ROWS];
    if (row->number == number)
    {
        return;
    }
    lv_img_cache_invalidate_src(&row->image);
    row->number = NO_ROW;
    uint8_t* pixels = (uint8_t*)row->image.data;
    bool loaded = packed_rows &&
        esp_partition_read(partition, pixels_start + number * ROW_BYTES, pixels, ROW_BYTES) == ESP_OK &&
        esp_rom_crc32_le(0, pixels, ROW_BYTES) == entries[number].crc;
    if (!loaded && !build_row(number, (lv_color_t*)pixels))
    {
        row_failed = true;
        return;
    }
    row->number = number;
    row_reads++;
}

static void cover_rows(lv_event_t* e)
{
    lv_cover_check_info_t* info = lv_event_get_param(e);
    if (info->res != LV_COVER_RES_MASKED && !row_failed)
    {
        info->res = LV_COVER_RES_COVER;
    }
}

static void draw_rows(lv_event_t* e)
{
    lv_draw_ctx_t* draw = lv_event_get_draw_ctx(e);
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_target(e), &bounds);
    lv_draw_img_dsc_t image;
    lv_draw_img_dsc_init(&image);
    // LVGL may refresh the screen in strips. Only visit intersecting rows.
    int first = first_row + LV_MAX(0, draw->clip_area->y1 - bounds.y1) / CELL_HEIGHT;
    int last = LV_MIN(last_row, first_row + (draw->clip_area->y2 - bounds.y1) / CELL_HEIGHT);
    int place = selected - (int)skin_section_start(section);
    bool is_here = skin_section_of(selected) == section;
    for (int n = first; n <= last; n++)
    {
        read_row(n);
        if (row_failed)
        {
            return;
        }
        lv_coord_t top = bounds.y1 + (n - first_row) * CELL_HEIGHT;
        lv_area_t area = {bounds.x1, top, bounds.x2, top + CELL_HEIGHT - 1};
        lv_draw_img(draw, &image, &area, &cache[n % CACHE_ROWS].image);
        if (is_here && (n == first_row + place / COLUMNS))
        {
            lv_draw_rect_dsc_t rect;
            lv_draw_rect_dsc_init(&rect);
            rect.bg_opa = LV_OPA_TRANSP;
            rect.border_width = 2;
            rect.border_color = lv_color_hex(COLOR_ACCENT);
            rect.radius = CORNER_RADIUS;
            area.x1 += place % COLUMNS * CELL_WIDTH + GAP / 2;
            area.x2 = area.x1 + CELL_WIDTH - GAP - 1;
            area.y1 += GAP / 2;
            area.y2 -= GAP / 2;
            lv_draw_rect(draw, &rect, &area);
        }
    }
}

static void row_clicked(lv_event_t* e)
{
    if (!is_tap())
    {
        return;
    }
    lv_point_t point;
    lv_area_t area;
    lv_indev_get_point(lv_indev_get_act(), &point);
    lv_obj_get_coords(lv_event_get_target(e), &area);
    int x = point.x - area.x1, y = point.y - area.y1;
    if (x < 0 || y < 0 || x >= ROW_WIDTH || x % CELL_WIDTH < GAP / 2 || x % CELL_WIDTH >= CELL_WIDTH - GAP / 2 ||
        y % CELL_HEIGHT < GAP / 2 || y % CELL_HEIGHT >= CELL_HEIGHT - GAP / 2)
    {
        return;
    }
    unsigned position = skin_section_start(section) + y / CELL_HEIGHT * COLUMNS + x / CELL_WIDTH;
    if (position < skin_section_start(section + 1))
    {
        choose_skin(SkinOrder[position]);
    }
}

static void legacy_list(void)
{
    for (uint8_t position = skin_section_start(section); position < skin_section_start(section + 1); position++)
    {
        create_cell(position);
    }
    if (skin_section_of(selected) == section)
    {
        lv_obj_set_style_border_width(cells[SkinOrder[selected]], 2, LV_PART_MAIN);
    }
    next_position = skin_section_start(section);
    loader = lv_timer_create(load_next, LOAD_PERIOD_MS, NULL);
}

static void show_section(uint8_t shown);

// Warm the adjacent rows outside the draw callback, at most one per tick.
static void prefetch(lv_timer_t* timer)
{
    if (row_failed)
    {
        release_rows();
        show_section(section);
        return;
    }
    int top = lv_obj_get_scroll_y(list);
    int above = first_row + top / CELL_HEIGHT - 1;
    int below = first_row + (top + lv_obj_get_height(list) - 1) / CELL_HEIGHT + 1;
    uint32_t before = row_reads;
    read_row(below);
    if (before == row_reads)
    {
        read_row(above);
    }
}

static void open_rows(void)
{
    row_failed = false;
    first_row = skin_section_first_row(section);
    last_row = skin_section_first_row(section + 1) - 1;
    // The largest section currently fits in the eight row cache. Fill it
    // before LVGL paints the first frame, including rows below the fold.
    for (int n = first_row; n <= last_row && n < first_row + CACHE_ROWS; n++)
        read_row(n);
    skin_image_close(&thumbnail);
    lv_obj_t* content = display_create_box(list, 0, 0, ROW_WIDTH, (last_row - first_row + 1) * CELL_HEIGHT);
    lv_obj_add_flag(content, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(content, cover_rows, LV_EVENT_COVER_CHECK, NULL);
    lv_obj_add_event_cb(content, draw_rows, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(content, picture_pressed, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(content, row_clicked, LV_EVENT_CLICKED, NULL);
    loader = lv_timer_create(prefetch, 16, NULL);
}

// starts at the current picture, or at the top if it is in another section
static void show_section(uint8_t shown)
{
    int bottom = 0;

    if (loader != NULL)
    {
        lv_timer_del(loader);
        loader = NULL;
    }
    lv_obj_clean(list);
    section = shown;
    if (partition != NULL)
    {
        open_rows();
    }
    else
    {
        legacy_list();
    }
    // One pixel more than the screen shows. Without anything to scroll, a swipe would choose a picture
    lv_obj_update_layout(list);
    display_create_box(list, 0, lv_obj_get_height(list), 1, 1);
    lv_obj_update_layout(list);
    if (skin_section_of(selected) == section)
    {
        bottom = ((selected - skin_section_start(section)) / COLUMNS + 1) * CELL_HEIGHT;
    }
    lv_obj_scroll_to_y(list, LV_MAX(0, bottom - lv_obj_get_height(list)), LV_ANIM_OFF);
}

static uint8_t get_position(uint8_t skin)
{
    for (uint8_t position = 0; position < SkinOrderCount; position++)
    {
        if (SkinOrder[position] == skin)
        {
            return position;
        }
    }
    return 0;
}

#ifdef HAS_WS349_UI
static void strip_load(lv_timer_t* timer)
{
    int start = skin_section_start(section);
    int end = skin_section_start(section + 1);
    while (load_index < 3)
    {
        // Load current, next, then previous page.
        static const int offsets[] = {0, 1, -1};
        int position = preview + offsets[load_index++];
        if (position < start || position >= end) continue;
        uint8_t skin = SkinOrder[position];
        lv_img_dsc_t* image = &images[skin];
        bool cached = image->data != NULL;
        if (!cached)
        {
            lv_img_header_t header;
            const uint8_t* pixels = skin_image_open(&thumbnail, skin, &header);
            if (!pixels) pixels = skin_image_open(&thumbnail, skin_get_older(skin), &header);
            if (pixels)
            {
                // The shared 800x480 framebuffer is compressed differently on each axis.
                int h = 101;
                image->header.cf = LV_IMG_CF_TRUE_COLOR;
                image->header.w = strip_x(h * header.w / header.h);
                image->header.h = strip_y(h);
                image->data_size = image->header.w * image->header.h * sizeof(lv_color_t);
                image->data = (const uint8_t*)shrink(pixels, &header, &image->header);
            }
        }
        if (position == preview)
        {
            lv_obj_t* tile = grid;
            if (image->data)
            {
                lv_obj_clear_state(apply_key, LV_STATE_DISABLED);
                lv_obj_t* picture = lv_img_create(tile);
                lv_img_set_src(picture, image);
                lv_obj_center(picture);
            }
            else
                lv_obj_center(display_create_label(tile, "?", COLOR_MUTED));
            if (position == selected)
            {
                lv_obj_t* check = display_create_label(tile, LV_SYMBOL_OK, COLOR_ACCENT);
                lv_obj_set_style_text_font(check, &strip_small, 0);
                lv_obj_align(check, LV_ALIGN_TOP_RIGHT, -6, 0);
            }
        }
        if (!cached) return; // decompress at most one new image per tick
    }
    lv_timer_del(timer);
    loader = NULL;
    skin_image_close(&thumbnail);
}

static void strip_page(int position)
{
    int start = skin_section_start(section);
    int end = skin_section_start(section + 1);
    if (position < start || position >= end) return;
    preview = position;
    if (loader) lv_timer_del(loader);
    lv_obj_clean(grid);
    lv_obj_set_style_border_width(grid, position == selected ? 3 : 0, 0);
    lv_obj_add_state(apply_key, LV_STATE_DISABLED);
    lv_label_set_text_fmt(counter, "%d / %d", position - start + 1, end - start);
    if (position == start) lv_obj_add_state(previous_key, LV_STATE_DISABLED);
    else lv_obj_clear_state(previous_key, LV_STATE_DISABLED);
    if (position == end - 1) lv_obj_add_state(next_key, LV_STATE_DISABLED);
    else lv_obj_clear_state(next_key, LV_STATE_DISABLED);

    for (int pos = 0; pos < (int)SkinOrderCount; pos++)
    {
        lv_img_dsc_t* image = &images[SkinOrder[pos]];
        if (!image->data || (pos >= start && pos < end && abs(pos - preview) <= 1)) continue;
        lv_img_cache_invalidate_src(image);
        heap_caps_free((void*)image->data);
        image->data = NULL;
    }
    load_index = 0;
    loader = lv_timer_create(strip_load, LOAD_PERIOD_MS, NULL);
    lv_timer_ready(loader);
}

static void strip_released(lv_event_t* e)
{
    if (swipe_step) strip_page(preview + swipe_step);
}

// Move on the first down edge only. Releases, clicks and autorepeat never step.
static void strip_step(lv_event_t* e)
{
    lv_obj_t* arrow = lv_event_get_target(e);
    if (latched_arrow == arrow) return;
    latched_arrow = arrow;
    last_step = lv_tick_get();
    idle_samples = 0;
    strip_page(preview + (arrow == next_key ? 1 : -1));
}

static lv_obj_t* strip_arrow(int x, const char* symbol)
{
    lv_obj_t* arrow = ws349_key(overlay, x, 55, 50, 111, symbol, strip_step);
    lv_obj_remove_event_cb(arrow, strip_step);
    lv_obj_add_event_cb(arrow, strip_step, LV_EVENT_PRESSED, NULL);
    lv_obj_add_flag(arrow, LV_OBJ_FLAG_PRESS_LOCK | DISPLAY_TRACKED_TARGET);
    return arrow;
}

static void strip_apply(lv_event_t* e)
{
    if (images[SkinOrder[preview]].data) choose_skin(SkinOrder[preview]);
}

static void strip_show(uint8_t tab)
{
    section = tab;
    for (int i = 0; i < SKIN_SECTIONS; i++)
    {
        lv_obj_t* button = strip_tabs[i];
        lv_obj_set_style_bg_color(button, lv_color_hex(i == tab ? 0x153C30 : 0x272D31), 0);
        lv_obj_set_style_border_width(button, i == tab ? 2 : 0, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(button, 0), lv_color_hex(i == tab ? COLOR_ACCENT : COLOR_TEXT), 0);
    }
    int start = skin_section_start(tab);
    strip_page(skin_section_of(selected) == tab ? selected : start);
}

static void strip_tab_clicked(lv_event_t* e)
{
    strip_show((uintptr_t)lv_obj_get_user_data(lv_event_get_target(e)));
}

static void strip_auto(lv_event_t* e)
{
    choose_skin(SKIN_AUTOMATIC);
}

static void strip_open(void)
{
    static const int widths[SKIN_SECTIONS] = {68, 78, 104, 113, 75};
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_hex(0x0D1012), 0);
    int x = 6;
    for (int i = 0; i < SKIN_SECTIONS; i++)
    {
        lv_obj_t* button = ws349_key(overlay, x, 6, widths[i], 44, "", strip_tab_clicked);
        lv_label_set_text_static(lv_obj_get_child(button, 0), SkinTabNames[i]);
        lv_obj_set_user_data(button, (void*)(uintptr_t)i);
        lv_obj_set_style_border_color(button, lv_color_hex(COLOR_ACCENT), 0);
        strip_tabs[i] = button;
        x += widths[i] + 5;
    }
    counter = display_create_label(overlay, "", COLOR_SOFT);
    lv_obj_set_style_text_font(counter, &strip_small, 0);
    lv_obj_set_width(counter, strip_x(90));
    lv_obj_set_style_text_align(counter, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(counter, strip_x(x), strip_y(17));
    ws349_key(overlay, x + 95, 6, 70, 44, "Close", close_clicked);

    latched_arrow = NULL;
    previous_key = strip_arrow(6, LV_SYMBOL_LEFT);
    next_key = strip_arrow(454, LV_SYMBOL_RIGHT);
    apply_key = ws349_key(overlay, 509, 55, 125, 53, ui_language_is_english() ? "Apply" : "적용", strip_apply);
    lv_obj_set_style_bg_color(apply_key, lv_color_hex(0x65E9A1), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(apply_key, 0), lv_color_hex(COLOR_ON_LIGHT), 0);
    ws349_key(overlay, 509, 113, 125, 53, "By name", strip_auto);

    grid = display_create_box(overlay, strip_x(61), strip_y(55), strip_x(388), strip_y(111));
    lv_obj_add_flag(grid, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_clear_flag(grid, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(grid, strip_released, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_bg_color(grid, lv_color_hex(COLOR_PANEL), 0);
    lv_obj_set_style_bg_opa(grid, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(grid, 9, 0);
    lv_obj_set_style_border_color(grid, lv_color_hex(COLOR_ACCENT), 0);
    strip_show(skin_section_of(selected));
}
#endif

void display_skin_list_open(void)
{
    if (warmup)
    {
        lv_timer_del(warmup);
        warmup = NULL;
        skin_image_close(&thumbnail);
    }
    if (overlay != NULL)
    {
        return;
    }
    opened_at = lv_tick_get();
    first_ms = scroll_fps = 0;
    waiting_for_frame = true;
    // LVGL always repaints the active screen behind lv_layer_top(). Place
    // an opaque list on that screen so covered controls are skipped.
    bool on_screen = false;
#ifdef HAS_WS349_UI
    on_screen = ws349_active();  // The single preview uses individual skins instead of ROW1.
#endif
    overlay = display_create_overlay((on_screen || prepare_cache()) ? lv_scr_act() : lv_layer_top());
    lv_obj_set_style_bg_opa(overlay, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_pos(overlay, 0, 0);
    previous_monitor = lv_obj_get_disp(overlay)->driver->monitor_cb;
    lv_obj_get_disp(overlay)->driver->monitor_cb = frame_ready;
    lv_obj_add_event_cb(overlay, show_stats, LV_EVENT_LONG_PRESSED, NULL);
    lv_obj_add_event_cb(overlay, list_deleted, LV_EVENT_DELETE, NULL);
    selected = get_position(skin_get_merged(control_get_current_skin()));
    opened_preset = control_get_current_preset_index();
#ifdef HAS_WS349_UI
    if (ws349_active())
    {
        strip_open();
        return;
    }
#endif
    display_create_header(overlay, "Picture", close_clicked);

    lv_obj_t* automatic = display_create_header_button(overlay, "", "By name", HEADER_CLOSE_WIDTH, AUTOMATIC_WIDTH, skin_clicked);
    lv_obj_remove_event_cb(automatic, skin_clicked);
    lv_obj_add_event_cb(automatic, skin_clicked, LV_EVENT_CLICKED, (void*)(uintptr_t)SKIN_AUTOMATIC);

    display_skin_tabs_create(overlay, HEADER_HEIGHT, skin_section_of(selected), show_section);

    const lv_coord_t top = HEADER_HEIGHT + SKIN_TABS_HEIGHT + 1;
    list = display_create_box(overlay, SCREEN_MARGIN, top, LV_HOR_RES - 2 * SCREEN_MARGIN, LV_VER_RES - top);
    grid = list;
    lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    row_reads = 0;
    show_section(skin_section_of(selected));
    lv_obj_add_event_cb(list, track_scroll, LV_EVENT_SCROLL_BEGIN, NULL);
    lv_obj_add_event_cb(list, track_scroll, LV_EVENT_SCROLL_END, NULL);
}

// Warm the initially selected section in the background, one row per tick.
// Opening the picker takes ownership of the same cache and cancels this job.
static void warm_section(lv_timer_t* timer)
{
    if (warm_index == 0 && prepare_cache())
    {
        section = skin_section_of(get_position(skin_get_merged(control_get_current_skin())));
        first_row = skin_section_first_row(section);
        last_row = skin_section_first_row(section + 1) - 1;
    }
    if (partition && !row_failed && warm_index < CACHE_ROWS && first_row + warm_index <= last_row)
    {
        read_row(first_row + warm_index++);
        return;
    }
    skin_image_close(&thumbnail);
    lv_timer_del(timer);
    warmup = NULL;
}

bool display_skin_list_release(void)
{
    if (overlay || !partition)
    {
        return false;
    }
    if (warmup)
    {
        lv_timer_del(warmup);
        warmup = NULL;
        skin_image_close(&thumbnail);
    }
    release_rows();
    return true;
}

void display_skin_list_warm(void)
{
    if (!warmup && !overlay && !partition)
    {
        warm_index = 0;
        warmup = lv_timer_create(warm_section, 100, NULL);
    }
}
