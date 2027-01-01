#include "bike_ui.h"

#include "bike_board.h"
#include "bike_tiles.h"

#include "lvgl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if LV_USE_LODEPNG
#include "draw/lv_draw_buf.h"
#include "libs/lodepng/lodepng.h"
#endif

#define COL_BG lv_color_hex(0x000000)
#define COL_FG lv_color_hex(0xFFFFFF)
#define COL_ACC lv_color_hex(0xFFE600)
#define COL_MUTED lv_color_hex(0xB0B0B0)
#define COL_OK lv_color_hex(0x00E060)
#define COL_BAD lv_color_hex(0xFF4040)
#define COL_CARD lv_color_hex(0x141414)

static bike_app_t *g_app;
static lv_obj_t *scr_ride;
static lv_obj_t *scr_nav;
static lv_obj_t *scr_sens;
static lv_obj_t *scr_set;

static lv_obj_t *lbl_speed;
static lv_obj_t *lbl_dist;
static lv_obj_t *lbl_time;
static lv_obj_t *lbl_elev;
static lv_obj_t *lbl_clock;
static lv_obj_t *lbl_batt;
static lv_obj_t *lbl_gps;
static lv_obj_t *lbl_hr;
static lv_obj_t *lbl_rec;

static lv_obj_t *lbl_turn;
static lv_obj_t *lbl_turn_m;
static lv_obj_t *lbl_remain;
static lv_obj_t *lbl_eta;
static lv_obj_t *lbl_off;
static lv_obj_t *map_canvas;
static lv_color_t *map_buf;

static lv_obj_t *lbl_sens;
static lv_obj_t *lbl_set;

static lv_point_t swipe_start;
static bool swipe_tracking;

