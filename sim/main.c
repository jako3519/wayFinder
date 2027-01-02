#include "board_sim.h"

#include "bike_app.h"
#include "bike_map.h"
#include "bike_ui.h"

#include "lvgl.h"
#include "drivers/sdl/lv_sdl_window.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_syswm.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <dlfcn.h>
#endif

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/* Waveshare 2.8" ST7789 active area. */
#define BIKE_PANEL_W_MM 43.2
#define BIKE_PANEL_H_MM 57.6

#if LV_USE_LODEPNG
#include "libs/lodepng/lv_lodepng.h"
#endif

extern void bike_sim_board_start(void);

static void usage(const char *argv0)
{
    printf("Usage: %s [--gpx PATH] [--speed FACTOR] [--tiles DIR] [--rides DIR]\n"
           "          [--tcp-port PORT] [--seek SEC] [--scale N] [--real-size] [--scene NAME]\n"
           "          [--road-names alle|faa|ingen] [--lang da|en]\n"
           "          [--headless] [--screenshot-dir DIR] [--frames N]\n",
           argv0);
}

static void enable_dpi_awareness(void)
{
#ifdef _WIN32
    /* Per-monitor V2 keeps the window in physical pixels, so Windows does not bitmap-scale it. */
    HMODULE user32 = LoadLibraryA("user32.dll");
    if (user32 != NULL) {
        typedef BOOL(WINAPI * set_ctx_fn)(HANDLE);
        set_ctx_fn set_ctx = (set_ctx_fn)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (set_ctx != NULL && set_ctx((HANDLE)(intptr_t)-4)) {
            return;
        }
    }
    HMODULE shcore = LoadLibraryA("shcore.dll");
    if (shcore != NULL) {
        typedef HRESULT(WINAPI * set_aware_fn)(int);
        set_aware_fn set_aware = (set_aware_fn)GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (set_aware != NULL && SUCCEEDED(set_aware(2))) {
            return;
        }
    }
    SetProcessDPIAware();
#endif
}

#ifdef _WIN32
static bool windows_raw_dpi(SDL_Window *window, float *hdpi, float *vdpi)
{
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (window == NULL || !SDL_GetWindowWMInfo(window, &info)) {
        return false;
    }
    HMODULE shcore = LoadLibraryA("shcore.dll");
    if (shcore == NULL) {
        return false;
    }
    typedef HRESULT(WINAPI * get_dpi_fn)(HMONITOR, int, UINT *, UINT *);
    get_dpi_fn get_dpi = (get_dpi_fn)GetProcAddress(shcore, "GetDpiForMonitor");
    if (get_dpi == NULL) {
        return false;
    }
    HMONITOR mon = MonitorFromWindow(info.info.win.window, MONITOR_DEFAULTTONEAREST);
    UINT x = 0;
    UINT y = 0;
    /* MDT_RAW_DPI is the panel DPI from EDID / physical size, before Windows scaling. */
    if (mon == NULL || FAILED(get_dpi(mon, 2, &x, &y)) || x < 40 || y < 40) {
        return false;
    }
    *hdpi = (float)x;
    *vdpi = (float)y;
    return true;
}

static float windows_scale_fallback_dpi(void)
{
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 != NULL) {
        typedef UINT(WINAPI * get_dpi_fn)(void);
        get_dpi_fn get_dpi = (get_dpi_fn)GetProcAddress(user32, "GetDpiForSystem");
        if (get_dpi != NULL) {
            UINT dpi = get_dpi();
            if (dpi >= 48) {
                return (float)dpi;
            }
        }
    }
    return 96.0f;
}
#endif

#ifndef _WIN32
static bool x11_physical_dpi(float *hdpi, float *vdpi);
#endif

static SDL_Window *sdl_window_of(lv_display_t *disp)
{
    SDL_Renderer *renderer = (SDL_Renderer *)lv_sdl_window_get_renderer(disp);
    if (renderer == NULL) {
        return NULL;
    }
    return SDL_RenderGetWindow(renderer);
}

