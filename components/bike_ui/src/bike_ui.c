#include "bike_ui.h"

#include "bike_board.h"
#include "bike_fonts.h"
#include "bike_geo.h"
#include "bike_map.h"
#include "bike_roads.h"
#include "bike_tiles.h"

#include "lvgl.h"

#ifdef BIKE_SIM_DEMO
#include "board_sim.h"
#endif

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COL_BG lv_color_hex(0x070B12)
#define COL_BG2 lv_color_hex(0x0C1420)
#define COL_CARD lv_color_hex(0x121A26)
#define COL_CARD2 lv_color_hex(0x182232)
#define COL_FG lv_color_hex(0xF4F7FB)
#define COL_MUTED lv_color_hex(0x8A96A8)
#define COL_OK lv_color_hex(0x6FDB8C)
#define COL_BAD lv_color_hex(0xFF6B6B)
#define COL_HR lv_color_hex(0xFF8B8E)
#define COL_ACCENT lv_color_hex(0x7EC8FF)
#define COL_REC lv_color_hex(0xFF4D57)
#define COL_LINE lv_color_hex(0x243044)
#define COL_BANNER lv_color_hex(0x16324A)

#define MAP_RIDE_W 224
#define MAP_RIDE_H 150
#define MAP_NAV_W 224
#define MAP_NAV_H 214
#define ICON_PX 24
#define BANNER_ICON 32

static bike_app_t *g_app;
static lv_obj_t *scr_ride;
static lv_obj_t *scr_nav;
static lv_obj_t *scr_sens;
static lv_obj_t *scr_set;
static lv_obj_t *ride_menu;
#ifdef BIKE_SIM_DEMO
static lv_obj_t *demo_btn;
static lv_obj_t *demo_lbl;
#endif

static lv_obj_t *gps_icon;
static void *gps_icon_buf;
static lv_obj_t *lbl_clock;
static lv_obj_t *batt_body;
static lv_obj_t *batt_fill;
static lv_obj_t *lbl_speed;
static lv_obj_t *lbl_unit;
static lv_obj_t *hr_icon;
static void *hr_icon_buf;
static lv_obj_t *lbl_hr;
static lv_obj_t *lbl_dist;
static lv_obj_t *lbl_time;
static lv_obj_t *rec_dot;
static lv_obj_t *lbl_rec_state;

static lv_obj_t *banner;
static lv_obj_t *banner_icon;
static void *banner_icon_buf;
static lv_obj_t *lbl_banner_dist;
static lv_obj_t *lbl_banner_street;
static bike_turn_t shown_turn = BIKE_TURN_ARRIVE;
static lv_obj_t *map_canvas;
static void *map_buf;
static lv_obj_t *lbl_attr_ride;

static lv_obj_t *nav_banner;
static lv_obj_t *nav_icon;
static void *nav_icon_buf;
static lv_obj_t *lbl_nav_dist;
static lv_obj_t *lbl_nav_street;
static bike_turn_t shown_nav_turn = BIKE_TURN_ARRIVE;
static lv_obj_t *nav_canvas;
static void *nav_buf;
static lv_obj_t *lbl_remain;
static lv_obj_t *lbl_eta;
static lv_obj_t *lbl_off;
static lv_obj_t *lbl_attr_nav;

static lv_obj_t *lbl_sens_hr;
static lv_obj_t *lbl_sens_cad;
static lv_obj_t *lbl_sens_pwr;
static lv_obj_t *lbl_sens_state;
static lv_obj_t *lbl_set_light;
static lv_obj_t *lbl_set_dim;
static lv_obj_t *lbl_set_pause;
static lv_obj_t *lbl_set_ble;
static lv_obj_t *lbl_set_batt;
static lv_obj_t *lbl_set_map;

static lv_point_t swipe_start;
static bool swipe_tracking;
static bool menu_open;
static int g_ride_zoom = 15;
static int g_nav_zoom = 14;
static bool g_heading_up = true;
static bike_screen_t shown_screen = BIKE_SCREEN_COUNT;
static double last_map_lat, last_map_lon;
static float last_map_course;
static int last_map_zoom;
static size_t last_route_count;