static void style_screen(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, COL_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(scr, COL_FG, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    return l;
}

static void on_gesture(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_active();
    if (indev == NULL || g_app == NULL) {
        return;
    }
    lv_dir_t dir = lv_indev_get_gesture_dir(indev);
    if (dir == LV_DIR_LEFT) {
        bike_app_next_screen(g_app);
    } else if (dir == LV_DIR_RIGHT) {
        bike_app_prev_screen(g_app);
    }
    bike_power_activity(&g_app->power, bike_board_millis());
    (void)e;
}

static void on_press(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (indev == NULL) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    if (code == LV_EVENT_PRESSED) {
        swipe_start = p;
        swipe_tracking = true;
        if (g_app) {
            bike_power_activity(&g_app->power, bike_board_millis());
        }
    } else if (code == LV_EVENT_RELEASED && swipe_tracking) {
        int dx = p.x - swipe_start.x;
        if (dx < -40) {
            bike_app_next_screen(g_app);
        } else if (dx > 40) {
            bike_app_prev_screen(g_app);
        }
        swipe_tracking = false;
    }
}

static void bind_input(lv_obj_t *scr)
{
    lv_obj_add_event_cb(scr, on_gesture, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(scr, on_press, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(scr, on_press, LV_EVENT_RELEASED, NULL);
}

static void btn_rec_cb(lv_event_t *e)
{
    (void)e;
    if (g_app) {
        bike_app_toggle_record(g_app);
    }
}

static void btn_pause_cb(lv_event_t *e)
{
    (void)e;
    if (g_app) {
        bike_app_toggle_pause(g_app);
    }
}

static void btn_lap_cb(lv_event_t *e)
{
    (void)e;
    if (g_app) {
        bike_app_lap(g_app);
    }
}

static void btn_scan_cb(lv_event_t *e)
{
    (void)e;
    if (g_app) {
        g_app->sensors.scanning = !g_app->sensors.scanning;
        bike_board_sensors_scan(g_app->sensors.scanning);
    }
}

static void btn_bright_cb(lv_event_t *e)
{
    (void)e;
    if (g_app == NULL) {
        return;
    }
    if (g_app->power.backlight >= 100) {
        g_app->power.backlight = 30;
    } else {
        g_app->power.backlight = (uint8_t)(g_app->power.backlight + 20);
    }
    bike_power_activity(&g_app->power, bike_board_millis());
}

static void btn_wake_cb(lv_event_t *e)
{
    (void)e;
    if (g_app == NULL) {
        return;
    }
    bike_ble_session_wake(&g_app->ble, bike_board_millis());
    bike_board_link_set_awake(true);
    bike_power_activity(&g_app->power, bike_board_millis());
}

static lv_obj_t *make_btn(lv_obj_t *parent, const char *txt, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_bg_color(b, COL_CARD, 0);
    lv_obj_set_style_border_color(b, COL_ACC, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, COL_FG, 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    return b;
}

static void build_ride(void)
{
    scr_ride = lv_obj_create(NULL);
    style_screen(scr_ride);
    bind_input(scr_ride);

    lbl_clock = make_label(scr_ride, &lv_font_montserrat_16, COL_FG);
    lv_obj_align(lbl_clock, LV_ALIGN_TOP_LEFT, 8, 6);
    lbl_gps = make_label(scr_ride, &lv_font_montserrat_14, COL_OK);
    lv_obj_align(lbl_gps, LV_ALIGN_TOP_MID, 0, 8);
    lbl_batt = make_label(scr_ride, &lv_font_montserrat_16, COL_FG);
    lv_obj_align(lbl_batt, LV_ALIGN_TOP_RIGHT, -8, 6);

    lbl_speed = make_label(scr_ride, &lv_font_montserrat_48, COL_ACC);
    lv_obj_align(lbl_speed, LV_ALIGN_TOP_MID, 0, 36);
    lv_obj_t *unit = make_label(scr_ride, &lv_font_montserrat_16, COL_MUTED);
    lv_label_set_text(unit, "km/t");
    lv_obj_align(unit, LV_ALIGN_TOP_MID, 0, 92);

    lbl_dist = make_label(scr_ride, &lv_font_montserrat_20, COL_FG);
    lv_obj_align(lbl_dist, LV_ALIGN_TOP_LEFT, 10, 122);
    lbl_time = make_label(scr_ride, &lv_font_montserrat_20, COL_FG);
    lv_obj_align(lbl_time, LV_ALIGN_TOP_RIGHT, -10, 122);
    lbl_elev = make_label(scr_ride, &lv_font_montserrat_20, COL_FG);
    lv_obj_align(lbl_elev, LV_ALIGN_TOP_LEFT, 10, 152);
    lbl_hr = make_label(scr_ride, &lv_font_montserrat_20, COL_FG);
    lv_obj_align(lbl_hr, LV_ALIGN_TOP_RIGHT, -10, 152);
    lbl_rec = make_label(scr_ride, &lv_font_montserrat_14, COL_ACC);
    lv_obj_align(lbl_rec, LV_ALIGN_TOP_MID, 0, 182);

    lv_obj_t *b1 = make_btn(scr_ride, "REC", btn_rec_cb);
    lv_obj_set_size(b1, 70, 36);
    lv_obj_align(b1, LV_ALIGN_BOTTOM_LEFT, 8, -10);
    lv_obj_t *b2 = make_btn(scr_ride, "PAUSE", btn_pause_cb);
    lv_obj_set_size(b2, 78, 36);
    lv_obj_align(b2, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_t *b3 = make_btn(scr_ride, "LAP", btn_lap_cb);
    lv_obj_set_size(b3, 70, 36);
    lv_obj_align(b3, LV_ALIGN_BOTTOM_RIGHT, -8, -10);
}

static bool load_tile_rgb(int z, int x, int y, uint8_t *rgb, unsigned *w, unsigned *h)
{
#if LV_USE_LODEPNG
    uint8_t png[24 * 1024];
    size_t got = 0;
    if (!bike_board_tile_read(z, x, y, png, sizeof(png), &got) || got == 0) {
        return false;
    }
    unsigned char *out = NULL;
    unsigned ww = 0, hh = 0;
    /* LVGL's lodepng returns an lv_draw_buf_t, not a raw RGB pointer. */
    if (lodepng_decode32(&out, &ww, &hh, png, got) != 0 || out == NULL) {
        return false;
    }
    lv_draw_buf_t *decoded = (lv_draw_buf_t *)out;
    if (ww == 0 || hh == 0 || ww > BIKE_TILE_SIZE || hh > BIKE_TILE_SIZE || decoded->data == NULL) {
        lv_draw_buf_destroy(decoded);
        return false;
    }
    for (unsigned i = 0; i < ww * hh; i++) {
        const uint8_t *px = decoded->data + i * 4;
        rgb[i * 3 + 0] = px[0];
        rgb[i * 3 + 1] = px[1];
        rgb[i * 3 + 2] = px[2];
    }
    *w = ww;
    *h = hh;
    lv_draw_buf_destroy(decoded);
    return true;
#else
    (void)z;
    (void)x;
    (void)y;
    (void)rgb;
    (void)w;
    (void)h;
    return false;
#endif
}

static void draw_map(bike_app_t *app)
{
    if (map_canvas == NULL || map_buf == NULL) {
        return;
    }
    const int mw = 240;
    const int mh = 168;
    lv_canvas_fill_bg(map_canvas, lv_color_hex(0x0C100E), LV_OPA_COVER);

    double lat = app->fix.has_fix ? app->fix.lat_deg : 56.1572;
    double lon = app->fix.has_fix ? app->fix.lon_deg : 10.2107;
    double cx, cy;
    bike_lonlat_to_world_px(lon, lat, BIKE_MAP_ZOOM, &cx, &cy);

    static uint8_t *rgb;
    if (rgb == NULL) {
        rgb = lv_malloc(BIKE_TILE_SIZE * BIKE_TILE_SIZE * 3);
        if (rgb == NULL) {
            return;
        }
    }
    int origin_x = (int)cx - mw / 2;
    int origin_y = (int)cy - mh / 2;
    int tx0 = origin_x / BIKE_TILE_SIZE;
    int ty0 = origin_y / BIKE_TILE_SIZE;
    int tx1 = (origin_x + mw) / BIKE_TILE_SIZE;
    int ty1 = (origin_y + mh) / BIKE_TILE_SIZE;

    for (int ty = ty0; ty <= ty1; ty++) {
        for (int tx = tx0; tx <= tx1; tx++) {
            unsigned tw = 0, th = 0;
            if (!load_tile_rgb(BIKE_MAP_ZOOM, tx, ty, rgb, &tw, &th)) {
                continue;
            }
            for (unsigned py = 0; py < th; py++) {
                int dy = ty * BIKE_TILE_SIZE + (int)py - origin_y;
                if (dy < 0 || dy >= mh) {
                    continue;
                }
                for (unsigned px = 0; px < tw; px++) {
                    int dx = tx * BIKE_TILE_SIZE + (int)px - origin_x;
                    if (dx < 0 || dx >= mw) {
                        continue;
                    }
                    const uint8_t *p = rgb + (py * tw + px) * 3;
                    /* lodepng RGBA bytes are R, G, B, A. */
                    lv_canvas_set_px(map_canvas, dx, dy, lv_color_make(p[0], p[1], p[2]), LV_OPA_COVER);
                }
            }
        }
    }

    lv_layer_t layer;
    lv_canvas_init_layer(map_canvas, &layer);
    if (app->route.count >= 2) {
        lv_draw_line_dsc_t line;
        lv_draw_line_dsc_init(&line);
        line.color = COL_ACC;
        line.width = 3;
        line.opa = LV_OPA_COVER;
        for (size_t i = 1; i < app->route.count; i++) {
            double x0, y0, x1, y1;
            bike_lonlat_to_world_px(app->route.points[i - 1].lon_deg, app->route.points[i - 1].lat_deg,
                                    BIKE_MAP_ZOOM, &x0, &y0);
            bike_lonlat_to_world_px(app->route.points[i].lon_deg, app->route.points[i].lat_deg,
                                    BIKE_MAP_ZOOM, &x1, &y1);
            line.p1.x = (lv_value_precise_t)(x0 - origin_x);
            line.p1.y = (lv_value_precise_t)(y0 - origin_y);
            line.p2.x = (lv_value_precise_t)(x1 - origin_x);
            line.p2.y = (lv_value_precise_t)(y1 - origin_y);
            lv_draw_line(&layer, &line);
        }
    }
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = COL_OK;
    dot.radius = LV_RADIUS_CIRCLE;
    lv_area_t a = {mw / 2 - 5, mh / 2 - 5, mw / 2 + 5, mh / 2 + 5};
    lv_draw_rect(&layer, &dot, &a);
    lv_canvas_finish_layer(map_canvas, &layer);
}

static void build_nav(void)
{
    scr_nav = lv_obj_create(NULL);
    style_screen(scr_nav);
    bind_input(scr_nav);

    lbl_turn = make_label(scr_nav, &lv_font_montserrat_20, COL_ACC);
    lv_obj_align(lbl_turn, LV_ALIGN_TOP_LEFT, 8, 4);
    lbl_turn_m = make_label(scr_nav, &lv_font_montserrat_16, COL_FG);
    lv_obj_align(lbl_turn_m, LV_ALIGN_TOP_RIGHT, -8, 8);
    lbl_off = make_label(scr_nav, &lv_font_montserrat_14, COL_BAD);
    lv_obj_align(lbl_off, LV_ALIGN_TOP_MID, 0, 28);

    map_buf = lv_malloc(240 * 168 * sizeof(lv_color_t));
    map_canvas = lv_canvas_create(scr_nav);
    lv_canvas_set_buffer(map_canvas, map_buf, 240, 168, LV_COLOR_FORMAT_NATIVE);
    lv_obj_align(map_canvas, LV_ALIGN_TOP_MID, 0, 46);

    lbl_remain = make_label(scr_nav, &lv_font_montserrat_16, COL_FG);
    lv_obj_align(lbl_remain, LV_ALIGN_BOTTOM_LEFT, 8, -8);
    lbl_eta = make_label(scr_nav, &lv_font_montserrat_16, COL_FG);
    lv_obj_align(lbl_eta, LV_ALIGN_BOTTOM_RIGHT, -8, -8);

    lv_obj_t *attr = make_label(scr_nav, &lv_font_montserrat_12, COL_MUTED);
    lv_label_set_text(attr, "(c) OpenStreetMap");
    lv_obj_align(attr, LV_ALIGN_BOTTOM_MID, 0, -28);
}

static void build_sens(void)
{
    scr_sens = lv_obj_create(NULL);
    style_screen(scr_sens);
    bind_input(scr_sens);
    lv_obj_t *title = make_label(scr_sens, &lv_font_montserrat_20, COL_ACC);
    lv_label_set_text(title, "Sensorer");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
    lbl_sens = make_label(scr_sens, &lv_font_montserrat_16, COL_FG);
    lv_obj_align(lbl_sens, LV_ALIGN_TOP_LEFT, 12, 50);
    lv_obj_t *b = make_btn(scr_sens, "Scan / par", btn_scan_cb);
    lv_obj_set_size(b, 140, 40);
    lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, -16);
}

static void build_set(void)
{
    scr_set = lv_obj_create(NULL);
    style_screen(scr_set);
    bind_input(scr_set);
    lv_obj_t *title = make_label(scr_set, &lv_font_montserrat_20, COL_ACC);
    lv_label_set_text(title, "Indstillinger");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
    lbl_set = make_label(scr_set, &lv_font_montserrat_16, COL_FG);
    lv_obj_align(lbl_set, LV_ALIGN_TOP_LEFT, 12, 46);
    lv_obj_t *bb = make_btn(scr_set, "Lys", btn_bright_cb);
    lv_obj_set_size(bb, 100, 36);
    lv_obj_align(bb, LV_ALIGN_BOTTOM_LEFT, 10, -12);
    lv_obj_t *bw = make_btn(scr_set, "BLE", btn_wake_cb);
    lv_obj_set_size(bw, 100, 36);
    lv_obj_align(bw, LV_ALIGN_BOTTOM_RIGHT, -10, -12);
}

void bike_ui_init(bike_app_t *app)
{
    g_app = app;
    build_ride();
    build_nav();
    build_sens();
    build_set();
    lv_screen_load(scr_ride);
}

static void fmt_hms(char *buf, size_t n, uint32_t s)
{
    snprintf(buf, n, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)((s / 60) % 60),
             (unsigned long)(s % 60));
}

void bike_ui_refresh(bike_app_t *app)
{
    char buf[192];
    lv_obj_t *want = scr_ride;
    if (app->screen == BIKE_SCREEN_NAV) {
        want = scr_nav;
    } else if (app->screen == BIKE_SCREEN_SENSORS) {
        want = scr_sens;
    } else if (app->screen == BIKE_SCREEN_SETTINGS) {
        want = scr_set;
    }
    if (lv_screen_active() != want) {
        lv_screen_load(want);
    }

    snprintf(buf, sizeof(buf), "%02d:%02d", app->clock_h, app->clock_m);
    lv_label_set_text(lbl_clock, buf);
    lv_label_set_text(lbl_gps, app->fix.has_fix ? "GPS" : "GPS --");
    lv_obj_set_style_text_color(lbl_gps, app->fix.has_fix ? COL_OK : COL_BAD, 0);
    snprintf(buf, sizeof(buf), "%d%%%s", (int)app->battery_pct, app->charging ? "+" : "");
    lv_label_set_text(lbl_batt, buf);

    snprintf(buf, sizeof(buf), "%.1f", app->ride.speed_kmh);
    lv_label_set_text(lbl_speed, buf);
    snprintf(buf, sizeof(buf), "KM  %.2f", app->ride.distance_m / 1000.0);
    lv_label_set_text(lbl_dist, buf);
    fmt_hms(buf, sizeof(buf), bike_ride_elapsed_s(&app->ride, bike_board_millis()));
    lv_label_set_text(lbl_time, buf);
    snprintf(buf, sizeof(buf), "STIGN  %.0f m", app->ride.elev_gain_m);
    lv_label_set_text(lbl_elev, buf);
    if (app->sensors.hr_present) {
        snprintf(buf, sizeof(buf), "HR  %u", app->sensors.heart_rate);
    } else {
        snprintf(buf, sizeof(buf), "HR  --");
    }
    lv_label_set_text(lbl_hr, buf);
    if (app->rec.state == BIKE_REC_RECORDING) {
        lv_label_set_text(lbl_rec, "OPTAGER");
    } else if (app->rec.state == BIKE_REC_PAUSED) {
        lv_label_set_text(lbl_rec, "PAUSE");
    } else {
        lv_label_set_text(lbl_rec, app->ble.link_awake ? "BLE aktiv" : "Stryg for skaerm");
    }

    if (app->nav.off_route) {
        lv_label_set_text(lbl_off, "UDEN FOR RUTE");
    } else {
        lv_label_set_text(lbl_off, "");
    }
    lv_label_set_text(lbl_turn, bike_turn_label(app->nav.next_turn));
    snprintf(buf, sizeof(buf), "%.0f m", app->nav.next_turn_m);
    lv_label_set_text(lbl_turn_m, buf);
    snprintf(buf, sizeof(buf), "%.2f km", app->nav.remaining_m / 1000.0);
    lv_label_set_text(lbl_remain, buf);
    snprintf(buf, sizeof(buf), "ETA %lu min", (unsigned long)((app->nav.eta_s + 30) / 60));
    lv_label_set_text(lbl_eta, buf);
    if (app->screen == BIKE_SCREEN_NAV) {
        draw_map(app);
    }

    snprintf(buf, sizeof(buf),
             "HR    %s  %u bpm\nCSC   %s  %u rpm\nPWR   %s  %u W\n\n%s",
             app->sensors.hr_present ? app->sensors.hr_name : "ikke parret", app->sensors.heart_rate,
             app->sensors.csc_present ? app->sensors.csc_name : "ikke parret", app->sensors.cadence_rpm,
             app->sensors.power_present ? app->sensors.power_name : "ikke parret", app->sensors.power_w,
             app->sensors.scanning ? "Scanner..." : "Tryk Scan for at parre");
    lv_label_set_text(lbl_sens, buf);

    snprintf(buf, sizeof(buf),
             "Lys        %u%%\nDaemp      %u%%\nAuto pause %s\nBLE        %s\nBatteri    %d%%\n\n"
             "BLE vaekkes med tast B\neller knap paa boardet.",
             app->power.backlight, app->power.dim_backlight, app->ble.settings.autopause ? "til" : "fra",
             app->ble.link_awake ? "annoncerer" : "slukket", (int)app->battery_pct);
    lv_label_set_text(lbl_set, buf);
}