static void read_display_dpi(lv_display_t *disp, float *hdpi, float *vdpi, const char **source)
{
    *hdpi = 96.0f;
    *vdpi = 96.0f;
    *source = "96 dpi fallback";
    SDL_Window *window = sdl_window_of(disp);
#ifdef _WIN32
    if (windows_raw_dpi(window, hdpi, vdpi)) {
        *source = "GetDpiForMonitor MDT_RAW_DPI";
        return;
    }
#endif
    int index = 0;
    if (window != NULL) {
        int found = SDL_GetWindowDisplayIndex(window);
        if (found >= 0) {
            index = found;
        }
    }
    float ddpi = 0.0f;
    float hd = 0.0f;
    float vd = 0.0f;
#ifndef _WIN32
    /* Physical millimetres beat SDL's frequent 96 dpi guess, so the panel stays life-size. */
    if (x11_physical_dpi(hdpi, vdpi)) {
        *source = "X11 physical size";
        return;
    }
#endif
    if (SDL_GetDisplayDPI(index, &ddpi, &hd, &vd) == 0 && hd > 40.0f && vd > 40.0f) {
        *hdpi = hd;
        *vdpi = vd;
        *source = "SDL display DPI";
        return;
    }
#ifdef _WIN32
    float scaled = windows_scale_fallback_dpi();
    *hdpi = scaled;
    *vdpi = scaled;
    *source = "96 dpi * Windows scale";
#else
    (void)ddpi;
#endif
}

#ifndef _WIN32
static bool x11_physical_dpi(float *hdpi, float *vdpi)
{
    void *lib = dlopen("libX11.so.6", RTLD_NOW);
    if (lib == NULL) {
        return false;
    }
    typedef void *(*open_fn)(const char *);
    typedef int (*close_fn)(void *);
    typedef int (*int_fn)(void *);
    typedef int (*screen_dim_fn)(void *, int);
    open_fn open_display = (open_fn)dlsym(lib, "XOpenDisplay");
    close_fn close_display = (close_fn)dlsym(lib, "XCloseDisplay");
    int_fn default_screen = (int_fn)dlsym(lib, "XDefaultScreen");
    screen_dim_fn width_px = (screen_dim_fn)dlsym(lib, "XDisplayWidth");
    screen_dim_fn height_px = (screen_dim_fn)dlsym(lib, "XDisplayHeight");
    screen_dim_fn width_mm = (screen_dim_fn)dlsym(lib, "XDisplayWidthMM");
    screen_dim_fn height_mm = (screen_dim_fn)dlsym(lib, "XDisplayHeightMM");
    bool ok = false;
    if (open_display && close_display && default_screen && width_px && height_px && width_mm && height_mm) {
        void *dpy = open_display(NULL);
        if (dpy != NULL) {
            int screen = default_screen(dpy);
            int pw = width_px(dpy, screen);
            int ph = height_px(dpy, screen);
            int mw = width_mm(dpy, screen);
            int mh = height_mm(dpy, screen);
            close_display(dpy);
            if (pw > 0 && ph > 0 && mw > 0 && mh > 0) {
                float hd = (float)pw * 25.4f / (float)mw;
                float vd = (float)ph * 25.4f / (float)mh;
                if (hd > 40.0f && vd > 40.0f) {
                    *hdpi = hd;
                    *vdpi = vd;
                    ok = true;
                }
            }
        }
    }
    dlclose(lib);
    return ok;
}
#endif

/* Keep the LVGL framebuffer at the board's 240x320 even when the window is a fractional scale. */
static void lock_panel_window(lv_display_t *disp, int win_w, int win_h)
{
    SDL_Window *window = sdl_window_of(disp);
    if (window != NULL) {
        SDL_SetWindowResizable(window, SDL_FALSE);
        SDL_SetWindowSize(window, win_w, win_h);
    }
    for (int i = 0; i < 6; i++) {
        lv_timer_handler();
    }
    if (lv_display_get_horizontal_resolution(disp) != 240 || lv_display_get_vertical_resolution(disp) != 320) {
        lv_display_set_resolution(disp, 240, 320);
    }
    if (window != NULL) {
        SDL_SetWindowSize(window, win_w, win_h);
    }
    for (int i = 0; i < 4; i++) {
        lv_timer_handler();
    }
    if (lv_display_get_horizontal_resolution(disp) != 240 || lv_display_get_vertical_resolution(disp) != 320) {
        lv_display_set_resolution(disp, 240, 320);
    }
}