static void style_screen(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, COL_BG, 0);
    lv_obj_set_style_bg_grad_color(scr, COL_BG2, 0);
    lv_obj_set_style_bg_grad_dir(scr, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(scr, COL_FG, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
}

static void pass_touch(lv_obj_t *obj)
{
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    return l;
}

static void set_menu_open(bool open)
{
    menu_open = open;
    if (ride_menu == NULL) {
        return;
    }
    if (open) {
        lv_obj_clear_flag(ride_menu, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(ride_menu);
    } else {
        lv_obj_add_flag(ride_menu, LV_OBJ_FLAG_HIDDEN);
    }
}

void bike_ui_set_ride_menu(bool open)
{
    set_menu_open(open);
}

static void on_press(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (indev == NULL || g_app == NULL) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    if (code == LV_EVENT_PRESSED) {
        swipe_start = p;
        swipe_tracking = true;
        bike_power_activity(&g_app->power, bike_board_millis());
    } else if (code == LV_EVENT_RELEASED && swipe_tracking) {
        int dx = p.x - swipe_start.x;
        int dy = p.y - swipe_start.y;
        swipe_tracking = false;
        if (menu_open && dy > 30) {
            set_menu_open(false);
            return;
        }
        if (!menu_open && dy < -40 && abs(dy) > abs(dx) && g_app->screen == BIKE_SCREEN_RIDE) {
            set_menu_open(true);
            return;
        }
        if (menu_open) {
            return;
        }
        if (abs(dx) < 12 && abs(dy) < 12 && g_app->screen == BIKE_SCREEN_RIDE && p.y > 28 && p.y < 176) {
            g_ride_zoom = (g_ride_zoom == 15) ? 14 : 15;
            bike_map_invalidate();
            return;
        }
        if (abs(dx) < 12 && abs(dy) < 12 && g_app->screen == BIKE_SCREEN_NAV && p.y > 28 && p.y < 250) {
            g_nav_zoom = (g_nav_zoom == 14) ? 15 : 14;
            bike_map_invalidate();
            return;
        }
        if (dx < -40) {
            bike_app_next_screen(g_app);
        } else if (dx > 40) {
            bike_app_prev_screen(g_app);
        }
    }
}

static void bind_input(lv_obj_t *scr)
{
    lv_obj_add_event_cb(scr, on_press, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(scr, on_press, LV_EVENT_RELEASED, NULL);
}

#ifdef BIKE_SIM_DEMO
static void btn_demo_cb(lv_event_t *e)
{
    (void)e;
    if (g_app) {
        bike_sim_demo_toggle(g_app);
        bike_map_invalidate();
    }
}
#endif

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

static void btn_close_menu_cb(lv_event_t *e)
{
    (void)e;
    set_menu_open(false);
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

static void btn_map_cb(lv_event_t *e)
{
    (void)e;
    g_heading_up = !g_heading_up;
    bike_map_invalidate();
    if (g_app) {
        bike_power_activity(&g_app->power, bike_board_millis());
    }
}

static lv_obj_t *make_btn(lv_obj_t *parent, const char *txt, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_bg_color(b, COL_CARD2, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 14, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, COL_LINE, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, &font_ui_14, 0);
    lv_obj_set_style_text_color(l, COL_FG, 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(b, LV_OBJ_FLAG_EVENT_BUBBLE);
    return b;
}

/* 4x supersampled icon raster, then box-filter into an ARGB canvas. */
#define ICON_SS 4

static void hi_set(uint8_t *hi, int side, int x, int y, uint8_t a)
{
    if (x < 0 || y < 0 || x >= side || y >= side) {
        return;
    }
    uint8_t *p = hi + (y * side + x) * 4;
    if (a > p[3]) {
        p[3] = a;
    }
}

static void hi_disc(uint8_t *hi, int side, float cx, float cy, float r)
{
    int x0 = (int)floorf(cx - r - 1);
    int y0 = (int)floorf(cy - r - 1);
    int x1 = (int)ceilf(cx + r + 1);
    int y1 = (int)ceilf(cy + r + 1);
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            float d = hypotf((float)x + 0.5f - cx, (float)y + 0.5f - cy);
            float c = r + 0.65f - d;
            if (c <= 0) {
                continue;
            }
            if (c > 1) {
                c = 1;
            }
            hi_set(hi, side, x, y, (uint8_t)(c * 255));
        }
    }
}

static void hi_line(uint8_t *hi, int side, float x0, float y0, float x1, float y1, float w)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = hypotf(dx, dy);
    int steps = (int)(len * 2.2f) + 1;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        hi_disc(hi, side, x0 + dx * t, y0 + dy * t, w * 0.5f);
    }
}

static void hi_arc(uint8_t *hi, int side, float cx, float cy, float r, float a0, float a1, float w)
{
    float span = a1 - a0;
    int steps = (int)(fabsf(span) * r) + 10;
    for (int i = 0; i <= steps; i++) {
        float a = a0 + span * (float)i / (float)steps;
        hi_disc(hi, side, cx + cosf(a) * r, cy + sinf(a) * r, w * 0.5f);
    }
}

static void hi_head(uint8_t *hi, int side, float tipx, float tipy, float ang, float size, float w)
{
    float a1 = ang + 2.55f;
    float a2 = ang - 2.55f;
    hi_line(hi, side, tipx, tipy, tipx + cosf(a1) * size, tipy + sinf(a1) * size, w);
    hi_line(hi, side, tipx, tipy, tipx + cosf(a2) * size, tipy + sinf(a2) * size, w);
}

static void downsample_icon(lv_obj_t *canvas, int px, const uint8_t *hi, lv_color_t color)
{
    lv_canvas_fill_bg(canvas, color, LV_OPA_TRANSP);
    lv_color32_t c32 = lv_color_to_32(color, LV_OPA_COVER);
    int side = px * ICON_SS;
    for (int y = 0; y < px; y++) {
        for (int x = 0; x < px; x++) {
            int sum = 0;
            for (int oy = 0; oy < ICON_SS; oy++) {
                for (int ox = 0; ox < ICON_SS; ox++) {
                    sum += hi[((y * ICON_SS + oy) * side + (x * ICON_SS + ox)) * 4 + 3];
                }
            }
            uint8_t a = (uint8_t)(sum / (ICON_SS * ICON_SS));
            if (a) {
                lv_canvas_set_px(canvas, x, y, lv_color_make(c32.red, c32.green, c32.blue), a);
            }
        }
    }
}

static void draw_turn_icon(lv_obj_t *canvas, bike_turn_t turn)
{
    const int px = BANNER_ICON;
    const int side = px * ICON_SS;
    uint8_t *hi = lv_malloc((size_t)side * (size_t)side * 4);
    if (hi == NULL) {
        return;
    }
    memset(hi, 0, (size_t)side * (size_t)side * 4);
    float w = 8.4f;
    float cx = side * 0.50f;
    if (turn == BIKE_TURN_ARRIVE) {
        hi_line(hi, side, 28, 70, 52, 94, w);
        hi_line(hi, side, 52, 94, 102, 36, w);
    } else if (turn == BIKE_TURN_UTURN) {
        hi_line(hi, side, 84, 112, 84, 52, w);
        hi_arc(hi, side, 64, 52, 20, 0.0f, -(float)M_PI, w);
        hi_line(hi, side, 44, 52, 44, 86, w);
        hi_head(hi, side, 44, 96, 1.5708f, 16, w);
    } else if (turn == BIKE_TURN_ROUNDABOUT) {
        hi_arc(hi, side, cx, 62, 24, 0.55f, 5.55f, w);
        hi_line(hi, side, cx, 112, cx, 86, w);
        hi_line(hi, side, cx + 16, 46, cx + 30, 32, w);
        hi_head(hi, side, cx + 34, 28, -0.78f, 14, w);
    } else if (turn == BIKE_TURN_NONE) {
        hi_line(hi, side, cx, 112, cx, 34, w);
        hi_head(hi, side, cx, 26, -1.5708f, 16, w);
    } else if (turn == BIKE_TURN_LEFT) {
        hi_line(hi, side, 78, 112, 78, 58, w);
        hi_line(hi, side, 78, 58, 34, 58, w);
        hi_head(hi, side, 26, 58, 3.1416f, 16, w);
    } else if (turn == BIKE_TURN_RIGHT) {
        hi_line(hi, side, 50, 112, 50, 58, w);
        hi_line(hi, side, 50, 58, 94, 58, w);
        hi_head(hi, side, 102, 58, 0.0f, 16, w);
    } else if (turn == BIKE_TURN_SLIGHT_LEFT) {
        hi_line(hi, side, 78, 114, 78, 70, w);
        hi_line(hi, side, 78, 70, 40, 34, w);
        hi_head(hi, side, 32, 26, -2.40f, 16, w);
    } else if (turn == BIKE_TURN_SLIGHT_RIGHT) {
        hi_line(hi, side, 50, 114, 50, 70, w);
        hi_line(hi, side, 50, 70, 88, 34, w);
        hi_head(hi, side, 96, 26, -0.74f, 16, w);
    } else if (turn == BIKE_TURN_SHARP_LEFT) {
        hi_line(hi, side, 84, 114, 84, 48, w);
        hi_line(hi, side, 84, 48, 40, 86, w);
        hi_head(hi, side, 32, 94, 2.40f, 16, w);
    } else {
        hi_line(hi, side, 44, 114, 44, 48, w);
        hi_line(hi, side, 44, 48, 88, 86, w);
        hi_head(hi, side, 96, 94, 0.74f, 16, w);
    }
    downsample_icon(canvas, px, hi, COL_FG);
    lv_free(hi);
}

static void draw_gps_icon(lv_obj_t *canvas, bool ok)
{
    const int px = ICON_PX;
    const int side = px * ICON_SS;
    uint8_t *hi = lv_malloc((size_t)side * (size_t)side * 4);
    if (hi == NULL) {
        return;
    }
    memset(hi, 0, (size_t)side * (size_t)side * 4);
    hi_disc(hi, side, 48, 40, 8);
    hi_arc(hi, side, 48, 40, 18, -2.45f, -0.70f, 5.2f);
    hi_arc(hi, side, 48, 40, 30, -2.45f, -0.70f, 5.2f);
    hi_line(hi, side, 48, 50, 48, 78, 5.0f);
    downsample_icon(canvas, px, hi, ok ? COL_OK : COL_BAD);
    lv_free(hi);
}

static void draw_heart_icon(lv_obj_t *canvas)
{
    const int px = ICON_PX;
    const int side = px * ICON_SS;
    uint8_t *hi = lv_malloc((size_t)side * (size_t)side * 4);
    if (hi == NULL) {
        return;
    }
    memset(hi, 0, (size_t)side * (size_t)side * 4);
    hi_disc(hi, side, 36, 38, 14);
    hi_disc(hi, side, 60, 38, 14);
    for (int y = 38; y < 82; y++) {
        float t = (float)(y - 38) / 44.0f;
        float half = 26.0f * (1.0f - t);
        hi_line(hi, side, 48 - half, (float)y, 48 + half, (float)y, 3.2f);
    }
    downsample_icon(canvas, px, hi, COL_HR);
    lv_free(hi);
}

static lv_obj_t *make_icon_canvas(lv_obj_t *parent, void **buf, int size)
{
    uint32_t stride = lv_draw_buf_width_to_stride(size, LV_COLOR_FORMAT_ARGB8888);
    *buf = lv_malloc(stride * size);
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, *buf, size, size, LV_COLOR_FORMAT_ARGB8888);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    return canvas;
}

