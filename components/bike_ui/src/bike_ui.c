#include "bike_ui.h"

#include "bike_board.h"
#include "bike_fields.h"
#include "bike_fonts.h"
#include "bike_geo.h"
#include "bike_map.h"
#include "bike_roads.h"
#include "bike_theme.h"
#include "bike_tiles.h"

#include "lvgl.h"

#ifdef BIKE_SIM_DEMO
#include "board_sim.h"
#endif

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAP_RIDE_W BIKE_MAP_RIDE_W
#define MAP_NAV_W BIKE_MAP_NAV_W
#define MAP_NAV_H BIKE_MAP_NAV_H
#define GPS_PX BIKE_GPS_PX
#define BANNER_ICON BIKE_BANNER_ICON
#define BANNER_H BIKE_BANNER_H

static bike_app_t *g_app;
static lv_obj_t *scr_ride;
static lv_obj_t *scr_nav;
static lv_obj_t *scr_sens;
static lv_obj_t *scr_set;
static lv_obj_t *ride_menu;
static lv_obj_t *field_picker;
static lv_obj_t *fields_page;
#ifdef BIKE_SIM_DEMO
static lv_obj_t *demo_btn;
static lv_obj_t *demo_lbl;
#endif

static lv_obj_t *gps_icon;
static void *gps_icon_buf;
static lv_obj_t *lbl_clock;
static lv_obj_t *batt_body;
static lv_obj_t *batt_fill;
static lv_obj_t *batt_nub;
static lv_obj_t *lbl_menu_stats;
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
static int map_ride_h = 124;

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
static lv_obj_t *lbl_set_layout;

static lv_obj_t *slot_box[BIKE_FIELD_SLOTS];
static lv_obj_t *slot_cap[BIKE_FIELD_SLOTS];
static lv_obj_t *slot_val[BIKE_FIELD_SLOTS];
static lv_obj_t *slot_unit[BIKE_FIELD_SLOTS];
static lv_obj_t *metrics;
static lv_obj_t *tur_btn;
static uint8_t shown_layout;
static uint8_t shown_slots[BIKE_FIELD_SLOTS];
static int picker_slot = -1;
static bool fields_page_open;
static bool ignore_release;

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

static void persist_ui(void)
{
    uint8_t packed[BIKE_UI_CONFIG_BYTES];
    if (g_app == NULL) {
        return;
    }
    g_app->ui.heading_up = g_heading_up ? 1 : 0;
    if (bike_ui_config_pack(&g_app->ui, packed, sizeof(packed)) == BIKE_UI_CONFIG_BYTES) {
        bike_board_config_save(packed, BIKE_UI_CONFIG_BYTES);
    }
}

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
        lv_obj_set_y(ride_menu, 320);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, ride_menu);
        lv_anim_set_values(&a, 320, 164);
        lv_anim_set_duration(&a, 180);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
        lv_anim_start(&a);
    } else {
        lv_obj_add_flag(ride_menu, LV_OBJ_FLAG_HIDDEN);
    }
}

void bike_ui_set_ride_menu(bool open)
{
    set_menu_open(open);
}