static void enforce_panel_resolution(lv_display_t *disp, int win_w, int win_h)
{
    if (win_w <= 0 || win_h <= 0) {
        return;
    }
    if (lv_display_get_horizontal_resolution(disp) != 240 || lv_display_get_vertical_resolution(disp) != 320) {
        lv_display_set_resolution(disp, 240, 320);
    }
    SDL_Window *window = sdl_window_of(disp);
    if (window != NULL) {
        int cur_w = 0;
        int cur_h = 0;
        SDL_GetWindowSize(window, &cur_w, &cur_h);
        if (cur_w != win_w || cur_h != win_h) {
            SDL_SetWindowSize(window, win_w, win_h);
        }
    }
}

static bool save_ppm_from_screen(const char *path)
{
    lv_draw_buf_t *snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB888);
    if (snap == NULL) {
        return false;
    }
    /* Battery prompts and other overlays live on the top layer, which a screen snapshot skips. */
    lv_draw_buf_t *top = lv_snapshot_take(lv_layer_top(), LV_COLOR_FORMAT_ARGB8888);
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        lv_draw_buf_destroy(snap);
        if (top != NULL) {
            lv_draw_buf_destroy(top);
        }
        return false;
    }
    int w = snap->header.w;
    int h = snap->header.h;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++) {
        uint8_t *row = (uint8_t *)snap->data + y * snap->header.stride;
        uint8_t *over = NULL;
        if (top != NULL && y < (int)top->header.h) {
            over = (uint8_t *)top->data + y * top->header.stride;
        }
        /* LVGL RGB888 is stored blue, green, red. PPM wants red, green, blue. */
        for (int x = 0; x < w; x++) {
            uint8_t b = row[x * 3 + 0];
            uint8_t g = row[x * 3 + 1];
            uint8_t r = row[x * 3 + 2];
            if (over != NULL && x < (int)top->header.w) {
                uint8_t oa = over[x * 4 + 3];
                if (oa != 0) {
                    uint8_t ob = over[x * 4 + 0];
                    uint8_t og = over[x * 4 + 1];
                    uint8_t or = over[x * 4 + 2];
                    r = (uint8_t)((or * oa + r * (255 - oa)) / 255);
                    g = (uint8_t)((og * oa + g * (255 - oa)) / 255);
                    b = (uint8_t)((ob * oa + b * (255 - oa)) / 255);
                }
            }
            uint8_t rgb[3] = {r, g, b};
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    lv_draw_buf_destroy(snap);
    if (top != NULL) {
        lv_draw_buf_destroy(top);
    }
    return true;
}

int main(int argc, char **argv)
{
    const char *gpx = "data/aarhus.gpx";
    const char *tiles = "tiles";
    const char *rides = "rides";
    const char *shot_dir = NULL;
    double speed = 8.0;
    int tcp_port = 8765;
    bool headless = false;
    int frames = 0;
    double seek_s = -1.0;
    bool autoplay = false;
    int scale = 2;
    bool scale_set = false;
    bool real_size = false;
    const char *scene = NULL;
    const char *dump = NULL;
    const char *road_names = NULL;
    const char *lang = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--gpx") == 0 && i + 1 < argc) {
            gpx = argv[++i];
            autoplay = true;
        } else if (strcmp(argv[i], "--speed") == 0 && i + 1 < argc) {
            speed = atof(argv[++i]);
        } else if (strcmp(argv[i], "--tiles") == 0 && i + 1 < argc) {
            tiles = argv[++i];
        } else if (strcmp(argv[i], "--rides") == 0 && i + 1 < argc) {
            rides = argv[++i];
        } else if (strcmp(argv[i], "--tcp-port") == 0 && i + 1 < argc) {
            tcp_port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--headless") == 0) {
            headless = true;
        } else if (strcmp(argv[i], "--screenshot-dir") == 0 && i + 1 < argc) {
            shot_dir = argv[++i];
        } else if (strcmp(argv[i], "--seek") == 0 && i + 1 < argc) {
            seek_s = atof(argv[++i]);
        } else if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
            scale = atoi(argv[++i]);
            scale_set = true;
        } else if (strcmp(argv[i], "--real-size") == 0) {
            real_size = true;
        } else if (strcmp(argv[i], "--road-names") == 0 && i + 1 < argc) {
            road_names = argv[++i];
        } else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang = argv[++i];
        } else if (strcmp(argv[i], "--scene") == 0 && i + 1 < argc) {
            scene = argv[++i];
        } else if (strcmp(argv[i], "--dump") == 0 && i + 1 < argc) {
            dump = argv[++i];
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return 0;
        }
    }

    enable_dpi_awareness();
    SDL_SetMainReady();
    /* Linear filtering keeps 4 bpp Inter glyphs smooth when the window is scaled. */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
