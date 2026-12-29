/*
 Desktop simulator for the 800x480 UI.
   simulator.exe              interactive window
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
    int width = lv_area_get_width(area);
    for (int y = area->y1; y <= area->y2; y++, colors += width)
    {
        memcpy(&sim_framebuffer[y * WIDTH + area->x1], colors, width * sizeof(lv_color_t));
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
}

static void init_ui(void)
{
    static lv_disp_draw_buf_t buffer;
    static lv_disp_drv_t display;
    static lv_indev_drv_t input;

    lv_init();
    lv_disp_draw_buf_init(&buffer, draw_buffer, NULL, WIDTH * HEIGHT);
    lv_disp_drv_init(&display);
    display.hor_res = WIDTH;
    display.ver_res = HEIGHT;
    display.draw_buf = &buffer;
    display.flush_cb = flush;
    lv_disp_drv_register(&display);

    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.read_cb = read_pointer;
    lv_indev_drv_register(&input);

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
static int run_window(void)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("Tonex Controller 4.3B Simulator",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WIDTH, HEIGHT, 0);
    SDL_Surface* frame = sim_surface();
    SDL_Surface* screen = window ? SDL_GetWindowSurface(window) : NULL;
    int result = 1;

    while (screen && frame)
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
        sim_pointer.x = LV_CLAMP(0, x, WIDTH - 1);
        sim_pointer.y = LV_CLAMP(0, y, HEIGHT - 1);
        lv_timer_handler();
        if (dirty)
        {
            if (SDL_BlitSurface(frame, NULL, screen, NULL) || SDL_UpdateWindowSurface(window))
            {
                break;
            }
            dirty = false;
        }
        SDL_Delay(STEP_MS);
    }
done:
    if (result)
    {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
    }
    SDL_FreeSurface(frame);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
#endif

int main(int argc, char** argv)
{
    bool is_english = (argc == 4) && (strcmp(argv[3], "--english") == 0);
    bool is_manual = (argc >= 3) && (strcmp(argv[1], "--manual") == 0);
    bool is_personas = (argc >= 3) && (strcmp(argv[1], "--personas") == 0);
    is_test = is_personas || is_manual || ((argc >= 3) && (strcmp(argv[1], "--test") == 0));
    setvbuf(stdout, NULL, _IONBF, 0);
    if (is_test)
    {
        // the window asks for it, as the board does at its first start
        ui_language_save(is_english ? LANGUAGE_ENGLISH : LANGUAGE_KOREAN);
    }
    // their clock starts again at 0, as on a board that is on for 49 days
    sim_test_time = is_personas ? UINT32_MAX - 300000 : 0;
    init_ui();
    if (is_personas)
    {
        return test_personas((uint32_t)atoi(argv[2]), PERSONA_ACTIONS) ? 1 : 0;
    }
    if (is_manual)
    {
        return take_manual_shots(argv[2]);
    }
    return is_test ? run_tests(argv[2]) : run_window();
}