static void add_status_bar(lv_obj_t *scr)
{
    gps_icon = make_icon_canvas(scr, &gps_icon_buf, ICON_PX);
    lv_obj_align(gps_icon, LV_ALIGN_TOP_LEFT, 4, 0);
    draw_gps_icon(gps_icon, true);

    lbl_clock = make_label(scr, &font_ui_14, COL_FG);
    lv_obj_align(lbl_clock, LV_ALIGN_TOP_MID, 0, 6);

    batt_body = lv_obj_create(scr);
    lv_obj_set_size(batt_body, 22, 12);
    lv_obj_align(batt_body, LV_ALIGN_TOP_RIGHT, -12, 7);
    lv_obj_set_style_bg_opa(batt_body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(batt_body, COL_FG, 0);
    lv_obj_set_style_border_width(batt_body, 1, 0);
    lv_obj_set_style_radius(batt_body, 3, 0);
    lv_obj_set_style_pad_all(batt_body, 1, 0);
    lv_obj_clear_flag(batt_body, LV_OBJ_FLAG_SCROLLABLE);

    batt_fill = lv_obj_create(batt_body);
    lv_obj_set_size(batt_fill, 16, 8);
    lv_obj_align(batt_fill, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(batt_fill, COL_OK, 0);
    lv_obj_set_style_bg_opa(batt_fill, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(batt_fill, 0, 0);
    lv_obj_set_style_radius(batt_fill, 2, 0);
    lv_obj_set_style_pad_all(batt_fill, 0, 0);
    lv_obj_clear_flag(batt_fill, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *nub = lv_obj_create(scr);
    lv_obj_set_size(nub, 2, 6);
    lv_obj_align(nub, LV_ALIGN_TOP_RIGHT, -9, 10);
    lv_obj_set_style_bg_color(nub, COL_FG, 0);
    lv_obj_set_style_bg_opa(nub, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(nub, 0, 0);
    lv_obj_set_style_radius(nub, 1, 0);
    lv_obj_clear_flag(nub, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *make_banner(lv_obj_t *parent, lv_obj_t **icon, void **icon_buf, lv_obj_t **dist, lv_obj_t **street,
                             int y)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_set_size(b, 216, 48);
    lv_obj_align(b, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1B4E72), 0);
    lv_obj_set_style_bg_grad_color(b, lv_color_hex(0x2E739C), 0);
    lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_80, 0);
    lv_obj_set_style_radius(b, 20, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0xB7DDF2), 0);
    lv_obj_set_style_border_opa(b, LV_OPA_50, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(b);

    *icon = make_icon_canvas(b, icon_buf, BANNER_ICON);
    lv_obj_align(*icon, LV_ALIGN_LEFT_MID, 8, 0);
    draw_turn_icon(*icon, BIKE_TURN_NONE);

    *dist = make_label(b, &font_ui_18, COL_FG);
    lv_label_set_text(*dist, "INGEN RUTE");
    lv_obj_align(*dist, LV_ALIGN_TOP_LEFT, 46, 5);

    *street = make_label(b, &font_ui_12, lv_color_hex(0xD5E8F5));
    lv_label_set_text(*street, "");
    lv_label_set_long_mode(*street, LV_LABEL_LONG_DOT);
    lv_obj_set_width(*street, 158);
    lv_obj_align(*street, LV_ALIGN_BOTTOM_LEFT, 46, -6);
    return b;
}

static const char *street_for_turn(bike_app_t *app)
{
    if (app->route.count < 2 || app->nav.next_turn == BIKE_TURN_NONE) {
        return NULL;
    }
    size_t i = app->nav.next_turn_index;
    if (i >= app->route.count) {
        i = app->route.count - 1;
    }
    double walked = 0;
    const char *fallback = bike_roads_nearest(app->route.points[i].lat_deg, app->route.points[i].lon_deg, 80.0);
    for (size_t k = i; k + 1 < app->route.count && walked < 180.0; k++) {
        const char *name = bike_roads_nearest(app->route.points[k].lat_deg, app->route.points[k].lon_deg, 28.0);
        if (name != NULL) {
            return name;
        }
        walked += bike_haversine_m(app->route.points[k].lat_deg, app->route.points[k].lon_deg,
                                   app->route.points[k + 1].lat_deg, app->route.points[k + 1].lon_deg);
    }
    return fallback;
}

static void build_ride_menu(void)
{
    ride_menu = lv_obj_create(scr_ride);
    lv_obj_set_size(ride_menu, 240, 142);
    lv_obj_align(ride_menu, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(ride_menu, lv_color_hex(0x101824), 0);
    lv_obj_set_style_bg_opa(ride_menu, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ride_menu, 20, 0);
    lv_obj_set_style_border_width(ride_menu, 1, 0);
    lv_obj_set_style_border_color(ride_menu, COL_LINE, 0);
    lv_obj_set_style_pad_all(ride_menu, 0, 0);
    lv_obj_clear_flag(ride_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ride_menu, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_flag(ride_menu, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *hint = make_label(ride_menu, &font_ui_12, COL_MUTED);
    lv_label_set_text(hint, "TUR");
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 10);

    lv_obj_t *b1 = make_btn(ride_menu, "REC", btn_rec_cb);
    lv_obj_set_size(b1, 68, 44);
    lv_obj_align(b1, LV_ALIGN_BOTTOM_LEFT, 10, -12);
    lv_obj_t *b2 = make_btn(ride_menu, "PAUSE", btn_pause_cb);
    lv_obj_set_size(b2, 76, 44);
    lv_obj_align(b2, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_t *b3 = make_btn(ride_menu, "LAP", btn_lap_cb);
    lv_obj_set_size(b3, 68, 44);
    lv_obj_align(b3, LV_ALIGN_BOTTOM_RIGHT, -10, -12);

    lv_obj_t *close = make_btn(ride_menu, "Luk", btn_close_menu_cb);
    lv_obj_set_size(close, 52, 26);
    lv_obj_align(close, LV_ALIGN_TOP_RIGHT, -8, 8);
}

static void style_map(lv_obj_t *canvas)
{
    lv_obj_set_style_radius(canvas, 18, 0);
    lv_obj_set_style_clip_corner(canvas, true, 0);
    lv_obj_set_style_border_width(canvas, 1, 0);
    lv_obj_set_style_border_color(canvas, COL_LINE, 0);
}

static void build_ride(void)
{
    scr_ride = lv_obj_create(NULL);
    style_screen(scr_ride);
    bind_input(scr_ride);
    add_status_bar(scr_ride);

    map_buf = malloc(lv_draw_buf_width_to_stride(MAP_RIDE_W, LV_COLOR_FORMAT_NATIVE) * MAP_RIDE_H);
    map_canvas = lv_canvas_create(scr_ride);
    lv_canvas_set_buffer(map_canvas, map_buf, MAP_RIDE_W, MAP_RIDE_H, LV_COLOR_FORMAT_NATIVE);
    lv_obj_align(map_canvas, LV_ALIGN_TOP_MID, 0, 28);
    style_map(map_canvas);
    pass_touch(map_canvas);

    banner = make_banner(scr_ride, &banner_icon, &banner_icon_buf, &lbl_banner_dist, &lbl_banner_street, 34);

    lbl_attr_ride = make_label(scr_ride, &font_ui_12, lv_color_hex(0x6E7C8E));
    lv_label_set_text(lbl_attr_ride, "© OSM");
    lv_obj_align(lbl_attr_ride, LV_ALIGN_TOP_LEFT, 16, 160);

    lv_obj_t *metrics = lv_obj_create(scr_ride);
    lv_obj_set_size(metrics, 240, 142);
    lv_obj_align(metrics, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(metrics, lv_color_hex(0x0A1018), 0);
    lv_obj_set_style_bg_grad_color(metrics, lv_color_hex(0x101824), 0);
    lv_obj_set_style_bg_grad_dir(metrics, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(metrics, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(metrics, 0, 0);
    lv_obj_set_style_radius(metrics, 0, 0);
    lv_obj_set_style_pad_all(metrics, 0, 0);
    lv_obj_clear_flag(metrics, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(metrics);

    lv_obj_t *fart = make_label(metrics, &font_ui_12, COL_MUTED);
    lv_label_set_text(fart, "FART");
    lv_obj_align(fart, LV_ALIGN_TOP_LEFT, 12, 8);

    lbl_speed = make_label(metrics, &font_num_42, COL_FG);
    lv_obj_align(lbl_speed, LV_ALIGN_TOP_LEFT, 10, 22);

    lbl_unit = make_label(metrics, &font_ui_14, COL_MUTED);
    lv_label_set_text(lbl_unit, "km/t");
    lv_obj_align(lbl_unit, LV_ALIGN_TOP_LEFT, 118, 46);

    lv_obj_t *puls = make_label(metrics, &font_ui_12, COL_MUTED);
    lv_label_set_text(puls, "PULS");
    lv_obj_align(puls, LV_ALIGN_TOP_RIGHT, -12, 8);

    hr_icon = make_icon_canvas(metrics, &hr_icon_buf, ICON_PX);
    lv_obj_align(hr_icon, LV_ALIGN_TOP_RIGHT, -54, 28);
    draw_heart_icon(hr_icon);

    lbl_hr = make_label(metrics, &font_num_28, COL_HR);
    lv_obj_align(lbl_hr, LV_ALIGN_TOP_RIGHT, -10, 26);

    lv_obj_t *div = lv_obj_create(metrics);
    lv_obj_set_size(div, 216, 1);
    lv_obj_align(div, LV_ALIGN_TOP_MID, 0, 86);
    lv_obj_set_style_bg_color(div, COL_LINE, 0);
    lv_obj_set_style_bg_opa(div, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(div, 0, 0);
    lv_obj_clear_flag(div, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *dist_l = make_label(metrics, &font_ui_12, COL_MUTED);
    lv_label_set_text(dist_l, "DISTANCE");
    lv_obj_align(dist_l, LV_ALIGN_TOP_LEFT, 12, 94);
    lbl_dist = make_label(metrics, &font_ui_22, COL_FG);
    lv_obj_align(lbl_dist, LV_ALIGN_TOP_LEFT, 12, 110);

    lv_obj_t *tid_l = make_label(metrics, &font_ui_12, COL_MUTED);
    lv_label_set_text(tid_l, "TID");
    lv_obj_align(tid_l, LV_ALIGN_TOP_RIGHT, -12, 94);
    lbl_time = make_label(metrics, &font_ui_22, COL_FG);
    lv_obj_align(lbl_time, LV_ALIGN_TOP_RIGHT, -12, 110);

    rec_dot = lv_obj_create(scr_ride);
    lv_obj_set_size(rec_dot, 8, 8);
    lv_obj_align(rec_dot, LV_ALIGN_TOP_MID, 36, 10);
    lv_obj_set_style_bg_color(rec_dot, COL_REC, 0);
    lv_obj_set_style_bg_opa(rec_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(rec_dot, 4, 0);
    lv_obj_set_style_border_width(rec_dot, 0, 0);
    lv_obj_clear_flag(rec_dot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(rec_dot, LV_OBJ_FLAG_HIDDEN);

    lbl_rec_state = make_label(scr_ride, &font_ui_12, COL_REC);
    lv_obj_align(lbl_rec_state, LV_ALIGN_TOP_MID, 52, 6);

#ifdef BIKE_SIM_DEMO
    demo_btn = lv_button_create(scr_ride);
    lv_obj_set_size(demo_btn, 118, 20);
    lv_obj_align_to(demo_btn, map_canvas, LV_ALIGN_TOP_LEFT, 8, 54);
    lv_obj_set_style_bg_color(demo_btn, lv_color_hex(0x1B4E72), 0);
    lv_obj_set_style_bg_opa(demo_btn, LV_OPA_90, 0);
    lv_obj_set_style_radius(demo_btn, 12, 0);
    lv_obj_set_style_border_width(demo_btn, 1, 0);
    lv_obj_set_style_border_color(demo_btn, lv_color_hex(0xB7DDF2), 0);
    lv_obj_set_style_border_opa(demo_btn, LV_OPA_60, 0);
    lv_obj_set_style_shadow_width(demo_btn, 0, 0);
    lv_obj_set_style_pad_all(demo_btn, 0, 0);
    demo_lbl = lv_label_create(demo_btn);
    lv_label_set_text(demo_lbl, "Demo: Aarhus-tur");
    lv_obj_set_style_text_font(demo_lbl, &font_ui_12, 0);
    lv_obj_set_style_text_color(demo_lbl, COL_FG, 0);
    lv_obj_center(demo_lbl);
    lv_obj_add_event_cb(demo_btn, btn_demo_cb, LV_EVENT_CLICKED, NULL);
#endif

    build_ride_menu();
}

static void build_nav(void)
{
    scr_nav = lv_obj_create(NULL);
    style_screen(scr_nav);
    bind_input(scr_nav);

    lv_obj_t *title = make_label(scr_nav, &font_ui_12, COL_OK);
    lv_label_set_text(title, "NAVIGATION");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 10, 8);

    nav_buf = malloc(lv_draw_buf_width_to_stride(MAP_NAV_W, LV_COLOR_FORMAT_NATIVE) * MAP_NAV_H);
    nav_canvas = lv_canvas_create(scr_nav);
    lv_canvas_set_buffer(nav_canvas, nav_buf, MAP_NAV_W, MAP_NAV_H, LV_COLOR_FORMAT_NATIVE);
    lv_obj_align(nav_canvas, LV_ALIGN_TOP_MID, 0, 28);
    style_map(nav_canvas);
    pass_touch(nav_canvas);

    nav_banner = make_banner(scr_nav, &nav_icon, &nav_icon_buf, &lbl_nav_dist, &lbl_nav_street, 34);

    lbl_attr_nav = make_label(scr_nav, &font_ui_12, lv_color_hex(0x6E7C8E));
    lv_label_set_text(lbl_attr_nav, "© OSM");
    lv_obj_align(lbl_attr_nav, LV_ALIGN_TOP_LEFT, 16, 224);

    lbl_off = make_label(scr_nav, &font_ui_12, COL_BAD);
    lv_obj_align(lbl_off, LV_ALIGN_BOTTOM_MID, 0, -36);

    lbl_remain = make_label(scr_nav, &font_ui_16, COL_FG);
    lv_obj_align(lbl_remain, LV_ALIGN_BOTTOM_LEFT, 12, -12);
    lbl_eta = make_label(scr_nav, &font_ui_16, COL_FG);
    lv_obj_align(lbl_eta, LV_ALIGN_BOTTOM_RIGHT, -12, -12);
}

static lv_obj_t *make_panel(lv_obj_t *scr, int y, int h)
{
    lv_obj_t *p = lv_obj_create(scr);
    lv_obj_set_size(p, 224, h);
    lv_obj_align(p, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(p, COL_CARD, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(p, 16, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, COL_LINE, 0);
    lv_obj_set_style_pad_all(p, 12, 0);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(p);
    return p;
}

static lv_obj_t *add_metric_row(lv_obj_t *panel, const char *caption, int y)
{
    lv_obj_t *cap = make_label(panel, &font_ui_12, COL_MUTED);
    lv_label_set_text(cap, caption);
    lv_obj_align(cap, LV_ALIGN_TOP_LEFT, 0, y);
    lv_obj_t *val = make_label(panel, &font_ui_16, COL_FG);
    lv_obj_align(val, LV_ALIGN_TOP_RIGHT, 0, y - 2);
    return val;
}

static void build_sens(void)
{
    scr_sens = lv_obj_create(NULL);
    style_screen(scr_sens);
    bind_input(scr_sens);
    lv_obj_t *title = make_label(scr_sens, &font_ui_16, COL_MUTED);
    lv_label_set_text(title, "SENSORER");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_t *panel = make_panel(scr_sens, 42, 196);
    lbl_sens_hr = add_metric_row(panel, "PULS", 4);
    lbl_sens_cad = add_metric_row(panel, "KADENCE", 52);
    lbl_sens_pwr = add_metric_row(panel, "EFFEKT", 100);
    lbl_sens_state = make_label(panel, &font_ui_12, COL_MUTED);
    lv_obj_align(lbl_sens_state, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_obj_t *b = make_btn(scr_sens, "Scan / par", btn_scan_cb);
    lv_obj_set_size(b, 156, 42);
    lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, -14);
}

static void build_set(void)
{
    scr_set = lv_obj_create(NULL);
    style_screen(scr_set);
    bind_input(scr_set);
    lv_obj_t *title = make_label(scr_set, &font_ui_16, COL_MUTED);
    lv_label_set_text(title, "INDSTILLINGER");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_t *panel = make_panel(scr_set, 40, 196);
    lbl_set_light = add_metric_row(panel, "LYS", 0);
    lbl_set_dim = add_metric_row(panel, "DÆMP", 28);
    lbl_set_pause = add_metric_row(panel, "AUTO PAUSE", 56);
    lbl_set_ble = add_metric_row(panel, "BLE", 84);
    lbl_set_batt = add_metric_row(panel, "BATTERI", 112);
    lbl_set_map = add_metric_row(panel, "KORT", 140);
    lv_obj_t *bb = make_btn(scr_set, "Lys", btn_bright_cb);
    lv_obj_set_size(bb, 68, 40);
    lv_obj_align(bb, LV_ALIGN_BOTTOM_LEFT, 10, -14);
    lv_obj_t *bm = make_btn(scr_set, "Kort", btn_map_cb);
    lv_obj_set_size(bm, 68, 40);
    lv_obj_align(bm, LV_ALIGN_BOTTOM_MID, 0, -14);
    lv_obj_t *bw = make_btn(scr_set, "BLE", btn_wake_cb);
    lv_obj_set_size(bw, 68, 40);
    lv_obj_align(bw, LV_ALIGN_BOTTOM_RIGHT, -10, -14);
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

static void refresh_banner(bike_app_t *app, lv_obj_t *icon, bike_turn_t *shown, lv_obj_t *dist, lv_obj_t *street)
{
    char buf[48];
    bike_turn_t turn = app->route.count < 2 ? BIKE_TURN_NONE : app->nav.next_turn;
    if (*shown != turn) {
        draw_turn_icon(icon, turn);
        *shown = turn;
    }
    if (app->route.count < 2) {
        lv_label_set_text(dist, "INGEN RUTE");
        lv_label_set_text(street, "");
        return;
    }
    if (app->nav.off_route) {
        lv_label_set_text(dist, "UDEN FOR RUTE");
        lv_label_set_text(street, "");
        return;
    }
    if (app->nav.next_turn_m >= 1000.0) {
        snprintf(buf, sizeof(buf), "%.1f km", app->nav.next_turn_m / 1000.0);
    } else {
        snprintf(buf, sizeof(buf), "%.0f m", app->nav.next_turn_m);
    }
    lv_label_set_text(dist, buf);
    const char *name = street_for_turn(app);
    lv_label_set_text(street, name != NULL ? name : bike_turn_label(app->nav.next_turn));
}

static bool map_needs_redraw(bike_app_t *app, int zoom)
{
    if (app->route.count != last_route_count || zoom != last_map_zoom) {
        return true;
    }
    if (fabs(app->fix.lat_deg - last_map_lat) > 0.00001 || fabs(app->fix.lon_deg - last_map_lon) > 0.00001) {
        return true;
    }
    if (bike_map_heading_settling()) {
        return true;
    }
    if (g_heading_up && fabsf(app->fix.course_deg - last_map_course) > 0.6f) {
        return true;
    }
    if (!g_heading_up && fabsf(app->fix.course_deg - last_map_course) > 2.0f) {
        return true;
    }
    return false;
}

void bike_ui_refresh(bike_app_t *app)
{
    char buf[64];
    lv_obj_t *want = scr_ride;
    lv_screen_load_anim_t anim = LV_SCR_LOAD_ANIM_MOVE_LEFT;
    if (app->screen == BIKE_SCREEN_NAV) {
        want = scr_nav;
    } else if (app->screen == BIKE_SCREEN_SENSORS) {
        want = scr_sens;
    } else if (app->screen == BIKE_SCREEN_SETTINGS) {
        want = scr_set;
    }
    if (shown_screen != app->screen) {
        set_menu_open(false);
        if (shown_screen == BIKE_SCREEN_COUNT) {
            lv_screen_load(want);
        } else {
            if (app->screen < shown_screen) {
                anim = LV_SCR_LOAD_ANIM_MOVE_RIGHT;
            }
            lv_screen_load_anim(want, anim, 180, 0, false);
        }
        shown_screen = app->screen;
        bike_map_invalidate();
    }

    snprintf(buf, sizeof(buf), "%02d:%02d", app->clock_h, app->clock_m);
    lv_label_set_text(lbl_clock, buf);
#ifdef BIKE_SIM_DEMO
    draw_gps_icon(gps_icon, app->fix.has_fix || !bike_sim_demo_playing());
#else
    draw_gps_icon(gps_icon, app->fix.has_fix);
#endif

    int pct = (int)app->battery_pct;
    if (pct < 0) {
        pct = 0;
    }
    if (pct > 100) {
        pct = 100;
    }
    int fill_w = 2 + (pct * 14) / 100;
    lv_obj_set_width(batt_fill, fill_w);
    lv_obj_set_style_bg_color(batt_fill, pct < 20 ? COL_BAD : COL_OK, 0);

    snprintf(buf, sizeof(buf), "%.1f", app->ride.speed_kmh);
    lv_label_set_text(lbl_speed, buf);
    lv_obj_update_layout(lbl_speed);
    lv_obj_align_to(lbl_unit, lbl_speed, LV_ALIGN_OUT_RIGHT_BOTTOM, 4, -4);
    snprintf(buf, sizeof(buf), "%.2f km", app->ride.distance_m / 1000.0);
    lv_label_set_text(lbl_dist, buf);
    fmt_hms(buf, sizeof(buf), bike_ride_elapsed_s(&app->ride, bike_board_millis()));
    lv_label_set_text(lbl_time, buf);
    if (app->sensors.hr_present) {
        snprintf(buf, sizeof(buf), "%u", app->sensors.heart_rate);
    } else {
        snprintf(buf, sizeof(buf), "--");
    }
    lv_label_set_text(lbl_hr, buf);

    if (app->rec.state == BIKE_REC_RECORDING) {
        lv_obj_clear_flag(rec_dot, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(lbl_rec_state, "REC");
    } else if (app->rec.state == BIKE_REC_PAUSED) {
        lv_obj_add_flag(rec_dot, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(lbl_rec_state, "PAUSE");
        lv_obj_set_style_text_color(lbl_rec_state, COL_MUTED, 0);
    } else {
        lv_obj_add_flag(rec_dot, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(lbl_rec_state, "");
    }

    refresh_banner(app, banner_icon, &shown_turn, lbl_banner_dist, lbl_banner_street);
    refresh_banner(app, nav_icon, &shown_nav_turn, lbl_nav_dist, lbl_nav_street);

    if (app->nav.off_route) {
        lv_label_set_text(lbl_off, "UDEN FOR RUTE");
    } else {
        lv_label_set_text(lbl_off, "");
    }
    snprintf(buf, sizeof(buf), "%.2f km", app->nav.remaining_m / 1000.0);
    lv_label_set_text(lbl_remain, buf);
    snprintf(buf, sizeof(buf), "ETA %lu min", (unsigned long)((app->nav.eta_s + 30) / 60));
    lv_label_set_text(lbl_eta, buf);

    if (app->screen == BIKE_SCREEN_RIDE && map_needs_redraw(app, g_ride_zoom)) {
        bike_map_draw(map_canvas, MAP_RIDE_W, MAP_RIDE_H, app, g_ride_zoom, g_heading_up);
        last_map_lat = app->fix.lat_deg;
        last_map_lon = app->fix.lon_deg;
        last_map_course = app->fix.course_deg;
        last_map_zoom = g_ride_zoom;
        last_route_count = app->route.count;
    } else if (app->screen == BIKE_SCREEN_NAV && map_needs_redraw(app, g_nav_zoom)) {
        bike_map_draw(nav_canvas, MAP_NAV_W, MAP_NAV_H, app, g_nav_zoom, g_heading_up);
        last_map_lat = app->fix.lat_deg;
        last_map_lon = app->fix.lon_deg;
        last_map_course = app->fix.course_deg;
        last_map_zoom = g_nav_zoom;
        last_route_count = app->route.count;
    }

    snprintf(buf, sizeof(buf), "%u bpm", app->sensors.heart_rate);
    lv_label_set_text(lbl_sens_hr, buf);
    snprintf(buf, sizeof(buf), "%u rpm", app->sensors.cadence_rpm);
    lv_label_set_text(lbl_sens_cad, buf);
    snprintf(buf, sizeof(buf), "%u W", app->sensors.power_w);
    lv_label_set_text(lbl_sens_pwr, buf);
    lv_label_set_text(lbl_sens_state, app->sensors.scanning ? "Scanner..." : "Scan for at parre");

    snprintf(buf, sizeof(buf), "%u%%", app->power.backlight);
    lv_label_set_text(lbl_set_light, buf);
    snprintf(buf, sizeof(buf), "%u%%", app->power.dim_backlight);
    lv_label_set_text(lbl_set_dim, buf);
    lv_label_set_text(lbl_set_pause, app->ble.settings.autopause ? "Til" : "Fra");
    lv_label_set_text(lbl_set_ble, app->ble.link_awake ? "Aktiv" : "Slukket");
    snprintf(buf, sizeof(buf), "%d%%", (int)app->battery_pct);
    lv_label_set_text(lbl_set_batt, buf);
    lv_label_set_text(lbl_set_map, g_heading_up ? "KURS" : "NORD");
#ifdef BIKE_SIM_DEMO
    if (demo_lbl) {
        lv_label_set_text(demo_lbl, bike_sim_demo_playing() ? "Stop demo" : "Demo: Aarhus-tur");
    }
#endif
}
