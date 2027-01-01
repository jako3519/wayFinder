#include "bike_ui.h"

#include "bike_board.h"
#include "bike_fonts.h"
#include "bike_geo.h"
#include "bike_roads.h"
#include "bike_tiles.h"

#include "lvgl.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if LV_USE_LODEPNG
#include "draw/lv_draw_buf.h"
#include "libs/lodepng/lodepng.h"
#endif

#define COL_BG lv_color_hex(0x0C1016)
#define COL_BG2 lv_color_hex(0x080B10)
#define COL_PANEL lv_color_hex(0x161D28)
#define COL_FG lv_color_hex(0xF7F8FA)
#define COL_MUTED lv_color_hex(0x8B95A5)
#define COL_OK lv_color_hex(0x7DDB8A)
#define COL_BAD lv_color_hex(0xFF6B6B)
#define COL_HR lv_color_hex(0xE39A9C)
#define COL_ROUTE lv_color_hex(0x9AD4FF)
#define COL_RIDER lv_color_hex(0xF0C43A)
#define COL_BANNER lv_color_hex(0x5B9EC4)
#define COL_LINE lv_color_hex(0x2A3342)

#define MAP_RIDE_W 224
#define MAP_RIDE_H 148
#define MAP_NAV_W 224
#define MAP_NAV_H 214

static bike_app_t *g_app;
static lv_obj_t *scr_ride;
static lv_obj_t *scr_nav;
static lv_obj_t *scr_sens;
static lv_obj_t *scr_set;
static lv_obj_t *ride_menu;

static lv_obj_t *lbl_gps;
static lv_obj_t *lbl_clock;
static lv_obj_t *batt_fill;
static lv_obj_t *lbl_batt;
static lv_obj_t *lbl_speed;
static lv_obj_t *lbl_unit;
static lv_obj_t *lbl_hr;
static lv_obj_t *lbl_dist;
static lv_obj_t *lbl_time;
static lv_obj_t *lbl_rec_state;

static lv_obj_t *banner;
static lv_obj_t *banner_arrow;
static void *banner_arrow_buf;
static lv_obj_t *lbl_banner;
static bike_turn_t shown_turn = BIKE_TURN_ARRIVE;
static lv_obj_t *map_canvas;
static void *map_buf;

static lv_obj_t *nav_banner;
static lv_obj_t *nav_arrow;
static void *nav_arrow_buf;
static lv_obj_t *lbl_nav_banner;
static bike_turn_t shown_nav_turn = BIKE_TURN_ARRIVE;
static lv_obj_t *nav_canvas;
static void *nav_buf;
static lv_obj_t *lbl_remain;
static lv_obj_t *lbl_eta;
static lv_obj_t *lbl_off;

static lv_obj_t *lbl_sens;
static lv_obj_t *lbl_set;

static lv_point_t swipe_start;
static bool swipe_tracking;
static bool menu_open;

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