#ifdef _WIN32
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
    if (headless) {
        SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    }

    setvbuf(stdout, NULL, _IOLBF, 0);
    bike_sim_configure(gpx, tiles, rides, speed, tcp_port);
    bike_sim_set_autoplay(autoplay);

    lv_init();
#if LV_USE_LODEPNG
    lv_lodepng_init();
#endif
    lv_display_t *disp = lv_sdl_window_create(240, 320);
    lv_sdl_window_set_title(disp, "Wayfinder 240x320");
    lv_sdl_mouse_create();
    int panel_win_w = 0;
    int panel_win_h = 0;
    if (!headless) {
        float zoom = (float)scale;
        if (scale_set) {
            if (scale < 1) {
                scale = 1;
            }
            zoom = (float)scale;
            lv_sdl_window_set_zoom(disp, zoom);
            panel_win_w = 240 * scale;
            panel_win_h = 320 * scale;
            lock_panel_window(disp, panel_win_w, panel_win_h);
            printf("scale %d (manual) logical %dx%d\n", scale,
                   (int)lv_display_get_horizontal_resolution(disp),
                   (int)lv_display_get_vertical_resolution(disp));
        } else if (real_size) {
            float hdpi = 96.0f;
            float vdpi = 96.0f;
            const char *source = "96 dpi fallback";
            read_display_dpi(disp, &hdpi, &vdpi, &source);
            /* Size the window from the panel millimetres, then zoom the 240x320 framebuffer into it. */
            int win_w = (int)lround(BIKE_PANEL_W_MM / 25.4 * (double)hdpi);
            int win_h = (int)lround(BIKE_PANEL_H_MM / 25.4 * (double)vdpi);
            zoom = ((float)win_w / 240.0f + (float)win_h / 320.0f) * 0.5f;
            if (zoom < 0.35f) {
                zoom = 0.35f;
                win_w = (int)lroundf(240.0f * zoom);
                win_h = (int)lroundf(320.0f * zoom);
            }
            if (win_w < 1) {
                win_w = 1;
            }
            if (win_h < 1) {
                win_h = 1;
            }
            lv_sdl_window_set_zoom(disp, zoom);
            lock_panel_window(disp, win_w, win_h);
            SDL_Window *window = sdl_window_of(disp);
            if (window != NULL) {
                SDL_GetWindowSize(window, &win_w, &win_h);
            }
            panel_win_w = win_w;
            panel_win_h = win_h;
            double mm_w = (double)win_w / (double)hdpi * 25.4;
            double mm_h = (double)win_h / (double)vdpi * 25.4;
            printf("real-size scale %.3f dpi %.1fx%.1f (%s) window %dx%d logical %dx%d measured %.1fx%.1f mm (target %.1fx%.1f mm)\n",
                   zoom, hdpi, vdpi, source, win_w, win_h,
                   (int)lv_display_get_horizontal_resolution(disp),
                   (int)lv_display_get_vertical_resolution(disp),
                   mm_w, mm_h, BIKE_PANEL_W_MM, BIKE_PANEL_H_MM);
        } else {
            if (scale < 1) {
                scale = 1;
            }
            SDL_Rect bounds;
            if (SDL_GetDisplayUsableBounds(0, &bounds) == 0) {
                int fit = (bounds.h - 48) / 320;
                if (fit < 1) {
                    fit = 1;
                }
                if (scale > fit) {
                    scale = fit;
                }
            }
            zoom = (float)scale;
            lv_sdl_window_set_zoom(disp, zoom);
            panel_win_w = 240 * scale;
            panel_win_h = 320 * scale;
            lock_panel_window(disp, panel_win_w, panel_win_h);
        }
        (void)zoom;
    }

    bike_sim_board_start();
    if (seek_s >= 0.0) {
        bike_sim_seek_seconds(seek_s);
    } else if (shot_dir) {
        /* Land near the first turn so the banner shows a nearby maneuver. */
        bike_sim_seek_seconds(328.0);
    }

    static bike_app_t app;
    bike_app_init(&app);
    bike_ui_init(&app);
    if (lang != NULL) {
        bike_ui_set_language((strcmp(lang, "en") == 0 || strcmp(lang, "EN") == 0) ? 1 : 0, false);
    }
    if (scene) {
        bike_ui_show_scene(scene);
    }
    if (road_names != NULL) {
        if (strcmp(road_names, "alle") == 0 || strcmp(road_names, "Alle") == 0) {
            app.ui.road_names = 0;
        } else if (strcmp(road_names, "ingen") == 0 || strcmp(road_names, "Ingen") == 0) {
            app.ui.road_names = 2;
        } else {
            app.ui.road_names = 1;
        }
        bike_map_invalidate();
    }
    if (scene != NULL || dump != NULL) {
        bike_ui_set_demo_visible(false);
    }

    uint32_t start = lv_tick_get();
    int shot_stage = 0;
    static bool rec_down, pause_down, lap_down;
    while (!bike_sim_should_quit()) {
        enforce_panel_resolution(disp, panel_win_w, panel_win_h);
        bike_sim_poll_keys();
        const Uint8 *keys = SDL_GetKeyboardState(NULL);
        bool rec = keys[SDL_SCANCODE_R];
        bool pause = keys[SDL_SCANCODE_P];
        bool lap = keys[SDL_SCANCODE_L];
        if (rec && !rec_down) {
            bike_app_toggle_record(&app);
        }
        if (pause && !pause_down) {
            bike_app_toggle_pause(&app);
        }
        if (lap && !lap_down) {
            bike_app_lap(&app);
        }
        rec_down = rec;
        pause_down = pause;
        lap_down = lap;
        bike_app_tick(&app);
        bike_ui_refresh(&app);
        lv_timer_handler();
        enforce_panel_resolution(disp, panel_win_w, panel_win_h);

        if (shot_dir && shot_stage == 0 && lv_tick_get() - start > 1500) {
            char path[256];
            bike_ui_show_scene("kort");
            bike_ui_refresh(&app);
            lv_timer_handler();
            snprintf(path, sizeof(path), "%s/ride.ppm", shot_dir);
            save_ppm_from_screen(path);
            shot_stage = 1;
        } else if (shot_dir && shot_stage == 1 && lv_tick_get() - start > 1800) {
            char path[256];
            bike_ui_show_scene("tur");
            bike_ui_refresh(&app);
            lv_timer_handler();
            snprintf(path, sizeof(path), "%s/menu.ppm", shot_dir);
            save_ppm_from_screen(path);
            shot_stage = 2;
        } else if (shot_dir && shot_stage == 2 && lv_tick_get() - start > 2200) {
            char path[256];
            bike_ui_show_scene("nav");
            bike_ui_refresh(&app);
            lv_timer_handler();
            snprintf(path, sizeof(path), "%s/nav.ppm", shot_dir);
            save_ppm_from_screen(path);
            shot_stage = 3;
        } else if (shot_dir && shot_stage == 3 && lv_tick_get() - start > 2600) {
            char path[256];
            bike_ui_show_scene("sensors");
            bike_ui_refresh(&app);
            lv_timer_handler();
            snprintf(path, sizeof(path), "%s/sensors.ppm", shot_dir);
            save_ppm_from_screen(path);
            shot_stage = 4;
        } else if (shot_dir && shot_stage == 4 && lv_tick_get() - start > 3000) {
            char path[256];
            bike_ui_show_scene("menu");
            bike_ui_refresh(&app);
            lv_timer_handler();
            snprintf(path, sizeof(path), "%s/settings.ppm", shot_dir);
            save_ppm_from_screen(path);
            shot_stage = 5;
        } else if (shot_dir && shot_stage == 5 && lv_tick_get() - start > 3400) {
            char path[256];
            bike_ui_show_scene("fields");
            bike_ui_refresh(&app);
            lv_timer_handler();
            snprintf(path, sizeof(path), "%s/fields.ppm", shot_dir);
            save_ppm_from_screen(path);
            shot_stage = 6;
            if (headless) {
                break;
            }
        }

        if (dump && frames == 1) {
            bike_ui_refresh(&app);
            lv_timer_handler();
            save_ppm_from_screen(dump);
        }
        if (frames > 0 && (shot_dir == NULL || shot_stage >= 6)) {
            frames--;
            if (frames == 0) {
                break;
            }
        }
        lv_delay_ms(bike_ui_refresh_ms());
    }
    return 0;
}