static void set_picker_open(bool open)
{
    if (field_picker == NULL) {
        return;
    }
    if (open) {
        lv_obj_clear_flag(field_picker, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(field_picker);
    } else {
        lv_obj_add_flag(field_picker, LV_OBJ_FLAG_HIDDEN);
        picker_slot = -1;
    }
}

static void set_fields_page(bool open);

void bike_ui_set_fields_page(bool open)
{
    set_fields_page(open);
}

static void layout_ride_fields(void);
static void fit_slot_value(int i);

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
        ignore_release = false;
        bike_power_activity(&g_app->power, bike_board_millis());
    } else if (code == LV_EVENT_RELEASED && swipe_tracking) {
        int dx = p.x - swipe_start.x;
        int dy = p.y - swipe_start.y;
        swipe_tracking = false;
        if (ignore_release) {
            ignore_release = false;
            return;
        }
        if (field_picker && !lv_obj_has_flag(field_picker, LV_OBJ_FLAG_HIDDEN)) {
            return;
        }
        if (fields_page_open) {
            return;
        }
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
        if (abs(dx) < 12 && abs(dy) < 12 && g_app->screen == BIKE_SCREEN_RIDE && p.y > 24 &&
            p.y < 24 + map_ride_h) {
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

static void btn_open_menu_cb(lv_event_t *e)
{
    (void)e;
    set_menu_open(true);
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
    persist_ui();
    bike_map_invalidate();
    if (g_app) {
        bike_power_activity(&g_app->power, bike_board_millis());
    }
}

static void btn_fields_cb(lv_event_t *e)
{
    (void)e;
    set_fields_page(true);
}

static void btn_fields_back_cb(lv_event_t *e)
{
    (void)e;
    set_fields_page(false);
}

static void btn_layout_cb(lv_event_t *e)
{
    uint8_t layout = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    if (g_app == NULL) {
        return;
    }
    bike_ui_config_set_layout(&g_app->ui, layout);
    persist_ui();
    layout_ride_fields();
    if (lbl_set_layout) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%u", g_app->ui.layout);
        lv_label_set_text(lbl_set_layout, buf);
    }
}

static lv_obj_t *make_btn(lv_obj_t *parent, const char *txt, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_bg_color(b, COL_CARD2, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_80, 0);
    lv_obj_set_style_radius(b, BIKE_BTN_RADIUS, 0);
    lv_obj_set_style_border_width(b, 0, 0);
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

static void downsample_icon(lv_obj_t *canvas, int px, int src_px, const uint8_t *hi, lv_color_t color)
{
    lv_canvas_fill_bg(canvas, color, LV_OPA_TRANSP);
    lv_color32_t c32 = lv_color_to_32(color, LV_OPA_COVER);
    int side = src_px * ICON_SS;
    for (int y = 0; y < px; y++) {
        for (int x = 0; x < px; x++) {
            int sum = 0;
            int n = 0;
            int x0 = x * src_px / px;
            int x1 = (x + 1) * src_px / px;
            int y0 = y * src_px / px;
            int y1 = (y + 1) * src_px / px;
            if (x1 <= x0) {
                x1 = x0 + 1;
            }
            if (y1 <= y0) {
                y1 = y0 + 1;
            }
            for (int sy = y0; sy < y1; sy++) {
                for (int sx = x0; sx < x1; sx++) {
                    for (int oy = 0; oy < ICON_SS; oy++) {
                        for (int ox = 0; ox < ICON_SS; ox++) {
                            sum += hi[((sy * ICON_SS + oy) * side + (sx * ICON_SS + ox)) * 4 + 3];
                            n++;
                        }
                    }
                }
            }
            uint8_t a = n ? (uint8_t)(sum / n) : 0;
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
    float w = 7.6f;
    float cx = side * 0.50f;
    float s = (float)side / 128.0f;
    if (turn == BIKE_TURN_ARRIVE) {
        hi_line(hi, side, 28 * s, 70 * s, 52 * s, 94 * s, w);
        hi_line(hi, side, 52 * s, 94 * s, 102 * s, 36 * s, w);
    } else if (turn == BIKE_TURN_UTURN) {
        hi_line(hi, side, 84 * s, 112 * s, 84 * s, 52 * s, w);
        hi_arc(hi, side, 64 * s, 52 * s, 20 * s, 0.0f, -(float)M_PI, w);
        hi_line(hi, side, 44 * s, 52 * s, 44 * s, 86 * s, w);
        hi_head(hi, side, 44 * s, 96 * s, 1.5708f, 16 * s, w);
    } else if (turn == BIKE_TURN_ROUNDABOUT) {
        hi_arc(hi, side, cx, 62 * s, 24 * s, 0.55f, 5.55f, w);
        hi_line(hi, side, cx, 112 * s, cx, 86 * s, w);
        hi_line(hi, side, cx + 16 * s, 46 * s, cx + 30 * s, 32 * s, w);
        hi_head(hi, side, cx + 34 * s, 28 * s, -0.78f, 14 * s, w);
    } else if (turn == BIKE_TURN_NONE) {
        hi_line(hi, side, cx, 112 * s, cx, 34 * s, w);
        hi_head(hi, side, cx, 26 * s, -1.5708f, 16 * s, w);
    } else if (turn == BIKE_TURN_LEFT) {
        hi_line(hi, side, 78 * s, 112 * s, 78 * s, 58 * s, w);
        hi_line(hi, side, 78 * s, 58 * s, 34 * s, 58 * s, w);
        hi_head(hi, side, 26 * s, 58 * s, 3.1416f, 16 * s, w);
    } else if (turn == BIKE_TURN_RIGHT) {
        hi_line(hi, side, 50 * s, 112 * s, 50 * s, 58 * s, w);
        hi_line(hi, side, 50 * s, 58 * s, 94 * s, 58 * s, w);
        hi_head(hi, side, 102 * s, 58 * s, 0.0f, 16 * s, w);
    } else if (turn == BIKE_TURN_SLIGHT_LEFT) {
        hi_line(hi, side, 78 * s, 114 * s, 78 * s, 70 * s, w);
        hi_line(hi, side, 78 * s, 70 * s, 40 * s, 34 * s, w);
        hi_head(hi, side, 32 * s, 26 * s, -2.40f, 16 * s, w);
    } else if (turn == BIKE_TURN_SLIGHT_RIGHT) {
        hi_line(hi, side, 50 * s, 114 * s, 50 * s, 70 * s, w);
        hi_line(hi, side, 50 * s, 70 * s, 88 * s, 34 * s, w);
        hi_head(hi, side, 96 * s, 26 * s, -0.74f, 16 * s, w);
    } else if (turn == BIKE_TURN_SHARP_LEFT) {
        hi_line(hi, side, 84 * s, 114 * s, 84 * s, 48 * s, w);
        hi_line(hi, side, 84 * s, 48 * s, 40 * s, 86 * s, w);
        hi_head(hi, side, 32 * s, 94 * s, 2.40f, 16 * s, w);
    } else {
        hi_line(hi, side, 44 * s, 114 * s, 44 * s, 48 * s, w);
        hi_line(hi, side, 44 * s, 48 * s, 88 * s, 86 * s, w);
        hi_head(hi, side, 96 * s, 94 * s, 0.74f, 16 * s, w);
    }
    downsample_icon(canvas, px, px, hi, COL_FG);
    lv_free(hi);
}

static uint8_t wifi_bars(bool has_fix, uint8_t satellites)
{
    if (!has_fix) {
        return 0;
    }
    if (satellites >= 8) {
        return 3;
    }
    if (satellites >= 5) {
        return 2;
    }
    return 1;
}

static float wifi_arc_cover(float x, float y, float cx, float cy, float r, float half_w, float a0, float a1)
{
    float dx = x - cx;
    float dy = y - cy;
    float d = hypotf(dx, dy);
    float ang = atan2f(dy, dx);
    float radial = half_w + 0.45f - fabsf(d - r);
    if (radial <= 0.0f) {
        return 0.0f;
    }
    if (radial > 1.0f) {
        radial = 1.0f;
    }
    if (ang >= a0 && ang <= a1) {
        return radial;
    }
    float ex0 = cx + cosf(a0) * r;
    float ey0 = cy + sinf(a0) * r;
    float ex1 = cx + cosf(a1) * r;
    float ey1 = cy + sinf(a1) * r;
    float c0 = half_w + 0.45f - hypotf(x - ex0, y - ey0);
    float c1 = half_w + 0.45f - hypotf(x - ex1, y - ey1);
    float cap = c0 > c1 ? c0 : c1;
    if (cap <= 0.0f) {
        return 0.0f;
    }
    return cap > 1.0f ? 1.0f : cap;
}

static void draw_wifi_icon(lv_obj_t *canvas, uint8_t bars)
{
    const int px = GPS_PX;
    const int ss = 6;
    const float cx = 7.5f;
    const float cy = 13.15f;
    const float half_w = 0.52f;
    static const float radii[3] = {2.55f, 4.55f, 6.55f};
    const float a0 = -2.28f;
    const float a1 = -0.86f;
    lv_color_t ink = bars > 0 ? lv_color_hex(BIKE_HEX_WIFI) : lv_color_hex(BIKE_HEX_GHOST);
    lv_canvas_fill_bg(canvas, ink, LV_OPA_TRANSP);
    lv_color32_t c32 = lv_color_to_32(ink, LV_OPA_COVER);

    for (int y = 0; y < px; y++) {
        for (int x = 0; x < px; x++) {
            float acc = 0.0f;
            for (int oy = 0; oy < ss; oy++) {
                for (int ox = 0; ox < ss; ox++) {
                    float sx = (float)x + ((float)ox + 0.5f) / (float)ss;
                    float sy = (float)y + ((float)oy + 0.5f) / (float)ss;
                    float cover = 0.0f;
                    float dd = hypotf(sx - cx, sy - cy);
                    float dot = 1.05f + 0.4f - dd;
                    if (dot > 0.0f) {
                        cover = (dot > 1.0f ? 1.0f : dot) * (bars > 0 ? 0.95f : 0.40f);
                    }
                    for (int i = 0; i < 3; i++) {
                        float a = wifi_arc_cover(sx, sy, cx, cy, radii[i], half_w, a0, a1);
                        a *= (bars > i) ? 0.95f : 0.22f;
                        if (a > cover) {
                            cover = a;
                        }
                    }
                    acc += cover;
                }
            }
            uint8_t alpha = (uint8_t)(acc * 255.0f / (float)(ss * ss));
            if (alpha) {
                lv_canvas_set_px(canvas, x, y, lv_color_make(c32.red, c32.green, c32.blue), alpha);
            }
        }
    }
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
    gps_icon = make_icon_canvas(scr, &gps_icon_buf, GPS_PX);
    lv_obj_align(gps_icon, LV_ALIGN_TOP_LEFT, 6, 3);
    draw_wifi_icon(gps_icon, 3);

    lbl_clock = make_label(scr, &font_ui_12, COL_MUTED);
    lv_obj_align(lbl_clock, LV_ALIGN_TOP_MID, 0, 5);

    batt_body = lv_obj_create(scr);
    lv_obj_set_size(batt_body, 16, 8);
    lv_obj_align(batt_body, LV_ALIGN_TOP_RIGHT, -10, 7);
    lv_obj_set_style_bg_opa(batt_body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(batt_body, COL_GHOST, 0);
    lv_obj_set_style_border_width(batt_body, 1, 0);
    lv_obj_set_style_radius(batt_body, 2, 0);
    lv_obj_set_style_pad_all(batt_body, 1, 0);
    lv_obj_clear_flag(batt_body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(batt_body, LV_OBJ_FLAG_CLICKABLE);

    batt_fill = lv_obj_create(batt_body);
    lv_obj_set_size(batt_fill, 11, 4);
    lv_obj_align(batt_fill, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(batt_fill, COL_GHOST, 0);
    lv_obj_set_style_bg_opa(batt_fill, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(batt_fill, 0, 0);
    lv_obj_set_style_radius(batt_fill, 1, 0);
    lv_obj_set_style_pad_all(batt_fill, 0, 0);
    lv_obj_clear_flag(batt_fill, LV_OBJ_FLAG_SCROLLABLE);

    batt_nub = lv_obj_create(scr);
    lv_obj_set_size(batt_nub, 2, 4);
    lv_obj_align(batt_nub, LV_ALIGN_TOP_RIGHT, -7, 9);
    lv_obj_set_style_bg_color(batt_nub, COL_GHOST, 0);
    lv_obj_set_style_bg_opa(batt_nub, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(batt_nub, 0, 0);
    lv_obj_set_style_radius(batt_nub, 1, 0);
    lv_obj_clear_flag(batt_nub, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(batt_nub, LV_OBJ_FLAG_CLICKABLE);
}

static lv_obj_t *make_banner(lv_obj_t *parent, lv_obj_t **icon, void **icon_buf, lv_obj_t **dist, lv_obj_t **street,
                             int y)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_set_size(b, BIKE_BANNER_W, BANNER_H);
    lv_obj_align(b, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(b, lv_color_hex(BIKE_HEX_BANNER), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_80, 0);
    lv_obj_set_style_radius(b, BIKE_BANNER_RADIUS, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_clip_corner(b, true, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(b);

    *icon = make_icon_canvas(b, icon_buf, BANNER_ICON);
    lv_obj_align(*icon, LV_ALIGN_LEFT_MID, 8, 0);
    draw_turn_icon(*icon, BIKE_TURN_NONE);

    *dist = make_label(b, BIKE_FONT_BANNER, COL_FG);
    lv_label_set_text(*dist, "INGEN RUTE");
    lv_label_set_long_mode(*dist, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(*dist, 164);
    lv_obj_set_height(*dist, 22);
    lv_obj_align(*dist, LV_ALIGN_TOP_LEFT, 44, 6);

    *street = make_label(b, BIKE_FONT_CAPTION, lv_color_hex(BIKE_HEX_BANNER_STREET));
    lv_label_set_text(*street, "");
    lv_label_set_long_mode(*street, LV_LABEL_LONG_DOT);
    lv_obj_set_width(*street, 164);
    lv_obj_set_height(*street, 16);
    lv_obj_align(*street, LV_ALIGN_BOTTOM_LEFT, 44, -7);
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

static void picker_choice_cb(lv_event_t *e)
{
    uint8_t id = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    if (g_app == NULL || picker_slot < 0 || picker_slot >= BIKE_FIELD_SLOTS) {
        set_picker_open(false);
        return;
    }
    g_app->ui.slot[picker_slot] = id;
    persist_ui();
    layout_ride_fields();
    set_picker_open(false);
}

static void slot_long_cb(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_active();
    lv_point_t p = swipe_start;
    if (indev) {
        lv_indev_get_point(indev, &p);
    }
    if (abs(p.x - swipe_start.x) > 10 || abs(p.y - swipe_start.y) > 10) {
        return;
    }
    int slot = (int)(intptr_t)lv_event_get_user_data(e);
    ignore_release = true;
    picker_slot = slot;
    set_picker_open(true);
}

static void build_picker(lv_obj_t *parent)
{
    field_picker = lv_obj_create(parent);
    lv_obj_set_size(field_picker, 240, 320);
    lv_obj_align(field_picker, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(field_picker, COL_BG, 0);
    lv_obj_set_style_bg_opa(field_picker, LV_OPA_90, 0);
    lv_obj_set_style_border_width(field_picker, 0, 0);
    lv_obj_set_style_pad_all(field_picker, 10, 0);
    lv_obj_set_style_radius(field_picker, 0, 0);
    lv_obj_add_flag(field_picker, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(field_picker, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = make_label(field_picker, &font_ui_14, COL_MUTED);
    lv_label_set_text(title, "VÆLG DATAFELT");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 4);

    for (int i = 0; i < BIKE_FIELD_COUNT; i++) {
        lv_obj_t *b = make_btn(field_picker, bike_field_caption((uint8_t)i), picker_choice_cb);
        lv_obj_set_size(b, 210, 28);
        lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 28 + i * 32);
        lv_obj_add_event_cb(b, picker_choice_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        /* make_btn already adds CLICKED without user data; replace by storing id on the button. */
        lv_obj_set_user_data(b, (void *)(uintptr_t)i);
    }
}

static void picker_btn_cb(lv_event_t *e)
{
    lv_obj_t *b = lv_event_get_target(e);
    uint8_t id = (uint8_t)(uintptr_t)lv_obj_get_user_data(b);
    if (g_app && picker_slot >= 0 && picker_slot < BIKE_FIELD_SLOTS) {
        g_app->ui.slot[picker_slot] = id;
        persist_ui();
        layout_ride_fields();
    }
    set_picker_open(false);
}

static void layout_ride_fields(void)
{
    if (g_app == NULL || metrics == NULL) {
        return;
    }
    uint8_t layout = g_app->ui.layout;
    if (layout != 2 && layout != 4 && layout != 6) {
        layout = 6;
    }
    int cols = layout == 2 ? 1 : 2;
    int rows = layout / cols;
    map_ride_h = layout == 2 ? 150 : layout == 4 ? 132 : 112;
    int top = 24 + map_ride_h + 6;
    int area_h = 320 - top;
    lv_obj_set_size(map_canvas, MAP_RIDE_W, map_ride_h);
    lv_obj_align(map_canvas, LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_set_size(metrics, 240, area_h);
    lv_obj_align(metrics, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_align(banner, LV_ALIGN_TOP_MID, 0, 28);

    int gap = 6;
    int slot_w = (224 - gap * (cols - 1)) / cols;
    int usable = area_h - 28;
    int slot_h = (usable - gap * (rows - 1)) / rows;
    int first_h = slot_h;
    if (layout == 6) {
        first_h = slot_h + 10;
        slot_h = (usable - first_h - gap * 2) / 2;
    }
    if (slot_h < 40) {
        slot_h = 40;
    }
    for (int i = 0; i < BIKE_FIELD_SLOTS; i++) {
        if (i >= layout) {
            lv_obj_add_flag(slot_box[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        int c = i % cols;
        int r = i / cols;
        int h = (layout == 6 && r == 0) ? first_h : slot_h;
        int y = 2;
        if (layout == 6) {
            y = r == 0 ? 2 : 2 + first_h + gap + (r - 1) * (slot_h + gap);
        } else {
            y = 2 + r * (slot_h + gap);
        }
        lv_obj_clear_flag(slot_box[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(slot_box[i], slot_w, h);
        lv_obj_align(slot_box[i], LV_ALIGN_TOP_LEFT, 8 + c * (slot_w + gap), y);
        lv_label_set_text(slot_cap[i], bike_field_caption(g_app->ui.slot[i]));
        lv_obj_set_width(slot_val[i], slot_w - 16);
        lv_label_set_long_mode(slot_val[i], LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_color(slot_val[i], g_app->ui.slot[i] == BIKE_FIELD_HR ? COL_HR : COL_FG, 0);
        lv_obj_align(slot_cap[i], LV_ALIGN_TOP_LEFT, 8, 4);
        lv_obj_align(slot_unit[i], LV_ALIGN_TOP_RIGHT, -8, 4);
        fit_slot_value(i);
    }
    if (tur_btn) {
        lv_obj_align(tur_btn, LV_ALIGN_BOTTOM_MID, 0, -2);
    }
    shown_layout = layout;
    memcpy(shown_slots, g_app->ui.slot, BIKE_FIELD_SLOTS);
    bike_map_invalidate();
}

static const lv_font_t *preferred_value_font(uint8_t layout, int slot)
{
    if (layout == 2) {
        return &font_num_56;
    }
    if (slot < 2) {
        return &font_num_42;
    }
    return &font_num_28;
}

static void fit_slot_value(int i)
{
    static const lv_font_t *const fonts[] = {
        &font_num_56, &font_num_42, &font_num_28, &font_ui_22, &font_ui_18, &font_ui_16,
    };
    if (slot_box[i] == NULL || slot_val[i] == NULL || g_app == NULL) {
        return;
    }
    const lv_font_t *want = preferred_value_font(g_app->ui.layout, i);
    int start = 0;
    for (int f = 0; f < 6; f++) {
        if (fonts[f] == want) {
            start = f;
            break;
        }
    }
    int card_w = lv_obj_get_width(slot_box[i]);
    int card_h = lv_obj_get_height(slot_box[i]);
    int max_w = card_w - 16;
    int max_h = card_h - 4 - 16 - 4 - 4;
    if (max_h < 16) {
        max_h = 16;
    }
    const char *text = lv_label_get_text(slot_val[i]);
    const lv_font_t *chosen = fonts[5];
    for (int f = start; f < 6; f++) {
        lv_point_t size;
        lv_text_get_size(&size, text, fonts[f], 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x <= max_w && fonts[f]->line_height <= max_h) {
            chosen = fonts[f];
            break;
        }
    }
    lv_obj_set_style_text_font(slot_val[i], chosen, 0);
    lv_obj_align(slot_val[i], LV_ALIGN_BOTTOM_LEFT, 8, -4);
}

static void build_ride_menu(void)
{
    ride_menu = lv_obj_create(scr_ride);
    lv_obj_set_size(ride_menu, 240, 156);
    lv_obj_set_pos(ride_menu, 0, 164);
    lv_obj_set_style_bg_color(ride_menu, lv_color_hex(BIKE_HEX_MENU), 0);
    lv_obj_set_style_bg_opa(ride_menu, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ride_menu, BIKE_MENU_RADIUS, 0);
    lv_obj_set_style_border_width(ride_menu, 0, 0);
    lv_obj_set_style_pad_all(ride_menu, 0, 0);
    lv_obj_clear_flag(ride_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ride_menu, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_flag(ride_menu, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *hint = make_label(ride_menu, &font_ui_12, COL_MUTED);
    lv_label_set_text(hint, "TUR");
    lv_obj_align(hint, LV_ALIGN_TOP_LEFT, 14, 12);

    lbl_menu_stats = make_label(ride_menu, &font_ui_14, COL_FG);
    lv_label_set_text(lbl_menu_stats, "0.0 km/t   0.00 km   0:00:00");
    lv_obj_align(lbl_menu_stats, LV_ALIGN_TOP_LEFT, 14, 36);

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
    lv_obj_align(close, LV_ALIGN_TOP_RIGHT, -10, 8);
}

static void style_map(lv_obj_t *canvas)
{
    lv_obj_set_style_radius(canvas, BIKE_MAP_RADIUS, 0);
    lv_obj_set_style_clip_corner(canvas, true, 0);
    lv_obj_set_style_border_width(canvas, 0, 0);
}

static void build_ride(void)
{
    scr_ride = lv_obj_create(NULL);
    style_screen(scr_ride);
    bind_input(scr_ride);
    add_status_bar(scr_ride);

    map_ride_h = 118;
    map_buf = malloc(lv_draw_buf_width_to_stride(MAP_RIDE_W, LV_COLOR_FORMAT_NATIVE) * 168);
    map_canvas = lv_canvas_create(scr_ride);
    lv_canvas_set_buffer(map_canvas, map_buf, MAP_RIDE_W, map_ride_h, LV_COLOR_FORMAT_NATIVE);
    lv_obj_align(map_canvas, LV_ALIGN_TOP_MID, 0, 24);
    style_map(map_canvas);
    pass_touch(map_canvas);

    banner = make_banner(scr_ride, &banner_icon, &banner_icon_buf, &lbl_banner_dist, &lbl_banner_street, 28);

    metrics = lv_obj_create(scr_ride);
    lv_obj_set_size(metrics, 240, 174);
    lv_obj_align(metrics, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_opa(metrics, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(metrics, 0, 0);
    lv_obj_set_style_pad_all(metrics, 0, 0);
    lv_obj_clear_flag(metrics, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(metrics);

    for (int i = 0; i < BIKE_FIELD_SLOTS; i++) {
        slot_box[i] = lv_obj_create(metrics);
        lv_obj_set_style_bg_color(slot_box[i], COL_CARD, 0);
        lv_obj_set_style_bg_opa(slot_box[i], LV_OPA_80, 0);
        lv_obj_set_style_radius(slot_box[i], BIKE_CARD_RADIUS, 0);
        lv_obj_set_style_border_width(slot_box[i], 0, 0);
        lv_obj_set_style_pad_all(slot_box[i], 0, 0);
        lv_obj_clear_flag(slot_box[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(slot_box[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(slot_box[i], slot_long_cb, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)i);
        slot_cap[i] = make_label(slot_box[i], &font_ui_12, COL_MUTED);
        slot_val[i] = make_label(slot_box[i], &font_num_28, COL_FG);
        slot_unit[i] = make_label(slot_box[i], &font_ui_12, COL_MUTED);
        pass_touch(slot_cap[i]);
        pass_touch(slot_val[i]);
        pass_touch(slot_unit[i]);
    }

    tur_btn = make_btn(metrics, "TUR", btn_open_menu_cb);
    lv_obj_set_size(tur_btn, 56, 18);
    lv_obj_align(tur_btn, LV_ALIGN_BOTTOM_MID, 0, -2);

    rec_dot = lv_obj_create(scr_ride);
    lv_obj_set_size(rec_dot, 6, 6);
    lv_obj_align(rec_dot, LV_ALIGN_TOP_MID, 28, 8);
    lv_obj_set_style_bg_color(rec_dot, COL_REC, 0);
    lv_obj_set_style_bg_opa(rec_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(rec_dot, 3, 0);
    lv_obj_set_style_border_width(rec_dot, 0, 0);
    lv_obj_clear_flag(rec_dot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(rec_dot, LV_OBJ_FLAG_HIDDEN);

    lbl_rec_state = make_label(scr_ride, &font_ui_12, COL_REC);
    lv_obj_align(lbl_rec_state, LV_ALIGN_TOP_MID, 44, 5);

#ifdef BIKE_SIM_DEMO
    demo_btn = lv_button_create(scr_ride);
    lv_obj_set_size(demo_btn, 40, 16);
    lv_obj_align(demo_btn, LV_ALIGN_TOP_LEFT, 26, 3);
    lv_obj_set_style_bg_color(demo_btn, COL_CARD2, 0);
    lv_obj_set_style_bg_opa(demo_btn, LV_OPA_70, 0);
    lv_obj_set_style_radius(demo_btn, 8, 0);
    lv_obj_set_style_border_width(demo_btn, 0, 0);
    lv_obj_set_style_shadow_width(demo_btn, 0, 0);
    lv_obj_set_style_pad_all(demo_btn, 0, 0);
    demo_lbl = lv_label_create(demo_btn);
    lv_label_set_text(demo_lbl, "DEMO");
    lv_obj_set_style_text_font(demo_lbl, &font_ui_12, 0);
    lv_obj_set_style_text_color(demo_lbl, COL_MUTED, 0);
    lv_obj_center(demo_lbl);
    lv_obj_add_event_cb(demo_btn, btn_demo_cb, LV_EVENT_CLICKED, NULL);
#endif

    build_ride_menu();
    build_picker(scr_ride);
    /* Rebind picker buttons to the handler that reads user data. */
    uint32_t n = lv_obj_get_child_count(field_picker);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *ch = lv_obj_get_child(field_picker, i);
        if (lv_obj_check_type(ch, &lv_button_class)) {
            lv_obj_remove_event_cb(ch, picker_choice_cb);
            lv_obj_add_event_cb(ch, picker_btn_cb, LV_EVENT_CLICKED, NULL);
        }
    }
}

static void build_nav(void)
{
    scr_nav = lv_obj_create(NULL);
    style_screen(scr_nav);
    bind_input(scr_nav);

    lv_obj_t *title = make_label(scr_nav, &font_ui_12, COL_MUTED);
    lv_label_set_text(title, "NAVIGATION");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 6);

    nav_buf = malloc(lv_draw_buf_width_to_stride(MAP_NAV_W, LV_COLOR_FORMAT_NATIVE) * MAP_NAV_H);
    nav_canvas = lv_canvas_create(scr_nav);
    lv_canvas_set_buffer(nav_canvas, nav_buf, MAP_NAV_W, MAP_NAV_H, LV_COLOR_FORMAT_NATIVE);
    lv_obj_align(nav_canvas, LV_ALIGN_TOP_MID, 0, 24);
    style_map(nav_canvas);
    pass_touch(nav_canvas);

    nav_banner = make_banner(scr_nav, &nav_icon, &nav_icon_buf, &lbl_nav_dist, &lbl_nav_street, 30);

    lbl_off = make_label(scr_nav, &font_ui_12, COL_BAD);
    lv_obj_align(lbl_off, LV_ALIGN_BOTTOM_MID, 0, -36);

    lbl_remain = make_label(scr_nav, &font_ui_16, COL_FG);
    lv_obj_align(lbl_remain, LV_ALIGN_BOTTOM_LEFT, 14, -12);
    lbl_eta = make_label(scr_nav, &font_ui_16, COL_FG);
    lv_obj_align(lbl_eta, LV_ALIGN_BOTTOM_RIGHT, -14, -12);
}

static lv_obj_t *make_panel(lv_obj_t *scr, int y, int h)
{
    lv_obj_t *p = lv_obj_create(scr);
    lv_obj_set_size(p, 224, h);
    lv_obj_align(p, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(p, COL_CARD, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_80, 0);
    lv_obj_set_style_radius(p, 18, 0);
    lv_obj_set_style_border_width(p, 0, 0);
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

static void refresh_fields_page(void)
{
    if (fields_page == NULL || g_app == NULL) {
        return;
    }
    uint32_t n = lv_obj_get_child_count(fields_page);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *ch = lv_obj_get_child(fields_page, i);
        int slot = (int)(intptr_t)lv_obj_get_user_data(ch);
        if (slot >= 1 && slot <= BIKE_FIELD_SLOTS && lv_obj_check_type(ch, &lv_button_class)) {
            lv_obj_t *lab = lv_obj_get_child(ch, 0);
            if (lab) {
                char buf[32];
                snprintf(buf, sizeof(buf), "%d  %s", slot, bike_field_caption(g_app->ui.slot[slot - 1]));
                lv_label_set_text(lab, buf);
            }
        }
    }
}

static void fields_slot_cb(lv_event_t *e)
{
    lv_obj_t *b = lv_event_get_target(e);
    int slot = (int)(intptr_t)lv_obj_get_user_data(b);
    if (slot >= 1 && slot <= BIKE_FIELD_SLOTS) {
        picker_slot = slot - 1;
        set_picker_open(true);
        lv_obj_move_foreground(field_picker);
    }
}

static void set_fields_page(bool open)
{
    fields_page_open = open;
    if (fields_page == NULL) {
        return;
    }
    if (open) {
        refresh_fields_page();
        lv_obj_clear_flag(fields_page, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(fields_page);
        if (field_picker) {
            lv_obj_set_parent(field_picker, scr_set);
        }
    } else {
        lv_obj_add_flag(fields_page, LV_OBJ_FLAG_HIDDEN);
        set_picker_open(false);
        if (field_picker) {
            lv_obj_set_parent(field_picker, scr_ride);
        }
    }
}

static void build_fields_page(void)
{
    fields_page = lv_obj_create(scr_set);
    lv_obj_set_size(fields_page, 240, 320);
    lv_obj_align(fields_page, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(fields_page, COL_BG, 0);
    lv_obj_set_style_bg_opa(fields_page, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(fields_page, 0, 0);
    lv_obj_set_style_pad_all(fields_page, 0, 0);
    lv_obj_set_style_radius(fields_page, 0, 0);
    lv_obj_clear_flag(fields_page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(fields_page, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *title = make_label(fields_page, &font_ui_16, COL_MUTED);
    lv_label_set_text(title, "DATAFELTER");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);

    lv_obj_t *b2 = make_btn(fields_page, "2", btn_layout_cb);
    lv_obj_set_size(b2, 64, 32);
    lv_obj_align(b2, LV_ALIGN_TOP_LEFT, 16, 40);
    lv_obj_add_event_cb(b2, btn_layout_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)2);
    lv_obj_t *b4 = make_btn(fields_page, "4", btn_layout_cb);
    lv_obj_set_size(b4, 64, 32);
    lv_obj_align(b4, LV_ALIGN_TOP_MID, 0, 40);
    lv_obj_add_event_cb(b4, btn_layout_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)4);
    lv_obj_t *b6 = make_btn(fields_page, "6", btn_layout_cb);
    lv_obj_set_size(b6, 64, 32);
    lv_obj_align(b6, LV_ALIGN_TOP_RIGHT, -16, 40);
    lv_obj_add_event_cb(b6, btn_layout_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)6);

    for (int i = 0; i < BIKE_FIELD_SLOTS; i++) {
        lv_obj_t *b = make_btn(fields_page, "FELT", fields_slot_cb);
        lv_obj_set_size(b, 208, 28);
        lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 84 + i * 32);
        lv_obj_set_user_data(b, (void *)(intptr_t)(i + 1));
        lv_obj_add_event_cb(b, fields_slot_cb, LV_EVENT_CLICKED, NULL);
    }

    lv_obj_t *back = make_btn(fields_page, "Tilbage", btn_fields_back_cb);
    lv_obj_set_size(back, 100, 32);
    lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, -10);
}

static void build_set(void)
{
    scr_set = lv_obj_create(NULL);
    style_screen(scr_set);
    bind_input(scr_set);
    lv_obj_t *title = make_label(scr_set, &font_ui_16, COL_MUTED);
    lv_label_set_text(title, "INDSTILLINGER");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_t *panel = make_panel(scr_set, 36, 168);
    lbl_set_light = add_metric_row(panel, "LYS", 0);
    lbl_set_dim = add_metric_row(panel, "DÆMP", 24);
    lbl_set_pause = add_metric_row(panel, "AUTO PAUSE", 48);
    lbl_set_ble = add_metric_row(panel, "BLE", 72);
    lbl_set_batt = add_metric_row(panel, "BATTERI", 96);
    lbl_set_map = add_metric_row(panel, "KORT", 120);
    lbl_set_layout = NULL;
    lv_obj_t *about = make_label(scr_set, &font_ui_12, COL_MUTED);
    lv_label_set_text(about, "Kortdata © OpenStreetMap, ODbL");
    lv_obj_align(about, LV_ALIGN_BOTTOM_MID, 0, -84);
    lv_obj_t *bf = make_btn(scr_set, "Datafelter", btn_fields_cb);
    lv_obj_set_size(bf, 208, 32);
    lv_obj_align(bf, LV_ALIGN_BOTTOM_MID, 0, -46);
    lv_obj_t *bb = make_btn(scr_set, "Lys", btn_bright_cb);
    lv_obj_set_size(bb, 68, 32);
    lv_obj_align(bb, LV_ALIGN_BOTTOM_LEFT, 10, -10);
    lv_obj_t *bm = make_btn(scr_set, "Kort", btn_map_cb);
    lv_obj_set_size(bm, 68, 32);
    lv_obj_align(bm, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_t *bw = make_btn(scr_set, "BLE", btn_wake_cb);
    lv_obj_set_size(bw, 68, 32);
    lv_obj_align(bw, LV_ALIGN_BOTTOM_RIGHT, -10, -10);
    build_fields_page();
}

void bike_ui_init(bike_app_t *app)
{
    g_app = app;
    g_heading_up = app->ui.heading_up ? true : false;
    build_ride();
    build_nav();
    build_sens();
    build_set();
    layout_ride_fields();
    lv_screen_load(scr_ride);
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
    char unit[12];
    lv_obj_t *want = scr_ride;
    lv_screen_load_anim_t anim = LV_SCR_LOAD_ANIM_FADE_IN;
    if (app->screen == BIKE_SCREEN_NAV) {
        want = scr_nav;
    } else if (app->screen == BIKE_SCREEN_SENSORS) {
        want = scr_sens;
    } else if (app->screen == BIKE_SCREEN_SETTINGS) {
        want = scr_set;
    }
    if (shown_screen != app->screen) {
        set_menu_open(false);
        set_fields_page(false);
        set_picker_open(false);
        if (shown_screen == BIKE_SCREEN_COUNT) {
            lv_screen_load(want);
        } else {
            lv_screen_load_anim(want, anim, 200, 0, false);
        }
        shown_screen = app->screen;
        bike_map_invalidate();
    }

    if (app->ui.layout != shown_layout || memcmp(app->ui.slot, shown_slots, BIKE_FIELD_SLOTS) != 0) {
        layout_ride_fields();
    }
    g_heading_up = app->ui.heading_up != 0;

    snprintf(buf, sizeof(buf), "%02d:%02d", app->clock_h, app->clock_m);
    lv_label_set_text(lbl_clock, buf);
#ifdef BIKE_SIM_DEMO
    {
        bool live = app->fix.has_fix || !bike_sim_demo_playing();
        draw_wifi_icon(gps_icon, wifi_bars(live, live ? (app->fix.satellites ? app->fix.satellites : 10) : 0));
    }
#else
    draw_wifi_icon(gps_icon, wifi_bars(app->fix.has_fix, app->fix.satellites));
#endif

    int pct = (int)app->battery_pct;
    if (pct < 0) {
        pct = 0;
    }
    if (pct > 100) {
        pct = 100;
    }
    int fill_w = 2 + (pct * 10) / 100;
    lv_obj_set_width(batt_fill, fill_w);
    lv_obj_set_style_bg_color(batt_fill, pct < 20 ? COL_BAD : COL_GHOST, 0);

    uint32_t now = bike_board_millis();
    for (int i = 0; i < app->ui.layout && i < BIKE_FIELD_SLOTS; i++) {
        bike_field_format(app->ui.slot[i], app, now, buf, sizeof(buf), unit, sizeof(unit));
        lv_label_set_text(slot_val[i], buf);
        lv_label_set_text(slot_unit[i], unit);
        lv_obj_align(slot_unit[i], LV_ALIGN_TOP_RIGHT, -8, 4);
        fit_slot_value(i);
    }

    if (lbl_menu_stats) {
        char elapsed[16];
        uint32_t es = bike_ride_elapsed_s(&app->ride, now);
        snprintf(elapsed, sizeof(elapsed), "%lu:%02lu:%02lu", (unsigned long)(es / 3600),
                 (unsigned long)((es / 60) % 60), (unsigned long)(es % 60));
        snprintf(buf, sizeof(buf), "%.1f km/t   %.2f km   %s",
                 app->ride.speed_kmh > 0.2f ? app->ride.speed_kmh : app->fix.speed_kmh, app->ride.distance_m / 1000.0,
                 elapsed);
        lv_label_set_text(lbl_menu_stats, buf);
    }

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
        lv_canvas_set_buffer(map_canvas, map_buf, MAP_RIDE_W, map_ride_h, LV_COLOR_FORMAT_NATIVE);
        bike_map_draw(map_canvas, MAP_RIDE_W, map_ride_h, app, g_ride_zoom, g_heading_up);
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
    if (lbl_set_layout) {
        snprintf(buf, sizeof(buf), "%u", app->ui.layout);
        lv_label_set_text(lbl_set_layout, buf);
    }
#ifdef BIKE_SIM_DEMO
    if (demo_lbl) {
        lv_label_set_text(demo_lbl, bike_sim_demo_playing() ? "STOP" : "DEMO");
    }
#endif
}