static void on_gesture(lv_event_t *e)
{
    (void)e;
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
        if (dx < -40) {
            bike_app_next_screen(g_app);
        } else if (dx > 40) {
            bike_app_prev_screen(g_app);
        }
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

static lv_obj_t *make_btn(lv_obj_t *parent, const char *txt, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_bg_color(b, COL_PANEL, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, &font_ui_14, 0);
    lv_obj_set_style_text_color(l, COL_FG, 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    return b;
}

static void add_status_bar(lv_obj_t *scr, lv_obj_t **gps, lv_obj_t **clock, lv_obj_t **fill, lv_obj_t **batt)
{
    *gps = make_label(scr, &font_ui_12, COL_OK);
    lv_label_set_text(*gps, "GPS");
    lv_obj_align(*gps, LV_ALIGN_TOP_LEFT, 10, 7);

    *clock = make_label(scr, &font_ui_14, COL_FG);
    lv_obj_align(*clock, LV_ALIGN_TOP_MID, 0, 6);

    lv_obj_t *body = lv_obj_create(scr);
    lv_obj_set_size(body, 22, 11);
    lv_obj_align(body, LV_ALIGN_TOP_RIGHT, -16, 8);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(body, COL_FG, 0);
    lv_obj_set_style_border_width(body, 1, 0);
    lv_obj_set_style_radius(body, 2, 0);
    lv_obj_set_style_pad_all(body, 1, 0);
    lv_obj_clear_flag(body, LV_OBJ_FLAG_SCROLLABLE);

    *fill = lv_obj_create(body);
    lv_obj_set_size(*fill, 16, 7);
    lv_obj_align(*fill, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(*fill, COL_OK, 0);
    lv_obj_set_style_bg_opa(*fill, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(*fill, 0, 0);
    lv_obj_set_style_radius(*fill, 1, 0);
    lv_obj_set_style_pad_all(*fill, 0, 0);
    lv_obj_clear_flag(*fill, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *nub = lv_obj_create(scr);
    lv_obj_set_size(nub, 2, 5);
    lv_obj_align(nub, LV_ALIGN_TOP_RIGHT, -13, 11);
    lv_obj_set_style_bg_color(nub, COL_FG, 0);
    lv_obj_set_style_bg_opa(nub, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(nub, 0, 0);
    lv_obj_set_style_radius(nub, 1, 0);
    lv_obj_clear_flag(nub, LV_OBJ_FLAG_SCROLLABLE);

    *batt = make_label(scr, &font_ui_12, COL_MUTED);
    lv_obj_align(*batt, LV_ALIGN_TOP_RIGHT, -40, 7);
    lv_obj_add_flag(*batt, LV_OBJ_FLAG_HIDDEN);
}

#define ARROW_PX 26

static void arrow_px(lv_obj_t *canvas, int x, int y)
{
    if (x < 0 || y < 0 || x >= ARROW_PX || y >= ARROW_PX) {
        return;
    }
    lv_canvas_set_px(canvas, x, y, COL_FG, LV_OPA_COVER);
}

static void arrow_line(lv_obj_t *canvas, int x0, int y0, int x1, int y1)
{
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        arrow_px(canvas, x0, y0);
        arrow_px(canvas, x0 + 1, y0);
        arrow_px(canvas, x0, y0 + 1);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void draw_turn_arrow(lv_obj_t *canvas, bike_turn_t turn)
{
    lv_canvas_fill_bg(canvas, COL_BANNER, LV_OPA_TRANSP);
    int cx = 13;
    int cy = 14;
    if (turn == BIKE_TURN_ARRIVE) {
        arrow_line(canvas, 8, 18, 12, 22);
        arrow_line(canvas, 12, 22, 20, 8);
        return;
    }
    if (turn == BIKE_TURN_UTURN) {
        arrow_line(canvas, 18, 8, 18, 16);
        arrow_line(canvas, 18, 16, 8, 16);
        arrow_line(canvas, 8, 16, 8, 8);
        arrow_line(canvas, 8, 8, 5, 12);
        arrow_line(canvas, 8, 8, 11, 12);
        return;
    }
    float ang = -90.0f;
    if (turn == BIKE_TURN_LEFT) {
        ang = 180.0f;
    } else if (turn == BIKE_TURN_RIGHT) {
        ang = 0.0f;
    } else if (turn == BIKE_TURN_SLIGHT_LEFT) {
        ang = -140.0f;
    } else if (turn == BIKE_TURN_SLIGHT_RIGHT) {
        ang = -40.0f;
    }
    float rad = ang * (float)M_PI / 180.0f;
    float c = cosf(rad);
    float s = sinf(rad);
    int x0 = (int)(cx - c * 8.0f);
    int y0 = (int)(cy - s * 8.0f);
    int x1 = (int)(cx + c * 6.0f);
    int y1 = (int)(cy + s * 6.0f);
    arrow_line(canvas, x0, y0, x1, y1);
    int hx1 = (int)(x1 - c * 7.0f - s * 5.0f);
    int hy1 = (int)(y1 - s * 7.0f + c * 5.0f);
    int hx2 = (int)(x1 - c * 7.0f + s * 5.0f);
    int hy2 = (int)(y1 - s * 7.0f - c * 5.0f);
    arrow_line(canvas, x1, y1, hx1, hy1);
    arrow_line(canvas, x1, y1, hx2, hy2);
    (void)cx;
}

static lv_obj_t *make_arrow_canvas(lv_obj_t *parent, void **buf)
{
    uint32_t stride = lv_draw_buf_width_to_stride(ARROW_PX, LV_COLOR_FORMAT_ARGB8888);
    *buf = lv_malloc(stride * ARROW_PX);
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, *buf, ARROW_PX, ARROW_PX, LV_COLOR_FORMAT_ARGB8888);
    lv_obj_align(canvas, LV_ALIGN_LEFT_MID, 6, 0);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    return canvas;
}

static lv_obj_t *make_banner(lv_obj_t *parent, lv_obj_t **arrow, void **arrow_buf, lv_obj_t **label, int y)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_set_size(b, 228, 34);
    lv_obj_align(b, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(b, COL_BANNER, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_70, 0);
    lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);

    *arrow = make_arrow_canvas(b, arrow_buf);
    draw_turn_arrow(*arrow, BIKE_TURN_NONE);
    lv_obj_add_flag(*arrow, LV_OBJ_FLAG_HIDDEN);

    *label = make_label(b, &font_ui_12, COL_FG);
    lv_label_set_text(*label, "INGEN RUTE");
    lv_label_set_long_mode(*label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(*label, 216);
    lv_obj_set_style_text_align(*label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(*label, LV_ALIGN_CENTER, 0, 0);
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
    /* The recorded track can sit beside the road. Look a little past the turn. */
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
    lv_obj_set_size(ride_menu, 240, 118);
    lv_obj_align(ride_menu, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(ride_menu, lv_color_hex(0x151C28), 0);
    lv_obj_set_style_bg_opa(ride_menu, LV_OPA_90, 0);
    lv_obj_set_style_radius(ride_menu, 16, 0);
    lv_obj_set_style_border_width(ride_menu, 0, 0);
    lv_obj_set_style_pad_all(ride_menu, 0, 0);
    lv_obj_clear_flag(ride_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ride_menu, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *hint = make_label(ride_menu, &font_ui_12, COL_MUTED);
    lv_label_set_text(hint, "TUR");
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 8);

    lv_obj_t *b1 = make_btn(ride_menu, "REC", btn_rec_cb);
    lv_obj_set_size(b1, 68, 40);
    lv_obj_align(b1, LV_ALIGN_BOTTOM_LEFT, 10, -12);
    lv_obj_t *b2 = make_btn(ride_menu, "PAUSE", btn_pause_cb);
    lv_obj_set_size(b2, 76, 40);
    lv_obj_align(b2, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_t *b3 = make_btn(ride_menu, "LAP", btn_lap_cb);
    lv_obj_set_size(b3, 68, 40);
    lv_obj_align(b3, LV_ALIGN_BOTTOM_RIGHT, -10, -12);

    lv_obj_t *close = make_btn(ride_menu, "Luk", btn_close_menu_cb);
    lv_obj_set_size(close, 52, 24);
    lv_obj_align(close, LV_ALIGN_TOP_RIGHT, -8, 6);
}

static void build_ride(void)
{
    scr_ride = lv_obj_create(NULL);
    style_screen(scr_ride);
    bind_input(scr_ride);
    add_status_bar(scr_ride, &lbl_gps, &lbl_clock, &batt_fill, &lbl_batt);

    map_buf = lv_malloc(lv_draw_buf_width_to_stride(MAP_RIDE_W, LV_COLOR_FORMAT_NATIVE) * MAP_RIDE_H);
    map_canvas = lv_canvas_create(scr_ride);
    lv_canvas_set_buffer(map_canvas, map_buf, MAP_RIDE_W, MAP_RIDE_H, LV_COLOR_FORMAT_NATIVE);
    lv_obj_align(map_canvas, LV_ALIGN_TOP_MID, 0, 28);
    lv_obj_set_style_radius(map_canvas, 16, 0);
    lv_obj_set_style_clip_corner(map_canvas, true, 0);
    lv_obj_set_style_border_width(map_canvas, 1, 0);
    lv_obj_set_style_border_color(map_canvas, COL_LINE, 0);

    banner = make_banner(scr_ride, &banner_arrow, &banner_arrow_buf, &lbl_banner, 34);

    lv_obj_t *fart = make_label(scr_ride, &font_ui_12, COL_MUTED);
    lv_label_set_text(fart, "FART");
    lv_obj_align(fart, LV_ALIGN_TOP_LEFT, 14, 184);

    lbl_speed = make_label(scr_ride, &font_num_64, COL_FG);
    lv_obj_align(lbl_speed, LV_ALIGN_TOP_LEFT, 10, 190);

    lbl_unit = make_label(scr_ride, &font_ui_14, COL_MUTED);
    lv_label_set_text(lbl_unit, "km/t");
    lv_obj_align(lbl_unit, LV_ALIGN_TOP_LEFT, 148, 228);

    lv_obj_t *puls = make_label(scr_ride, &font_ui_12, COL_MUTED);
    lv_label_set_text(puls, "PULS");
    lv_obj_align(puls, LV_ALIGN_TOP_RIGHT, -16, 184);

    lbl_hr = make_label(scr_ride, &font_num_28, COL_HR);
    lv_obj_align(lbl_hr, LV_ALIGN_TOP_RIGHT, -16, 202);

    lv_obj_t *div = lv_obj_create(scr_ride);
    lv_obj_set_size(div, 212, 1);
    lv_obj_align(div, LV_ALIGN_TOP_MID, 0, 262);
    lv_obj_set_style_bg_color(div, COL_LINE, 0);
    lv_obj_set_style_bg_opa(div, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(div, 0, 0);
    lv_obj_clear_flag(div, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *dist_l = make_label(scr_ride, &font_ui_12, COL_MUTED);
    lv_label_set_text(dist_l, "DISTANCE");
    lv_obj_align(dist_l, LV_ALIGN_TOP_LEFT, 14, 270);
    lbl_dist = make_label(scr_ride, &font_ui_22, COL_FG);
    lv_obj_align(lbl_dist, LV_ALIGN_TOP_LEFT, 14, 286);

    lv_obj_t *tid_l = make_label(scr_ride, &font_ui_12, COL_MUTED);
    lv_label_set_text(tid_l, "TID");
    lv_obj_align(tid_l, LV_ALIGN_TOP_RIGHT, -16, 270);
    lbl_time = make_label(scr_ride, &font_ui_22, COL_FG);
    lv_obj_align(lbl_time, LV_ALIGN_TOP_RIGHT, -14, 286);

    lbl_rec_state = make_label(scr_ride, &font_ui_12, COL_RIDER);
    lv_obj_align(lbl_rec_state, LV_ALIGN_TOP_MID, 0, 292);

    build_ride_menu();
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

static void draw_rider(lv_layer_t *layer, int cx, int cy, float course_deg)
{
    float rad = course_deg * (float)M_PI / 180.0f;
    float s = sinf(rad);
    float c = cosf(rad);
    lv_draw_triangle_dsc_t tri;
    lv_draw_triangle_dsc_init(&tri);
    tri.color = COL_RIDER;
    tri.opa = LV_OPA_COVER;
    /* Tip points along the course. Map is north-up. */
    tri.p[0].x = (lv_value_precise_t)(cx + s * 9.0f);
    tri.p[0].y = (lv_value_precise_t)(cy - c * 9.0f);
    tri.p[1].x = (lv_value_precise_t)(cx - c * 6.0f - s * 5.0f);
    tri.p[1].y = (lv_value_precise_t)(cy - s * 6.0f + c * 5.0f);
    tri.p[2].x = (lv_value_precise_t)(cx + c * 6.0f - s * 5.0f);
    tri.p[2].y = (lv_value_precise_t)(cy + s * 6.0f + c * 5.0f);
    lv_draw_triangle(layer, &tri);
}

static void draw_map_on(lv_obj_t *canvas, int mw, int mh, bike_app_t *app)
{
    if (canvas == NULL) {
        return;
    }
    lv_canvas_fill_bg(canvas, lv_color_hex(0x152033), LV_OPA_COVER);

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
                    /* Darken the offline map toward the navy ride-screen palette. */
                    int y = (p[0] * 3 + p[1] * 6 + p[2]) / 10;
                    uint8_t nr = (uint8_t)(12 + y * 34 / 100);
                    uint8_t ng = (uint8_t)(18 + y * 42 / 100);
                    uint8_t nb = (uint8_t)(30 + y * 52 / 100);
                    lv_canvas_set_px(canvas, dx, dy, lv_color_make(nr, ng, nb), LV_OPA_COVER);
                }
            }
        }
    }

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    if (app->route.count >= 2) {
        lv_draw_line_dsc_t line;
        lv_draw_line_dsc_init(&line);
        line.color = COL_ROUTE;
        line.width = 6;
        line.opa = LV_OPA_COVER;
        line.round_start = 1;
        line.round_end = 1;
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
    draw_rider(&layer, mw / 2, mh / 2, app->fix.course_deg);
    lv_canvas_finish_layer(canvas, &layer);
}

static void build_nav(void)
{
    scr_nav = lv_obj_create(NULL);
    style_screen(scr_nav);
    bind_input(scr_nav);

    lv_obj_t *gps = make_label(scr_nav, &font_ui_12, COL_OK);
    lv_label_set_text(gps, "NAVIGATION");
    lv_obj_align(gps, LV_ALIGN_TOP_LEFT, 10, 7);

    nav_buf = lv_malloc(lv_draw_buf_width_to_stride(MAP_NAV_W, LV_COLOR_FORMAT_NATIVE) * MAP_NAV_H);
    nav_canvas = lv_canvas_create(scr_nav);
    lv_canvas_set_buffer(nav_canvas, nav_buf, MAP_NAV_W, MAP_NAV_H, LV_COLOR_FORMAT_NATIVE);
    lv_obj_align(nav_canvas, LV_ALIGN_TOP_MID, 0, 28);
    lv_obj_set_style_radius(nav_canvas, 16, 0);
    lv_obj_set_style_clip_corner(nav_canvas, true, 0);
    lv_obj_set_style_border_width(nav_canvas, 1, 0);
    lv_obj_set_style_border_color(nav_canvas, COL_LINE, 0);

    nav_banner = make_banner(scr_nav, &nav_arrow, &nav_arrow_buf, &lbl_nav_banner, 34);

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
    lv_obj_set_size(p, 220, h);
    lv_obj_align(p, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(p, COL_PANEL, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(p, 14, 0);
    lv_obj_set_style_border_width(p, 0, 0);
    lv_obj_set_style_pad_all(p, 12, 0);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    return p;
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
    lbl_sens = make_label(panel, &font_ui_14, COL_FG);
    lv_obj_set_width(lbl_sens, 196);
    lv_label_set_long_mode(lbl_sens, LV_LABEL_LONG_WRAP);
    lv_obj_align(lbl_sens, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_t *b = make_btn(scr_sens, "Scan / par", btn_scan_cb);
    lv_obj_set_size(b, 148, 40);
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
    lv_obj_t *panel = make_panel(scr_set, 42, 188);
    lbl_set = make_label(panel, &font_ui_14, COL_FG);
    lv_obj_set_width(lbl_set, 196);
    lv_label_set_long_mode(lbl_set, LV_LABEL_LONG_WRAP);
    lv_obj_align(lbl_set, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_t *bb = make_btn(scr_set, "Lys", btn_bright_cb);
    lv_obj_set_size(bb, 100, 40);
    lv_obj_align(bb, LV_ALIGN_BOTTOM_LEFT, 12, -16);
    lv_obj_t *bw = make_btn(scr_set, "BLE", btn_wake_cb);
    lv_obj_set_size(bw, 100, 40);
    lv_obj_align(bw, LV_ALIGN_BOTTOM_RIGHT, -12, -16);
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

static void refresh_banner(bike_app_t *app, lv_obj_t *arrow, bike_turn_t *shown, lv_obj_t *label)
{
    char buf[96];
    bike_turn_t turn = app->route.count < 2 ? BIKE_TURN_NONE : app->nav.next_turn;
    if (*shown != turn) {
        draw_turn_arrow(arrow, turn);
        *shown = turn;
    }
    if (app->route.count < 2) {
        lv_label_set_text(label, "INGEN RUTE");
        return;
    }
    if (app->nav.off_route) {
        lv_label_set_text(label, "UDEN FOR RUTE");
        return;
    }
    const char *street = street_for_turn(app);
    const char *where = street != NULL ? street : bike_turn_label(app->nav.next_turn);
    const char *arrow_txt = "->";
    if (app->nav.next_turn == BIKE_TURN_LEFT || app->nav.next_turn == BIKE_TURN_SLIGHT_LEFT) {
        arrow_txt = "<-";
    } else if (app->nav.next_turn == BIKE_TURN_UTURN) {
        arrow_txt = "U";
    }
    if (app->nav.next_turn_m >= 1000.0) {
        snprintf(buf, sizeof(buf), "OM %.1f km %s %s", app->nav.next_turn_m / 1000.0, arrow_txt, where);
    } else {
        snprintf(buf, sizeof(buf), "OM %.0f m %s %s", app->nav.next_turn_m, arrow_txt, where);
    }
    lv_label_set_text(label, buf);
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
        set_menu_open(false);
        lv_screen_load(want);
    }

    snprintf(buf, sizeof(buf), "%02d:%02d", app->clock_h, app->clock_m);
    lv_label_set_text(lbl_clock, buf);
    lv_label_set_text(lbl_gps, app->fix.has_fix ? "GPS" : "GPS --");
    lv_obj_set_style_text_color(lbl_gps, app->fix.has_fix ? COL_OK : COL_BAD, 0);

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
    snprintf(buf, sizeof(buf), "%d%%", pct);
    lv_label_set_text(lbl_batt, buf);

    snprintf(buf, sizeof(buf), "%.1f", app->ride.speed_kmh);
    lv_label_set_text(lbl_speed, buf);
    lv_obj_update_layout(lbl_speed);
    lv_obj_align(lbl_unit, LV_ALIGN_TOP_LEFT, 12 + lv_obj_get_width(lbl_speed) + 4, 230);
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
        lv_label_set_text(lbl_rec_state, "REC");
    } else if (app->rec.state == BIKE_REC_PAUSED) {
        lv_label_set_text(lbl_rec_state, "PAUSE");
    } else {
        lv_label_set_text(lbl_rec_state, "");
    }

    refresh_banner(app, banner_arrow, &shown_turn, lbl_banner);
    refresh_banner(app, nav_arrow, &shown_nav_turn, lbl_nav_banner);

    if (app->nav.off_route) {
        lv_label_set_text(lbl_off, "UDEN FOR RUTE");
    } else {
        lv_label_set_text(lbl_off, "");
    }
    snprintf(buf, sizeof(buf), "%.2f km", app->nav.remaining_m / 1000.0);
    lv_label_set_text(lbl_remain, buf);
    snprintf(buf, sizeof(buf), "ETA %lu min", (unsigned long)((app->nav.eta_s + 30) / 60));
    lv_label_set_text(lbl_eta, buf);

    if (app->screen == BIKE_SCREEN_RIDE) {
        draw_map_on(map_canvas, MAP_RIDE_W, MAP_RIDE_H, app);
    } else if (app->screen == BIKE_SCREEN_NAV) {
        draw_map_on(nav_canvas, MAP_NAV_W, MAP_NAV_H, app);
    }

    snprintf(buf, sizeof(buf),
             "PULS  %u bpm\n%s\n\nKADENCE  %u rpm\n%s\n\nEFFEKT  %u W\n%s\n\n%s",
             app->sensors.heart_rate, app->sensors.hr_present ? app->sensors.hr_name : "Ikke parret",
             app->sensors.cadence_rpm, app->sensors.csc_present ? app->sensors.csc_name : "Ikke parret",
             app->sensors.power_w, app->sensors.power_present ? app->sensors.power_name : "Ikke parret",
             app->sensors.scanning ? "Scanner..." : "Scan for at parre");
    lv_label_set_text(lbl_sens, buf);

    snprintf(buf, sizeof(buf),
             "LYS  %u%%\nDÆMP  %u%%\nAUTO PAUSE  %s\nBLE  %s\nBATTERI  %d%%\n\nStryg op på turen\nfor REC, PAUSE og LAP.",
             app->power.backlight, app->power.dim_backlight, app->ble.settings.autopause ? "til" : "fra",
             app->ble.link_awake ? "aktiv" : "slukket", (int)app->battery_pct);
    lv_label_set_text(lbl_set, buf);
}
