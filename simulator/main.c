/*
 Desktop simulator for the 800x480 UI.
   simulator.exe              interactive window
   simulator --board WS35B or --board JC3248W535   Linux 480x320 preview
   simulator --board WS349    Linux 640x172 preview
   simulator --test-compact DIR   test the numeric knob readout
   simulator.exe --manual DIR pictures for the manual
   simulator.exe --test DIR   clicks through the UI, saves screenshots, exit code 0 on success
   simulator.exe --personas N people with different habits, N is the start of the random numbers
   All take --english at the end
*/
#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#endif
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl.h"
#include "ui.h"
#include "display_menu.h"
#include "display_main.h"
#include "display_knob_zoom.h"
#include "display_widgets.h"
#include "fake_controller.h"
#include "sim_screen.h"
#include "sim_tick.h"
#include "tests.h"
#include "ui_language.h"

#define PERSONA_ACTIONS 2000

lv_color_t sim_framebuffer[WIDTH * HEIGHT];
static lv_color_t draw_buffer[WIDTH * HEIGHT];
lv_point_t sim_pointer;
bool sim_is_pressed;
uint32_t sim_test_time;
static bool is_test;
bool sim_compact;
bool sim_ws349;
#ifdef _WIN32
static HWND window;
tBitmapInfo565 sim_bitmap_info = {
    .header = {sizeof(BITMAPINFOHEADER), WIDTH, -HEIGHT, 1, 16, BI_BITFIELDS, sizeof(sim_framebuffer)},
    .masks = {0xF800, 0x07E0, 0x001F}
};
#else
static bool dirty = true;

SDL_Surface* sim_surface(void)
{
    return SDL_CreateRGBSurfaceWithFormatFrom(sim_framebuffer, WIDTH, HEIGHT, 16,
        WIDTH * sizeof(lv_color_t), SDL_PIXELFORMAT_RGB565);
}
#endif

// tests run on virtual time, so the results don't depend on the speed of the PC
uint32_t sim_tick_ms(void)
{
#ifdef _WIN32
    return is_test ? sim_test_time : GetTickCount();
#else
    return is_test ? sim_test_time : SDL_GetTicks();
#endif
}

static void flush(lv_disp_drv_t* driver, const lv_area_t* area, lv_color_t* colors)
{
    if (driver->direct_mode)
    {
        area = driver->draw_ctx->clip_area;
        colors += area->y1 * WIDTH + area->x1;
    }
    int width = lv_area_get_width(area);
    int stride = driver->direct_mode ? WIDTH : width;
    for (int y = area->y1; y <= area->y2; y++)
    {
        memcpy(&sim_framebuffer[y * WIDTH + area->x1], colors + (y - area->y1) * stride, width * sizeof(lv_color_t));
    }
#ifdef _WIN32
    if (window != NULL)
    {
        InvalidateRect(window, NULL, FALSE);
    }
#else
    dirty = true;
#endif
    lv_disp_flush_ready(driver);
}

static void read_pointer(lv_indev_drv_t* driver, lv_indev_data_t* data)
{
    data->point = sim_pointer;
    data->state = sim_is_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (sim_compact)
        display_main_filter_touch(data);
}

static void init_ui(void)
{
    static lv_disp_draw_buf_t buffer;
    static lv_disp_drv_t display;
    static lv_indev_drv_t input;

    lv_init();
    // Match WS43B's 12-line draw buffer when checking partial refreshes.
    int lines = getenv("TLX_WS43B_BUFFER") ? 12 : HEIGHT;
    lv_disp_draw_buf_init(&buffer, draw_buffer, NULL, WIDTH * lines);
    lv_disp_drv_init(&display);
    display.hor_res = WIDTH;
    display.ver_res = HEIGHT;
    display.draw_buf = &buffer;
    display.direct_mode = sim_compact && lines == HEIGHT;
    display.flush_cb = flush;
    lv_disp_drv_register(&display);

    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.read_cb = read_pointer;
    lv_indev_drv_register(&input);
    // Match the panel polling interval when testing brief gaps in contact.
    if (sim_compact) lv_timer_set_period(input.read_timer, 10);

    ui_init();
    display_menu_init();
    fake_controller_init();
}

#ifdef _WIN32
static LRESULT CALLBACK window_proc(HWND handle, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
        case WM_LBUTTONDOWN:
            SetCapture(handle);
            sim_is_pressed = true;
            // fallthrough
        case WM_MOUSEMOVE:
            sim_pointer.x = (lv_coord_t)LV_CLAMP(0, GET_X_LPARAM(lparam), WIDTH - 1);
            sim_pointer.y = (lv_coord_t)LV_CLAMP(0, GET_Y_LPARAM(lparam), HEIGHT - 1);
            return 0;

        case WM_LBUTTONUP:
            sim_is_pressed = false;
            ReleaseCapture();
            return 0;

        case WM_PAINT:
        {
            PAINTSTRUCT paint;
            HDC dc = BeginPaint(handle, &paint);
            SetDIBitsToDevice(dc, 0, 0, WIDTH, HEIGHT, 0, 0, 0, HEIGHT, sim_framebuffer, (BITMAPINFO*)&sim_bitmap_info, DIB_RGB_COLORS);
            EndPaint(handle, &paint);
            return 0;
        }

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(handle, message, wparam, lparam);
}

