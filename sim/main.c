#include "board_sim.h"

#include "bike_app.h"
#include "bike_ui.h"

#include "lvgl.h"
#include "drivers/sdl/lv_sdl_window.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if LV_USE_LODEPNG
#include "libs/lodepng/lv_lodepng.h"
#endif

extern void bike_sim_board_start(void);

static void usage(const char *argv0)
{
    printf("Usage: %s [--gpx PATH] [--speed FACTOR] [--tiles DIR] [--rides DIR]\n"
           "          [--tcp-port PORT] [--seek SEC] [--scale N] [--headless] [--screenshot-dir DIR] [--frames N]\n",
           argv0);
}

static bool save_ppm_from_screen(const char *path)
{
    lv_draw_buf_t *snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB888);
    if (snap == NULL) {
        return false;
    }
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        lv_draw_buf_destroy(snap);
        return false;
    }
    int w = snap->header.w;
    int h = snap->header.h;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++) {
        uint8_t *row = (uint8_t *)snap->data + y * snap->header.stride;
        /* LVGL RGB888 is stored blue, green, red. PPM wants red, green, blue. */
        for (int x = 0; x < w; x++) {
            uint8_t rgb[3] = {row[x * 3 + 2], row[x * 3 + 1], row[x * 3 + 0]};
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    lv_draw_buf_destroy(snap);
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
    int scale = 3;
    bool scale_set = false;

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
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return 0;
        }
    }

    SDL_SetMainReady();
    /* Linear filtering keeps 4 bpp Inter glyphs smooth when the window is scaled. */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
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
    if (!headless) {
        if (scale < 1) {
            scale = 1;
        }
        if (!scale_set) {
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
        }
        lv_sdl_window_set_zoom(disp, (float)scale);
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

    uint32_t start = lv_tick_get();
    int shot_stage = 0;
    static bool rec_down, pause_down, lap_down;
    while (!bike_sim_should_quit()) {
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

        if (shot_dir && shot_stage == 0 && lv_tick_get() - start > 1500) {
            char path[256];
            snprintf(path, sizeof(path), "%s/ride.ppm", shot_dir);
            save_ppm_from_screen(path);
            bike_ui_set_ride_menu(true);
            shot_stage = 1;
        } else if (shot_dir && shot_stage == 1 && lv_tick_get() - start > 1800) {
            char path[256];
            snprintf(path, sizeof(path), "%s/menu.ppm", shot_dir);
            bike_ui_refresh(&app);
            lv_timer_handler();
            save_ppm_from_screen(path);
            bike_ui_set_ride_menu(false);
            app.screen = BIKE_SCREEN_NAV;
            shot_stage = 2;
        } else if (shot_dir && shot_stage == 2 && lv_tick_get() - start > 2400) {
            char path[256];
            snprintf(path, sizeof(path), "%s/nav.ppm", shot_dir);
            bike_ui_refresh(&app);
            lv_timer_handler();
            save_ppm_from_screen(path);
            app.screen = BIKE_SCREEN_SENSORS;
            shot_stage = 3;
        } else if (shot_dir && shot_stage == 3 && lv_tick_get() - start > 2800) {
            char path[256];
            snprintf(path, sizeof(path), "%s/sensors.ppm", shot_dir);
            bike_ui_refresh(&app);
            lv_timer_handler();
            save_ppm_from_screen(path);
            app.screen = BIKE_SCREEN_SETTINGS;
            shot_stage = 4;
        } else if (shot_dir && shot_stage == 4 && lv_tick_get() - start > 3200) {
            char path[256];
            snprintf(path, sizeof(path), "%s/settings.ppm", shot_dir);
            bike_ui_refresh(&app);
            lv_timer_handler();
            save_ppm_from_screen(path);
            bike_ui_set_fields_page(true);
            shot_stage = 5;
        } else if (shot_dir && shot_stage == 5 && lv_tick_get() - start > 3600) {
            char path[256];
            snprintf(path, sizeof(path), "%s/fields.ppm", shot_dir);
            bike_ui_refresh(&app);
            lv_timer_handler();
            save_ppm_from_screen(path);
            bike_ui_set_fields_page(false);
            shot_stage = 6;
            if (headless) {
                break;
            }
        }

        if (frames > 0 && (shot_dir == NULL || shot_stage >= 6)) {
            frames--;
            if (frames == 0) {
                break;
            }
        }
        lv_delay_ms(10);
    }
    return 0;
}