static int run_window(void)
{
    WNDCLASSA window_class = {.lpfnWndProc = window_proc, .lpszClassName = "TonexSim", .hCursor = LoadCursor(NULL, IDC_ARROW)};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT size = {0, 0, WIDTH, HEIGHT};
    MSG message;

    RegisterClassA(&window_class);
    AdjustWindowRect(&size, style, FALSE);
    window = CreateWindowA("TonexSim", "Tonex Controller 4.3B Simulator", style, CW_USEDEFAULT, CW_USEDEFAULT,
        size.right - size.left, size.bottom - size.top, NULL, NULL, NULL, NULL);
    if (window == NULL)
    {
        return 1;
    }
    ShowWindow(window, SW_SHOW);

    while (true)
    {
        while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                return 0;
            }
            DispatchMessage(&message);
        }
        lv_timer_handler();
        Sleep(STEP_MS);
    }
}

#else
typedef struct
{
    const char* name;
    const char* title;
    int width, height;
} Preview;

static const Preview previews[] = {
    {"WS43B", "Tonex Controller 4.3B Simulator", WIDTH, HEIGHT},
    {"JC3248W535", "Tone Launcher X1 - JC3248W535 (480x320)", 480, 320},
    {"WS35B", "Tone Launcher X1 - Waveshare 3.5B (480x320)", 480, 320},
    {"WS349", "Tone Launcher X1 - Waveshare 3.49 (640x172)", 640, 172},
};

static const Preview* find_preview(const char* name)
{
    if (strcmp(name, "JC3248W") == 0)
        name = "JC3248W535";
    for (size_t i = 0; i < sizeof(previews) / sizeof(previews[0]); i++)
    {
        if (strcmp(name, previews[i].name) == 0)
            return &previews[i];
    }
    return NULL;
}

static int run_window(const Preview* preview)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    const int width = preview->width;
    const int height = preview->height;
    SDL_Window* window = SDL_CreateWindow(preview->title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        width, height, 0);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1, 0) : NULL;
    SDL_Texture* frame = renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565,
        SDL_TEXTUREACCESS_STREAMING, WIDTH, HEIGHT) : NULL;
    int result = 1;
    if (sim_compact && frame)
    {
        SDL_SetTextureScaleMode(frame, SDL_ScaleModeLinear);
    }

    while (frame)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_QUIT)
            {
                result = 0;
                goto done;
            }
            if (event.type == SDL_WINDOWEVENT)
            {
                dirty = true;
            }
        }
        int x, y;
        sim_is_pressed = (SDL_GetMouseState(&x, &y) & SDL_BUTTON_LMASK) != 0;
        // Map the center of each preview pixel back into the LVGL framebuffer.
        sim_pointer.x = (2 * LV_CLAMP(0, x, width - 1) + 1) * WIDTH / (2 * width);
        sim_pointer.y = (2 * LV_CLAMP(0, y, height - 1) + 1) * HEIGHT / (2 * height);
        lv_timer_handler();
        if (dirty)
        {
            if (SDL_UpdateTexture(frame, NULL, sim_framebuffer, WIDTH * sizeof(lv_color_t)) ||
                SDL_RenderCopy(renderer, frame, NULL, NULL))
            {
                break;
            }
            SDL_RenderPresent(renderer);
            dirty = false;
        }
        SDL_Delay(STEP_MS);
    }
done:
    if (result)
    {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
    }
    SDL_DestroyTexture(frame);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
#endif

int main(int argc, char** argv)
{
    bool compact_test = argc >= 3 && strcmp(argv[1], "--test-compact") == 0;
    bool strip_test = argc >= 3 && strcmp(argv[1], "--test-ws349") == 0;
    sim_ws349 = strip_test;
    sim_compact = compact_test || strip_test;
#ifndef _WIN32
    const Preview* preview = &previews[0];
    if (argc > 1 && strcmp(argv[1], "--board") == 0)
    {
        preview = argc == 3 ? find_preview(argv[2]) : NULL;
        if (preview == NULL)
        {
            fprintf(stderr, "Usage: %s --board WS43B|WS35B|JC3248W535|WS349\n", argv[0]);
            return 2;
        }
        sim_ws349 = strcmp(preview->name, "WS349") == 0;
        sim_compact = preview->width != WIDTH || preview->height != HEIGHT;
    }
#endif
    bool is_english = (argc == 4) && (strcmp(argv[3], "--english") == 0);
    bool is_manual = (argc >= 3) && (strcmp(argv[1], "--manual") == 0);
    bool is_personas = (argc >= 3) && (strcmp(argv[1], "--personas") == 0);
    is_test = strip_test || compact_test || is_personas || is_manual || ((argc >= 3) && (strcmp(argv[1], "--test") == 0));
    setvbuf(stdout, NULL, _IONBF, 0);
    if (is_test)
    {
        // the window asks for it, as the board does at its first start
        ui_language_save(is_english ? LANGUAGE_ENGLISH : LANGUAGE_KOREAN);
    }
    // their clock starts again at 0, as on a board that is on for 49 days
    sim_test_time = is_personas ? UINT32_MAX - 300000 : 0;
    if (sim_compact)
    {
        display_knob_zoom_use_numeric();
        display_use_compact_buttons();
    }
    init_ui();
    if (strip_test) return test_ws349(argv[2]) ? 1 : 0;
    if (is_personas)
    {
        return test_personas((uint32_t)atoi(argv[2]), PERSONA_ACTIONS) ? 1 : 0;
    }
    if (is_manual)
    {
        return take_manual_shots(argv[2]);
    }
    if (is_test)
    {
        return run_tests(argv[2]);
    }
#ifdef _WIN32
    return run_window();
#else
    return run_window(preview);
#endif
}
