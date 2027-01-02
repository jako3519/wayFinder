#include "bike_ui.h"

#include "bike_board.h"
#include "bike_fields.h"
#include "bike_fonts.h"
#include "bike_i18n.h"
#include "bike_geo.h"
#include "bike_map.h"
#include "bike_roads.h"
#include "bike_theme.h"
#include "power_model.h"

#include "lvgl.h"

#ifdef BIKE_SIM_DEMO
#include "board_sim.h"
#endif

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bike_app_t *g_app;
static lv_obj_t *scr_ride;
static lv_obj_t *scr_menu;
static lv_obj_t *scr_picker;
static lv_obj_t *scr_sens;
static lv_obj_t *scr_spec;
static lv_obj_t *scr_power;
static lv_obj_t *scr_adv;
static lv_obj_t *power_list;
static lv_obj_t *power_pct;
static lv_obj_t *power_remain;
static lv_obj_t *power_cap;
static lv_obj_t *power_bar[5];
static lv_obj_t *power_legend;
static lv_obj_t *power_preset_btn[3];
static lv_obj_t *power_preset_hrs[3];
static lv_obj_t *power_custom_lbl;
static lv_obj_t *adv_remain;
static lv_obj_t *power_rows[BIKE_PWR_FEAT_COUNT];
static lv_obj_t *power_vals[BIKE_PWR_FEAT_COUNT];
static lv_obj_t *power_save[BIKE_PWR_FEAT_COUNT];
static lv_obj_t *batt_prompt;
static lv_obj_t *dim_veil;
static bool power_open;
static bool adv_open;
static bool batt_prompt_done;
static bool force_batt_prompt;
static uint8_t seen_rec_state;
static lv_obj_t *status;
static lv_obj_t *gps_icon;
static void *gps_icon_buf;
static lv_obj_t *lbl_clock;
static lv_obj_t *batt_body;
static lv_obj_t *batt_fill;
static lv_obj_t *batt_nub;
static lv_obj_t *eco_icon;
static void *eco_icon_buf;
static lv_obj_t *map_canvas;
static void *map_buf;
static int map_h = 250;
static lv_obj_t *compass_btn;
static lv_obj_t *compass_n;
static lv_obj_t *menu_btn;
static lv_obj_t *scale_lbl;
static lv_obj_t *scale_bar;
static lv_obj_t *metrics;
static lv_obj_t *slot_box[BIKE_FIELD_SLOTS];
static lv_obj_t *slot_cap[BIKE_FIELD_SLOTS];
static lv_obj_t *slot_val[BIKE_FIELD_SLOTS];
static lv_obj_t *slot_unit[BIKE_FIELD_SLOTS];
static lv_obj_t *single_box;
static lv_obj_t *single_cap;
static lv_obj_t *single_val;
static lv_obj_t *single_unit;
static lv_obj_t *speed_pill;
static lv_obj_t *pill_cap;
static lv_obj_t *pill_val;
static lv_obj_t *pill_unit;
static lv_obj_t *dots[6];
static lv_obj_t *nav_banner;
static lv_obj_t *nav_icon;
static void *nav_icon_buf;
static lv_obj_t *lbl_nav_dist;
static lv_obj_t *lbl_nav_street;
static lv_obj_t *popup;
static lv_obj_t *popup_tile;
static lv_obj_t *popup_icon;
static void *popup_icon_buf;
static lv_obj_t *lbl_pop_dist;
static lv_obj_t *lbl_pop_street;
static lv_obj_t *pop_track;
static lv_obj_t *pop_fill;
static lv_obj_t *zoom_map;
static void *zoom_buf;
static lv_obj_t *zoom_badge;
static lv_obj_t *zoom_scale;
static lv_obj_t *tur_scrim;
static lv_obj_t *tur_sheet;
static lv_obj_t *lbl_tur_time;
static lv_obj_t *tur_rec_dot;
static lv_obj_t *menu_rows[10];
static lv_obj_t *menu_vals[10];
static lv_obj_t *menu_labs[10];
static lv_obj_t *menu_title;
static lv_obj_t *menu_attr;
static lv_obj_t *picker_title;
static lv_obj_t *picker_labs[BIKE_FIELD_COUNT];
static lv_obj_t *picker_units[BIKE_FIELD_COUNT];
static lv_obj_t *sens_title;
static lv_obj_t *spec_title;
static lv_obj_t *spec_sub;
static lv_obj_t *spec_left[9];
static lv_obj_t *spec_right[9];
static lv_obj_t *spec_auto;
static lv_obj_t *spec_note;
static lv_obj_t *power_title;
static lv_obj_t *power_preset_labs[3];
static lv_obj_t *power_adv_lab;
static lv_obj_t *adv_title;
static lv_obj_t *power_names[BIKE_PWR_FEAT_COUNT];
static lv_obj_t *batt_msg;
static lv_obj_t *batt_yes;
static lv_obj_t *batt_no;
static lv_obj_t *tur_title;
static lv_obj_t *tur_acts[4];
static lv_obj_t *tur_close;
static uint8_t shown_language = 255;
static lv_obj_t *spare_switch;
static lv_obj_t *spare_knob;
static lv_obj_t *picker_rows[BIKE_FIELD_COUNT];
static lv_obj_t *picker_checks[BIKE_FIELD_COUNT];
static lv_obj_t *picker_sub;
static lv_obj_t *menu_rec_dot;
static lv_obj_t *lbl_sens_hr;
static lv_obj_t *lbl_sens_cad;
static lv_obj_t *lbl_sens_pwr;
static void *spec_leaf_buf;
static lv_obj_t *spec_batt;
static lv_obj_t *menu_leaf;
static void *menu_leaf_buf;
#ifdef BIKE_SIM_DEMO
static lv_obj_t *demo_btn;
static lv_obj_t *demo_lbl;
#endif

static uint8_t shown_layout = 255;
static uint8_t shown_road_names = 255;
static uint8_t shown_slots[BIKE_FIELD_SLOTS];
static bool shown_spare;
static int picker_slot = -1;
static bool menu_open;
static bool tur_open;
static bool picker_open;
static bool sens_open;
static bool spec_open;
static bool g_heading_up = true;
static int g_ride_zoom = 15;
static bike_turn_t shown_turn = BIKE_TURN_ARRIVE;
static bike_turn_t shown_pop_turn = BIKE_TURN_ARRIVE;
static double last_map_lat, last_map_lon;
static float last_map_course;
static int last_map_zoom;
static size_t last_route_count;
static uint32_t last_map_ms;
static uint32_t last_ui_ms;
static bool force_popup;
static bool force_zoom;
static bool force_banner;
static bool demo_visible = true;
static lv_point_t swipe_start;
static bool swipe_tracking;
static bool ignore_release;

static const uint8_t k_cycle[] = {BIKE_LAYOUT_MAP, 6, 4, 2, 1, BIKE_LAYOUT_MAP_SPEED};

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

static void style_card(lv_obj_t *card, int radius)
{
    bool save = bike_theme_saving();
    lv_obj_set_style_bg_color(card, lv_color_hex(save ? BIKE_HEX_SAVE_CARD : BIKE_HEX_CARD_TOP), 0);
    lv_obj_set_style_bg_grad_color(card, lv_color_hex(save ? BIKE_HEX_SAVE_CARD : BIKE_HEX_CARD_BOT), 0);
    lv_obj_set_style_bg_grad_dir(card, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(save ? BIKE_HEX_SAVE_BORDER : BIKE_HEX_BORDER), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, radius, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_set_style_shadow_width(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
}

static void style_screen(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, COL_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(scr, COL_FG, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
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
    hi_line(hi, side, tipx, tipy, tipx + cosf(ang + 2.55f) * size, tipy + sinf(ang + 2.55f) * size, w);
    hi_line(hi, side, tipx, tipy, tipx + cosf(ang - 2.55f) * size, tipy + sinf(ang - 2.55f) * size, w);
}

static void downsample_icon(lv_obj_t *canvas, int px, const uint8_t *hi, lv_color_t color)
{
    lv_canvas_fill_bg(canvas, color, LV_OPA_TRANSP);
    lv_color32_t c32 = lv_color_to_32(color, LV_OPA_COVER);
    int side = px * ICON_SS;
    for (int y = 0; y < px; y++) {
        for (int x = 0; x < px; x++) {
            int sum = 0;
            int n = 0;
            for (int oy = 0; oy < ICON_SS; oy++) {
                for (int ox = 0; ox < ICON_SS; ox++) {
                    sum += hi[(((y * ICON_SS + oy) * side) + (x * ICON_SS + ox)) * 4 + 3];
                    n++;
                }
            }
            uint8_t a = n ? (uint8_t)(sum / n) : 0;
            if (a) {
                lv_canvas_set_px(canvas, x, y, lv_color_make(c32.red, c32.green, c32.blue), a);
            }
        }
    }
}

static lv_obj_t *make_icon_canvas(lv_obj_t *parent, void **buf, int w, int h)
{
    uint32_t stride = lv_draw_buf_width_to_stride(w, LV_COLOR_FORMAT_ARGB8888);
    *buf = lv_malloc(stride * h);
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, *buf, w, h, LV_COLOR_FORMAT_ARGB8888);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    return canvas;
}

static void draw_leaf_icon(lv_obj_t *canvas, int px, lv_color_t color)
{
    int side = px * ICON_SS;
    uint8_t *hi = lv_malloc((size_t)side * (size_t)side * 4);
    if (hi == NULL) {
        return;
    }
    memset(hi, 0, (size_t)side * (size_t)side * 4);
    float s = (float)side / 16.0f;
    float w = 1.4f * ICON_SS;
    hi_arc(hi, side, 8.2f * s, 7.4f * s, 5.2f * s, -2.4f, 0.7f, w);
    hi_line(hi, side, 3.2f * s, 13.2f * s, 10.4f * s, 5.6f * s, w);
    downsample_icon(canvas, px, hi, color);
    lv_free(hi);
}

static void draw_turn_icon(lv_obj_t *canvas, int px, bike_turn_t turn)
{
    int side = px * ICON_SS;
    uint8_t *hi = lv_malloc((size_t)side * (size_t)side * 4);
    if (hi == NULL) {
        return;
    }
    memset(hi, 0, (size_t)side * (size_t)side * 4);
    float w = px * 0.16f * ICON_SS;
    float s = (float)side / 36.0f;
    if (turn == BIKE_TURN_LEFT || turn == BIKE_TURN_SLIGHT_LEFT || turn == BIKE_TURN_SHARP_LEFT) {
        hi_line(hi, side, 22 * s, 30 * s, 22 * s, 16 * s, w);
        hi_line(hi, side, 22 * s, 16 * s, 10 * s, 16 * s, w);
        hi_head(hi, side, 7 * s, 16 * s, 3.1416f, 6 * s, w);
    } else if (turn == BIKE_TURN_UTURN) {
        hi_line(hi, side, 24 * s, 30 * s, 24 * s, 14 * s, w);
        hi_arc(hi, side, 18 * s, 14 * s, 6 * s, 0.0f, -(float)M_PI, w);
        hi_line(hi, side, 12 * s, 14 * s, 12 * s, 24 * s, w);
        hi_head(hi, side, 12 * s, 28 * s, 1.5708f, 6 * s, w);
    } else if (turn == BIKE_TURN_ARRIVE) {
        hi_line(hi, side, 10 * s, 20 * s, 16 * s, 27 * s, w);
        hi_line(hi, side, 16 * s, 27 * s, 28 * s, 10 * s, w);
    } else if (turn == BIKE_TURN_NONE) {
        hi_line(hi, side, 18 * s, 30 * s, 18 * s, 10 * s, w);
        hi_head(hi, side, 18 * s, 7 * s, -1.5708f, 6 * s, w);
    } else {
        /* Right turn, matching the approved popup arrow. */
        hi_line(hi, side, 12 * s, 30 * s, 12 * s, 16 * s, w);
        hi_arc(hi, side, 18 * s, 16 * s, 6 * s, 3.1416f, 4.7124f, w);
        hi_line(hi, side, 18 * s, 10 * s, 26 * s, 10 * s, w);
        hi_head(hi, side, 29 * s, 10 * s, 0.0f, 6 * s, w);
    }
    downsample_icon(canvas, px, hi, lv_color_hex(0xFFFFFF));
    lv_free(hi);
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
    float c0 = half_w + 0.45f - hypotf(x - (cx + cosf(a0) * r), y - (cy + sinf(a0) * r));
    float c1 = half_w + 0.45f - hypotf(x - (cx + cosf(a1) * r), y - (cy + sinf(a1) * r));
    float cap = c0 > c1 ? c0 : c1;
    return cap > 0.0f ? (cap > 1.0f ? 1.0f : cap) : 0.0f;
}

static void draw_wifi_icon(lv_obj_t *canvas, uint8_t bars)
{
    const int w = 13;
    const int h = 11;
    const int ss = 6;
    lv_color_t ink = lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_STATUS : BIKE_HEX_STATUS);
    lv_canvas_fill_bg(canvas, ink, LV_OPA_TRANSP);
    lv_color32_t c32 = lv_color_to_32(ink, LV_OPA_COVER);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float acc = 0;
            for (int oy = 0; oy < ss; oy++) {
                for (int ox = 0; ox < ss; ox++) {
                    float sx = (float)x + ((float)ox + 0.5f) / ss;
                    float sy = (float)y + ((float)oy + 0.5f) / ss;
                    float cover = 0;
                    float dot = 1.05f + 0.35f - hypotf(sx - 6.5f, sy - 9.4f);
                    if (dot > 0) {
                        cover = dot > 1 ? 1 : dot;
                    }
                    static const float radii[3] = {2.3f, 4.1f, 5.9f};
                    for (int i = 0; i < 3; i++) {
                        float a = wifi_arc_cover(sx, sy, 6.5f, 9.6f, radii[i], 0.55f, -2.28f, -0.86f);
                        if (bars <= i) {
                            a *= 0.28f;
                        }
                        if (a > cover) {
                            cover = a;
                        }
                    }
                    acc += cover;
                }
            }
            uint8_t alpha = (uint8_t)(acc * 255.0f / (ss * ss));
            if (alpha) {
                lv_canvas_set_px(canvas, x, y, lv_color_make(c32.red, c32.green, c32.blue), alpha);
            }
        }
    }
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
    const char *fallback = bike_roads_nearest(app->route.points[i].lat_deg, app->route.points[i].lon_deg, 80.0);
    double walked = 0;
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

static bool turn_active(bike_app_t *app)
{
    if (force_popup || force_zoom) {
        return true;
    }
    if (app->route.count < 2 || !app->nav.active || app->nav.off_route) {
        return false;
    }
    if (app->nav.next_turn == BIKE_TURN_NONE) {
        return false;
    }
    return app->nav.next_turn_m <= BIKE_TURN_POPUP_M;
}

static bool zoom_active(bike_app_t *app)
{
    if (force_zoom) {
        return true;
    }
    /* Scene dumps force the 150 m popup. Do not also enter zoom just because nav
     * has not published a distance yet. */
    if (force_popup) {
        return false;
    }
    return turn_active(app) && app->nav.next_turn_m <= BIKE_TURN_ZOOM_M;
}

/* Map screens keep the route visible, so the turn hint stays a small pill. */
static bool map_turn_pill(bike_app_t *app)
{
    if (!bike_layout_shows_map(app->ui.layout)) {
        return false;
    }
    if (force_banner || force_popup || force_zoom) {
        return true;
    }
    if (app->route.count < 2 || !app->nav.active || app->nav.off_route) {
        return false;
    }
    if (app->nav.next_turn == BIKE_TURN_NONE) {
        return false;
    }
    return app->nav.next_turn_m > 0.0 && app->nav.next_turn_m < 800.0;
}

static bool data_turn_popup(bike_app_t *app)
{
    return turn_active(app) && !bike_layout_shows_map(app->ui.layout);
}

static void layout_ride(void);
static void apply_theme(void);
static void load_screen_now(lv_obj_t *scr);
static void set_text_if_changed(lv_obj_t *label, const char *text);
static void refresh_power(void);

static void close_overlays(void)
{
    menu_open = false;
    tur_open = false;
    picker_open = false;
    sens_open = false;
    spec_open = false;
    power_open = false;
    adv_open = false;
    if (tur_scrim) {
        lv_obj_add_flag(tur_scrim, LV_OBJ_FLAG_HIDDEN);
    }
    if (tur_sheet) {
        lv_obj_add_flag(tur_sheet, LV_OBJ_FLAG_HIDDEN);
    }
}

static void show_ride(void)
{
    close_overlays();
    load_screen_now(scr_ride);
    layout_ride();
    if (status) {
        lv_obj_move_foreground(status);
    }
}

static void open_menu(void)
{
    close_overlays();
    menu_open = true;
    load_screen_now(scr_menu);
    lv_obj_move_foreground(status);
}

static void open_tur(void)
{
    tur_open = true;
    lv_obj_clear_flag(tur_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(tur_sheet, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(tur_scrim);
    lv_obj_move_foreground(tur_sheet);
    lv_obj_move_foreground(status);
}

static void open_picker(int slot)
{
    picker_slot = slot;
    picker_open = true;
    char buf[48];
    static const bike_str_id_t where[] = {STR_PLACE_TOP_LEFT, STR_PLACE_TOP_RIGHT, STR_PLACE_MID_LEFT,
                                          STR_PLACE_MID_RIGHT, STR_PLACE_BOT_LEFT, STR_PLACE_BOT_RIGHT};
    const char *place = bike_tr(where[slot < 6 ? slot : 0]);
    if (g_app->ui.layout == 6) {
        static const bike_str_id_t where6[] = {STR_PLACE_TOP, STR_PLACE_ROW2_LEFT, STR_PLACE_ROW2_RIGHT,
                                               STR_PLACE_ROW3_LEFT, STR_PLACE_ROW3_RIGHT, STR_PLACE_BOTTOM};
        place = bike_tr(where6[slot < 6 ? slot : 0]);
    } else if (g_app->ui.layout == 4) {
        static const bike_str_id_t where4[] = {STR_PLACE_TOP, STR_PLACE_ROW2, STR_PLACE_ROW3, STR_PLACE_BOTTOM};
        place = bike_tr(where4[slot < 4 ? slot : 0]);
    } else if (g_app->ui.layout == 2 || g_app->ui.layout == BIKE_LAYOUT_MAP) {
        place = bike_tr(slot == 0 ? STR_PLACE_TOP : STR_PLACE_BOTTOM);
    }
    snprintf(buf, sizeof(buf), bike_tr(STR_FIELD_N), slot + 1, place);
    lv_label_set_text(picker_sub, buf);
    load_screen_now(scr_picker);
    lv_obj_move_foreground(status);
}

void bike_ui_set_ride_menu(bool open)
{
    if (open) {
        open_tur();
        if (!menu_open && lv_screen_active() != scr_ride) {
            load_screen_now(scr_ride);
        }
    } else if (tur_sheet) {
        tur_open = false;
        lv_obj_add_flag(tur_scrim, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(tur_sheet, LV_OBJ_FLAG_HIDDEN);
    }
}

void bike_ui_set_fields_page(bool open)
{
    if (open) {
        open_picker(1);
    } else {
        picker_open = false;
        show_ride();
    }
}

static void cycle_layout(int dir)
{
    if (g_app == NULL) {
        return;
    }
    int idx = 0;
    for (int i = 0; i < 6; i++) {
        if (k_cycle[i] == g_app->ui.layout) {
            idx = i;
            break;
        }
    }
    idx = (idx + dir + 6) % 6;
    bike_ui_config_set_layout(&g_app->ui, k_cycle[idx]);
    persist_ui();
    layout_ride();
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
        if (tur_open && dy > 30) {
            bike_ui_set_ride_menu(false);
            return;
        }
        if (menu_open || picker_open || sens_open || spec_open || power_open || adv_open || tur_open) {
            return;
        }
        if (abs(dx) < 12 && abs(dy) < 12 && bike_layout_shows_map(g_app->ui.layout) && p.y > 24 && p.y < map_h) {
            g_ride_zoom = (g_ride_zoom == 15) ? 14 : 15;
            bike_map_invalidate();
            last_map_zoom = -1;
            return;
        }
        if (dx < -40) {
            cycle_layout(1);
        } else if (dx > 40) {
            cycle_layout(-1);
        } else if (dy < -40) {
            open_tur();
        }
    }
}

static void bind_input(lv_obj_t *scr)
{
    lv_obj_add_event_cb(scr, on_press, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(scr, on_press, LV_EVENT_RELEASED, NULL);
}

static void btn_menu_cb(lv_event_t *e)
{
    (void)e;
    open_menu();
}

static void btn_back_cb(lv_event_t *e)
{
    (void)e;
    if (adv_open) {
        adv_open = false;
        power_open = true;
        load_screen_now(scr_power);
        lv_obj_move_foreground(status);
        refresh_power();
        return;
    }
    if (picker_open || sens_open || spec_open || power_open) {
        picker_open = sens_open = spec_open = power_open = false;
        open_menu();
        return;
    }
    show_ride();
}

static void btn_close_tur_cb(lv_event_t *e)
{
    (void)e;
    bike_ui_set_ride_menu(false);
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

static void btn_stop_cb(lv_event_t *e)
{
    (void)e;
    if (g_app && g_app->rec.state != BIKE_REC_IDLE) {
        bike_app_toggle_record(g_app);
    }
}

#ifdef BIKE_SIM_DEMO
static void btn_demo_cb(lv_event_t *e)
{
    (void)e;
    if (g_app) {
        bike_sim_demo_toggle(g_app);
        bike_map_invalidate();
        last_map_zoom = -1;
    }
}
#endif

static void slot_long_cb(lv_event_t *e)
{
    int slot = (int)(intptr_t)lv_event_get_user_data(e);
    ignore_release = true;
    open_picker(slot);
}

static void picker_choice_cb(lv_event_t *e)
{
    uint8_t id = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    if (g_app && picker_slot >= 0 && picker_slot < BIKE_FIELD_SLOTS) {
        g_app->ui.slot[picker_slot] = id;
        persist_ui();
        layout_ride();
    }
    picker_open = false;
    show_ride();
}

static void menu_row_cb(lv_event_t *e)
{
    int row = (int)(intptr_t)lv_event_get_user_data(e);
    if (g_app == NULL) {
        return;
    }
    if (row == 0) {
        show_ride();
        open_tur();
    } else if (row == 1) {
        cycle_layout(1);
        open_menu();
    } else if (row == 2) {
        g_heading_up = !g_heading_up;
        persist_ui();
        bike_map_invalidate();
        last_map_zoom = -1;
        open_menu();
    } else if (row == 3) {
        sens_open = true;
        load_screen_now(scr_sens);
        lv_obj_move_foreground(status);
    } else if (row == 4) {
        /* Routes stay on the ride map; the loaded GPX is already drawn. */
        show_ride();
    } else if (row == 5) {
        if (g_app->ui.backlight_pct >= 100) {
            g_app->ui.backlight_pct = 60;
        } else if (g_app->ui.backlight_pct >= 60) {
            g_app->ui.backlight_pct = 45;
        } else if (g_app->ui.backlight_pct >= 45) {
            g_app->ui.backlight_pct = 30;
        } else {
            g_app->ui.backlight_pct = 100;
        }
        bike_power_mark_custom(&g_app->ui);
        persist_ui();
        open_menu();
    } else if (row == 6) {
        bike_power_apply_preset(&g_app->ui, g_app->ui.power_preset == BIKE_POWER_SPARE ? BIKE_POWER_NORMAL : BIKE_POWER_SPARE);
        persist_ui();
        apply_theme();
        open_menu();
    } else if (row == 7) {
        g_app->ui.road_names = (uint8_t)((g_app->ui.road_names + 1) % 3);
        bike_power_mark_custom(&g_app->ui);
        persist_ui();
        bike_map_invalidate();
        last_map_zoom = -1;
        open_menu();
    } else if (row == 8) {
        power_open = true;
        load_screen_now(scr_power);
        lv_obj_move_foreground(status);
    } else if (row == 9) {
        bike_ui_set_language(g_app->ui.language == BIKE_LANG_EN ? BIKE_LANG_DA : BIKE_LANG_EN, true);
        open_menu();
    }
}

static void spare_long_cb(lv_event_t *e)
{
    (void)e;
    spec_open = true;
    load_screen_now(scr_spec);
}

static const char *layout_name(uint8_t layout)
{
    if (layout == BIKE_LAYOUT_MAP) {
        return bike_tr(STR_LAYOUT_MAP);
    }
    if (layout == BIKE_LAYOUT_MAP_SPEED) {
        return bike_tr(STR_LAYOUT_MAP_SPEED);
    }
    if (layout == 1) {
        return bike_tr(STR_LAYOUT_1);
    }
    if (layout == 2) {
        return bike_tr(STR_LAYOUT_2);
    }
    if (layout == 4) {
        return bike_tr(STR_LAYOUT_4);
    }
    return bike_tr(STR_LAYOUT_6);
}

static void place_slot(int i, int x, int y, int w, int h, bool horizontal, const lv_font_t *font, int radius)
{
    lv_obj_clear_flag(slot_box[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(slot_box[i], w, h);
    lv_obj_set_pos(slot_box[i], x, y);
    style_card(slot_box[i], radius);
    lv_label_set_text(slot_cap[i], bike_field_caption(g_app->ui.slot[i]));
    lv_obj_set_width(slot_cap[i], w > 20 ? w - 16 : w);
    lv_label_set_long_mode(slot_cap[i], LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(slot_val[i], font, 0);
        lv_obj_set_width(slot_val[i], w - 16);
        lv_label_set_long_mode(slot_val[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_color(slot_val[i], g_app->ui.slot[i] == BIKE_FIELD_HR ? COL_HR : COL_FG, 0);
    lv_obj_set_style_text_color(slot_cap[i], COL_MUTED, 0);
    lv_obj_set_style_text_color(slot_unit[i], lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_UNIT : BIKE_HEX_UNIT), 0);
    if (horizontal) {
        lv_point_t cap_sz;
        const char *cap = bike_field_caption(g_app->ui.slot[i]);
        lv_text_get_size(&cap_sz, cap, &font_ui_9, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        lv_obj_set_align(slot_cap[i], LV_ALIGN_TOP_LEFT);
        lv_obj_set_align(slot_unit[i], LV_ALIGN_TOP_LEFT);
        lv_obj_set_pos(slot_cap[i], 12, (h - 12) / 2);
        lv_obj_set_pos(slot_unit[i], 12 + cap_sz.x + 6, (h - 12) / 2);
        lv_obj_move_foreground(slot_unit[i]);
        lv_obj_move_foreground(slot_cap[i]);
        /* Leave room for the caption and unit; a fixed inset clipped times such as 0:00:00. */
        int left = 12 + cap_sz.x + 10;
        const char *unit = lv_label_get_text(slot_unit[i]);
        if (unit != NULL && unit[0] != '\0') {
            lv_point_t unit_sz;
            lv_text_get_size(&unit_sz, unit, &font_ui_9, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            left += unit_sz.x + 6;
        }
        int avail = w - left - 12;
        if (avail < 36) {
            avail = 36;
        }
        lv_obj_set_width(slot_val[i], avail);
        lv_obj_align(slot_val[i], LV_ALIGN_RIGHT_MID, -12, 0);
        lv_obj_set_style_text_align(slot_val[i], LV_TEXT_ALIGN_RIGHT, 0);
    } else {
        lv_obj_align(slot_cap[i], LV_ALIGN_TOP_LEFT, 10, 8);
        lv_obj_align(slot_unit[i], LV_ALIGN_TOP_RIGHT, -10, 8);
        lv_obj_align(slot_val[i], LV_ALIGN_BOTTOM_LEFT, 10, -6);
        lv_obj_set_style_text_align(slot_val[i], LV_TEXT_ALIGN_LEFT, 0);
    }
}

static void layout_ride(void)
{
    if (g_app == NULL || metrics == NULL) {
        return;
    }
    uint8_t layout = g_app->ui.layout;
    bool map = bike_layout_shows_map(layout);
    bool zoom = zoom_active(g_app) && !map;
    bool popup_on = data_turn_popup(g_app);
    bool pill_on = map_turn_pill(g_app);
    int slots = bike_layout_slot_count(layout);

    for (int i = 0; i < BIKE_FIELD_SLOTS; i++) {
        lv_obj_add_flag(slot_box[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_flag(single_box, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(speed_pill, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(nav_banner, LV_OBJ_FLAG_HIDDEN);

    if (map) {
        map_h = (layout == BIKE_LAYOUT_MAP) ? BIKE_MAP_STRIP_H : 320;
        lv_obj_clear_flag(map_canvas, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(map_canvas, 240, map_h);
        lv_canvas_set_buffer(map_canvas, map_buf, 240, map_h, LV_COLOR_FORMAT_NATIVE);
        lv_obj_set_pos(map_canvas, 0, 0);
        lv_obj_clear_flag(compass_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(menu_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(scale_lbl, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(scale_bar, LV_OBJ_FLAG_HIDDEN);
        int btn_y = pill_on ? 64 : 29;
        lv_obj_set_pos(compass_btn, 8, btn_y);
        lv_obj_set_pos(menu_btn, 204, btn_y);
        int scale_y = (layout == BIKE_LAYOUT_MAP) ? 219 : 198;
        lv_obj_set_pos(scale_lbl, 9, scale_y);
        lv_obj_set_pos(scale_bar, 9, scale_y + 13);
    } else {
        map_h = 0;
        lv_obj_add_flag(map_canvas, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(compass_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(menu_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(scale_lbl, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(scale_bar, LV_OBJ_FLAG_HIDDEN);
    }

    if (layout == BIKE_LAYOUT_MAP) {
        /* Map strip uses the first two configured fields. */
        place_slot(0, 6, 256, 111, 58, false, BIKE_FONT_MAP_NUM, 12);
        place_slot(1, 123, 256, 111, 58, false, BIKE_FONT_MAP_NUM, 12);
    } else if (layout == BIKE_LAYOUT_MAP_SPEED) {
        lv_obj_clear_flag(speed_pill, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(speed_pill, zoom ? 148 : 168, zoom ? 42 : 48);
        lv_obj_align(speed_pill, LV_ALIGN_BOTTOM_MID, 0, zoom ? -20 : -9);
        lv_obj_set_style_text_font(pill_val, zoom ? &font_num_28 : &font_num_32, 0);
        if (zoom) {
            lv_obj_add_flag(pill_cap, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(pill_val, LV_ALIGN_LEFT_MID, 12, 0);
            lv_obj_align(pill_unit, LV_ALIGN_RIGHT_MID, -10, 4);
        } else {
            lv_obj_clear_flag(pill_cap, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_align(pill_cap, LV_ALIGN_TOP_LEFT);
            lv_obj_set_align(pill_val, LV_ALIGN_TOP_LEFT);
            lv_obj_set_align(pill_unit, LV_ALIGN_TOP_LEFT);
            lv_obj_set_pos(pill_cap, 16, 18);
            lv_obj_set_pos(pill_val, 52, 6);
            lv_obj_set_pos(pill_unit, 118, 18);
        }
    } else if (layout == 1) {
        lv_obj_clear_flag(single_box, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(single_cap, bike_field_caption(g_app->ui.slot[0]));
        if (zoom) {
            lv_obj_set_pos(single_box, 0, 248);
            lv_obj_set_size(single_box, 240, 64);
            lv_obj_set_style_text_font(single_val, &font_num_56, 0);
            lv_obj_align(single_cap, LV_ALIGN_LEFT_MID, 18, 4);
            lv_obj_align(single_val, LV_ALIGN_CENTER, 0, 0);
            lv_obj_align(single_unit, LV_ALIGN_RIGHT_MID, -16, 10);
        } else {
            lv_obj_set_pos(single_box, 0, popup_on ? 112 : 26);
            lv_obj_set_size(single_box, 240, popup_on ? 188 : 274);
            lv_obj_set_style_text_font(single_val, BIKE_FONT_G1, 0);
            lv_obj_align(single_cap, LV_ALIGN_TOP_MID, 0, popup_on ? 8 : 36);
            lv_obj_align(single_val, LV_ALIGN_CENTER, 0, -6);
            lv_obj_align(single_unit, LV_ALIGN_CENTER, 0, 62);
        }
        lv_obj_set_style_text_color(single_cap, lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_MUTED : BIKE_HEX_SINGLE),
                                    0);
    } else if (layout == 2) {
        if (zoom) {
            place_slot(0, 6, 252, 111, 60, false, &font_num_28, 12);
            place_slot(1, 123, 252, 111, 60, false, &font_num_28, 12);
        } else if (popup_on) {
            place_slot(0, 6, 112, 228, 92, false, &font_num_42, 14);
            place_slot(1, 6, 210, 228, 92, false, &font_num_42, 14);
        } else {
            place_slot(0, 6, 26, 228, 138, false, BIKE_FONT_G2, 14);
            place_slot(1, 6, 170, 228, 132, false, BIKE_FONT_G2, 14);
        }
    } else if (layout == 4) {
        if (zoom) {
            place_slot(0, 6, 252, 111, 60, false, &font_num_28, 12);
            place_slot(1, 123, 252, 111, 60, false, &font_num_28, 12);
        } else if (popup_on) {
            for (int i = 0; i < 4; i++) {
                place_slot(i, 6, 112 + i * 48, 228, 44, true, &font_num_28, 12);
            }
        } else {
            for (int i = 0; i < 4; i++) {
                place_slot(i, 6, 26 + i * 70, 228, 64, true, BIKE_FONT_G4, 12);
            }
        }
    } else {
        if (zoom) {
            place_slot(0, 6, 252, 111, 60, false, &font_num_28, 12);
            place_slot(1, 123, 252, 111, 60, false, &font_num_28, 12);
        } else if (popup_on) {
            place_slot(0, 6, 112, 228, 46, true, &font_num_28, 12);
            place_slot(1, 6, 162, 111, 68, false, &font_num_28, 12);
            place_slot(2, 123, 162, 111, 68, false, &font_num_28, 12);
            place_slot(3, 6, 234, 111, 68, false, &font_num_28, 12);
            place_slot(4, 123, 234, 111, 68, false, &font_num_28, 12);
        } else {
            place_slot(0, 6, 26, 228, 62, true, BIKE_FONT_G6, 12);
            place_slot(1, 6, 93, 111, 78, false, BIKE_FONT_G6, 12);
            place_slot(2, 123, 93, 111, 78, false, BIKE_FONT_G6, 12);
            place_slot(3, 6, 176, 111, 78, false, BIKE_FONT_G6, 12);
            place_slot(4, 123, 176, 111, 78, false, BIKE_FONT_G6, 12);
            place_slot(5, 6, 259, 228, 46, true, &font_num_28, 12);
        }
    }

    bool show_dots = !map && !zoom && !popup_on;
    for (int i = 0; i < 6; i++) {
        if (show_dots) {
            lv_obj_clear_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
            bool on = k_cycle[i] == layout;
            lv_obj_set_size(dots[i], on ? 14 : 5, 5);
            lv_obj_set_style_bg_color(dots[i], lv_color_hex(on ? (bike_theme_saving() ? BIKE_HEX_SAVE_FG : 0xFFFFFF)
                                                               : (bike_theme_saving() ? BIKE_HEX_SAVE_BORDER : 0x3A4456)),
                                      0);
        } else {
            lv_obj_add_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    int dot_x = 96;
    for (int i = 0; i < 6; i++) {
        lv_obj_set_pos(dots[i], dot_x, 309);
        dot_x += (k_cycle[i] == layout ? 14 : 5) + 5;
    }

    if (pill_on) {
        lv_obj_clear_flag(nav_banner, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(nav_banner, 108, 30);
        lv_obj_set_pos(nav_banner, 8, 26);
        lv_obj_set_style_radius(nav_banner, 14, 0);
        lv_obj_set_style_bg_color(nav_banner, lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_CARD : 0x0C111B), 0);
        lv_obj_set_style_bg_grad_color(nav_banner, lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_CARD : 0x0C111B), 0);
        lv_obj_set_style_bg_opa(nav_banner, LV_OPA_90, 0);
        lv_obj_set_style_border_color(nav_banner, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_opa(nav_banner, LV_OPA_20, 0);
        lv_obj_set_style_border_width(nav_banner, 1, 0);
        lv_obj_set_pos(nav_icon, 8, 6);
        lv_obj_set_style_text_font(lbl_nav_dist, &font_ui_14, 0);
        lv_obj_set_pos(lbl_nav_dist, 32, 7);
        lv_obj_set_width(lbl_nav_dist, 70);
        lv_obj_add_flag(lbl_nav_street, LV_OBJ_FLAG_HIDDEN);
        shown_turn = BIKE_TURN_ARRIVE;
    } else {
        lv_obj_set_size(nav_banner, 228, 62);
        lv_obj_set_pos(nav_banner, 6, 24);
        lv_obj_add_flag(lbl_nav_street, LV_OBJ_FLAG_HIDDEN);
    }

    shown_layout = layout;
    memcpy(shown_slots, g_app->ui.slot, BIKE_FIELD_SLOTS);
    last_map_zoom = -1;
    (void)slots;
}

static void apply_theme(void)
{
    bool save = g_app && bike_power_muted_theme(&g_app->ui);
    bike_theme_set_saving(save);
    shown_spare = save;
    style_screen(scr_ride);
    style_screen(scr_menu);
    style_screen(scr_picker);
    style_screen(scr_sens);
    if (scr_power) {
        style_screen(scr_power);
    }
    if (scr_adv) {
        style_screen(scr_adv);
    }
    if (save) {
        lv_obj_add_flag(gps_icon, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(eco_icon, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(batt_body, 9, 6);
        lv_obj_set_pos(batt_nub, 28, 9);
        lv_obj_set_pos(eco_icon, 34, 5);
        lv_obj_set_style_text_color(lbl_clock, lv_color_hex(BIKE_HEX_SAVE_FG), 0);
        lv_obj_set_style_bg_color(batt_fill, lv_color_hex(0x3CB87A), 0);
        lv_obj_set_style_border_color(batt_body, lv_color_hex(BIKE_HEX_SAVE_STATUS), 0);
        lv_obj_set_style_bg_color(batt_nub, lv_color_hex(BIKE_HEX_SAVE_STATUS), 0);
    } else {
        lv_obj_clear_flag(gps_icon, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(eco_icon, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(batt_body, 28, 6);
        lv_obj_set_pos(batt_nub, 47, 9);
        lv_obj_set_style_text_color(lbl_clock, lv_color_hex(BIKE_HEX_CLOCK), 0);
        lv_obj_set_style_bg_color(batt_fill, lv_color_hex(BIKE_HEX_OK), 0);
        lv_obj_set_style_border_color(batt_body, lv_color_hex(BIKE_HEX_STATUS), 0);
        lv_obj_set_style_bg_color(batt_nub, lv_color_hex(BIKE_HEX_STATUS), 0);
    }
    if (spare_knob) {
        lv_obj_align(spare_knob, save ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, save ? -2 : 2, 0);
        lv_obj_set_style_bg_color(spare_switch, lv_color_hex(save ? 0x3D6DE8 : 0x303A4C), 0);
    }
    if (g_app && g_app->ui.no_anim) {
        lv_anim_delete_all();
        lv_obj_set_style_anim_duration(scr_ride, 0, 0);
        lv_obj_set_style_anim_duration(scr_menu, 0, 0);
        lv_obj_set_style_anim_duration(scr_picker, 0, 0);
        lv_obj_set_style_anim_duration(scr_sens, 0, 0);
        if (scr_power) {
            lv_obj_set_style_anim_duration(scr_power, 0, 0);
        }
        if (popup) {
            lv_obj_set_style_anim_duration(popup, 0, 0);
        }
    }
    layout_ride();
    bike_map_invalidate();
    last_map_zoom = -1;
}

static void build_status(void)
{
    status = lv_obj_create(lv_layer_top());
    lv_obj_set_size(status, 240, 22);
    lv_obj_set_pos(status, 0, 0);
    lv_obj_set_style_bg_opa(status, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(status, 0, 0);
    lv_obj_set_style_pad_all(status, 0, 0);
    lv_obj_clear_flag(status, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(status, LV_OBJ_FLAG_CLICKABLE);

    gps_icon = make_icon_canvas(status, &gps_icon_buf, 13, 11);
    lv_obj_set_pos(gps_icon, 9, 5);
    draw_wifi_icon(gps_icon, 3);

    batt_body = lv_obj_create(status);
    lv_obj_set_size(batt_body, 18, 10);
    lv_obj_set_pos(batt_body, 28, 6);
    lv_obj_set_style_bg_opa(batt_body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(batt_body, lv_color_hex(BIKE_HEX_STATUS), 0);
    lv_obj_set_style_border_width(batt_body, 1, 0);
    lv_obj_set_style_radius(batt_body, 3, 0);
    lv_obj_set_style_pad_all(batt_body, 1, 0);
    lv_obj_clear_flag(batt_body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(batt_body, LV_OBJ_FLAG_CLICKABLE);
    batt_fill = lv_obj_create(batt_body);
    lv_obj_set_size(batt_fill, 12, 6);
    lv_obj_align(batt_fill, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(batt_fill, lv_color_hex(BIKE_HEX_OK), 0);
    lv_obj_set_style_border_width(batt_fill, 0, 0);
    lv_obj_set_style_radius(batt_fill, 1, 0);
    lv_obj_clear_flag(batt_fill, LV_OBJ_FLAG_SCROLLABLE);
    batt_nub = lv_obj_create(status);
    lv_obj_set_size(batt_nub, 2, 4);
    lv_obj_set_pos(batt_nub, 47, 9);
    lv_obj_set_style_bg_color(batt_nub, lv_color_hex(BIKE_HEX_STATUS), 0);
    lv_obj_set_style_border_width(batt_nub, 0, 0);
    lv_obj_set_style_radius(batt_nub, 1, 0);
    lv_obj_clear_flag(batt_nub, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(batt_nub, LV_OBJ_FLAG_CLICKABLE);

    eco_icon = make_icon_canvas(status, &eco_icon_buf, 12, 12);
    lv_obj_set_pos(eco_icon, 34, 5);
    draw_leaf_icon(eco_icon, 12, lv_color_hex(0x3CB87A));
    lv_obj_add_flag(eco_icon, LV_OBJ_FLAG_HIDDEN);

    lbl_clock = make_label(status, BIKE_FONT_CLOCK, lv_color_hex(BIKE_HEX_CLOCK));
    lv_label_set_text(lbl_clock, "10:10");
    lv_obj_align(lbl_clock, LV_ALIGN_TOP_RIGHT, -9, 4);
}

static lv_obj_t *make_float_btn(lv_obj_t *parent)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_set_size(b, 28, 28);
    lv_obj_set_style_radius(b, 14, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x0A0D12), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_70, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_opa(b, LV_OPA_20, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(b, LV_OBJ_FLAG_EVENT_BUBBLE);
    return b;
}

static void build_ride(void)
{
    scr_ride = lv_obj_create(NULL);
    style_screen(scr_ride);
    bind_input(scr_ride);

    map_buf = malloc(lv_draw_buf_width_to_stride(240, LV_COLOR_FORMAT_NATIVE) * 320);
    map_canvas = lv_canvas_create(scr_ride);
    lv_canvas_set_buffer(map_canvas, map_buf, 240, 250, LV_COLOR_FORMAT_NATIVE);
    lv_obj_set_pos(map_canvas, 0, 0);
    pass_touch(map_canvas);

    compass_btn = make_float_btn(scr_ride);
    lv_obj_set_pos(compass_btn, 8, 29);
    compass_n = make_label(compass_btn, &font_ui_9, lv_color_hex(0xFFFFFF));
    lv_label_set_text(compass_n, "N");
    lv_obj_align(compass_n, LV_ALIGN_TOP_MID, 0, 2);
    lv_obj_t *needle = make_label(compass_btn, &font_ui_9, lv_color_hex(0xFF4D5E));
    lv_label_set_text(needle, "^");
    lv_obj_align(needle, LV_ALIGN_BOTTOM_MID, 0, -1);

    menu_btn = make_float_btn(scr_ride);
    lv_obj_set_pos(menu_btn, 204, 29);
    lv_obj_add_flag(menu_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(menu_btn, btn_menu_cb, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < 3; i++) {
        lv_obj_t *bar = lv_obj_create(menu_btn);
        lv_obj_set_size(bar, 12, 2);
        lv_obj_align(bar, LV_ALIGN_CENTER, 0, -5 + i * 5);
        lv_obj_set_style_bg_color(bar, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_width(bar, 0, 0);
        lv_obj_set_style_radius(bar, 1, 0);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
        pass_touch(bar);
    }

    scale_lbl = make_label(scr_ride, &font_ui_9, lv_color_hex(0xFFFFFF));
    lv_label_set_text(scale_lbl, "300 m");
    scale_bar = lv_obj_create(scr_ride);
    lv_obj_set_size(scale_bar, 42, 5);
    lv_obj_set_style_bg_opa(scale_bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(scale_bar, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(scale_bar, 2, 0);
    lv_obj_set_style_border_side(scale_bar, LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT | LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_radius(scale_bar, 0, 0);
    lv_obj_clear_flag(scale_bar, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(scale_bar);

    metrics = lv_obj_create(scr_ride);
    lv_obj_set_size(metrics, 240, 320);
    lv_obj_set_pos(metrics, 0, 0);
    lv_obj_set_style_bg_opa(metrics, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(metrics, 0, 0);
    lv_obj_set_style_pad_all(metrics, 0, 0);
    lv_obj_clear_flag(metrics, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(metrics);

    for (int i = 0; i < BIKE_FIELD_SLOTS; i++) {
        slot_box[i] = lv_obj_create(metrics);
        style_card(slot_box[i], 12);
        lv_obj_add_flag(slot_box[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(slot_box[i], slot_long_cb, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)i);
        slot_cap[i] = make_label(slot_box[i], &font_ui_9, COL_MUTED);
        slot_val[i] = make_label(slot_box[i], &font_num_28, COL_FG);
        slot_unit[i] = make_label(slot_box[i], &font_ui_9, lv_color_hex(BIKE_HEX_UNIT));
        pass_touch(slot_cap[i]);
        pass_touch(slot_val[i]);
        pass_touch(slot_unit[i]);
    }

    single_box = lv_obj_create(scr_ride);
    lv_obj_set_style_bg_opa(single_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(single_box, 0, 0);
    lv_obj_clear_flag(single_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(single_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(single_box, slot_long_cb, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)0);
    single_cap = make_label(single_box, &font_ui_14, lv_color_hex(BIKE_HEX_SINGLE));
    single_val = make_label(single_box, &font_num_108, COL_FG);
    single_unit = make_label(single_box, &font_ui_18, COL_MUTED);
    lv_obj_add_flag(single_box, LV_OBJ_FLAG_HIDDEN);

    speed_pill = lv_obj_create(scr_ride);
    lv_obj_set_size(speed_pill, 168, 48);
    lv_obj_set_style_radius(speed_pill, 24, 0);
    lv_obj_set_style_bg_color(speed_pill, lv_color_hex(0x090C12), 0);
    lv_obj_set_style_bg_opa(speed_pill, LV_OPA_90, 0);
    lv_obj_set_style_border_color(speed_pill, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_opa(speed_pill, LV_OPA_20, 0);
    lv_obj_set_style_border_width(speed_pill, 1, 0);
    lv_obj_clear_flag(speed_pill, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(speed_pill, 0, 0);
    pill_cap = make_label(speed_pill, &font_ui_9, COL_MUTED);
    lv_label_set_text(pill_cap, bike_tr(STR_CAP_SPEED));
    lv_obj_set_pos(pill_cap, 16, 18);
    pill_val = make_label(speed_pill, &font_num_32, COL_FG);
    lv_obj_set_pos(pill_val, 52, 6);
    pill_unit = make_label(speed_pill, &font_ui_12, lv_color_hex(0xB4BFCE));
    lv_label_set_text(pill_unit, bike_tr(STR_UNIT_KMH));
    lv_obj_set_pos(pill_unit, 118, 18);
    lv_obj_add_flag(speed_pill, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < 6; i++) {
        dots[i] = lv_obj_create(scr_ride);
        lv_obj_set_size(dots[i], 5, 5);
        lv_obj_set_style_radius(dots[i], 3, 0);
        lv_obj_set_style_border_width(dots[i], 0, 0);
        lv_obj_clear_flag(dots[i], LV_OBJ_FLAG_SCROLLABLE);
        pass_touch(dots[i]);
    }

    nav_banner = lv_obj_create(scr_ride);
    lv_obj_set_size(nav_banner, 228, 62);
    lv_obj_set_pos(nav_banner, 6, 24);
    lv_obj_set_style_radius(nav_banner, 14, 0);
    lv_obj_set_style_bg_color(nav_banner, lv_color_hex(0x2458E5), 0);
    lv_obj_set_style_bg_grad_color(nav_banner, lv_color_hex(0x153BAA), 0);
    lv_obj_set_style_bg_grad_dir(nav_banner, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_border_width(nav_banner, 0, 0);
    lv_obj_set_style_pad_all(nav_banner, 0, 0);
    lv_obj_clear_flag(nav_banner, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(nav_banner);
    nav_icon = make_icon_canvas(nav_banner, &nav_icon_buf, 36, 36);
    lv_obj_align(nav_icon, LV_ALIGN_LEFT_MID, 10, 0);
    lbl_nav_dist = make_label(nav_banner, &font_ui_26, COL_FG);
    lv_obj_set_pos(lbl_nav_dist, 54, 6);
    lv_obj_set_width(lbl_nav_dist, 160);
    lv_label_set_long_mode(lbl_nav_dist, LV_LABEL_LONG_CLIP);
    lbl_nav_street = make_label(nav_banner, &font_ui_14, lv_color_hex(0xE0E8FF));
    lv_obj_set_pos(lbl_nav_street, 54, 36);
    lv_obj_set_width(lbl_nav_street, 160);
    lv_label_set_long_mode(lbl_nav_street, LV_LABEL_LONG_DOT);
    lv_obj_add_flag(nav_banner, LV_OBJ_FLAG_HIDDEN);

#ifdef BIKE_SIM_DEMO
    demo_btn = lv_button_create(scr_ride);
    lv_obj_set_size(demo_btn, 46, 16);
    lv_obj_align(demo_btn, LV_ALIGN_BOTTOM_RIGHT, -6, -68);
    lv_obj_set_style_bg_color(demo_btn, lv_color_hex(0x141A23), 0);
    lv_obj_set_style_bg_opa(demo_btn, LV_OPA_80, 0);
    lv_obj_set_style_radius(demo_btn, 8, 0);
    lv_obj_set_style_shadow_width(demo_btn, 0, 0);
    demo_lbl = lv_label_create(demo_btn);
    lv_label_set_text(demo_lbl, bike_tr(STR_DEMO));
    lv_obj_set_style_text_font(demo_lbl, &font_ui_9, 0);
    lv_obj_center(demo_lbl);
    lv_obj_add_event_cb(demo_btn, btn_demo_cb, LV_EVENT_CLICKED, NULL);
#endif

    tur_scrim = lv_obj_create(scr_ride);
    lv_obj_set_size(tur_scrim, 240, 320);
    lv_obj_set_style_bg_color(tur_scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(tur_scrim, LV_OPA_60, 0);
    lv_obj_set_style_border_width(tur_scrim, 0, 0);
    lv_obj_add_flag(tur_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(tur_scrim, btn_close_tur_cb, LV_EVENT_CLICKED, NULL);

    tur_sheet = lv_obj_create(scr_ride);
    lv_obj_set_size(tur_sheet, 240, 192);
    lv_obj_align(tur_sheet, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(tur_sheet, lv_color_hex(BIKE_HEX_SHEET), 0);
    lv_obj_set_style_radius(tur_sheet, 20, 0);
    lv_obj_set_style_border_color(tur_sheet, lv_color_hex(0x2A3445), 0);
    lv_obj_set_style_border_width(tur_sheet, 1, 0);
    lv_obj_set_style_pad_all(tur_sheet, 0, 0);
    lv_obj_clear_flag(tur_sheet, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(tur_sheet, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *handle = lv_obj_create(tur_sheet);
    lv_obj_set_size(handle, 32, 4);
    lv_obj_align(handle, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_style_bg_color(handle, lv_color_hex(0x465166), 0);
    lv_obj_set_style_border_width(handle, 0, 0);
    lv_obj_set_style_radius(handle, 2, 0);
    tur_title = make_label(tur_sheet, &font_ui_17, COL_FG);
    lv_label_set_text(tur_title, bike_tr(STR_RIDE));
    lv_obj_align(tur_title, LV_ALIGN_TOP_LEFT, 14, 24);
    lbl_tur_time = make_label(tur_sheet, &font_ui_12, lv_color_hex(0xC1CAD8));
    lv_label_set_text(lbl_tur_time, "0:00:00");
    lv_obj_align(lbl_tur_time, LV_ALIGN_TOP_RIGHT, -14, 28);
    tur_rec_dot = lv_obj_create(tur_sheet);
    lv_obj_set_size(tur_rec_dot, 7, 7);
    lv_obj_set_style_radius(tur_rec_dot, 4, 0);
    lv_obj_set_style_bg_color(tur_rec_dot, lv_color_hex(0xFF4D5E), 0);
    lv_obj_set_style_border_width(tur_rec_dot, 0, 0);
    lv_obj_set_style_pad_all(tur_rec_dot, 0, 0);
    lv_obj_clear_flag(tur_rec_dot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(tur_rec_dot, LV_ALIGN_TOP_RIGHT, -68, 32);

    const char *acts[] = {bike_tr(STR_REC), bike_tr(STR_PAUSE), bike_tr(STR_LAP), bike_tr(STR_STOP)};
    lv_event_cb_t cbs[] = {btn_rec_cb, btn_pause_cb, btn_lap_cb, btn_stop_cb};
    uint32_t cols[] = {0xF02D58, 0x293342, 0x293342, 0x351B24};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = lv_button_create(tur_sheet);
        lv_obj_set_size(b, 52, 76);
        lv_obj_set_pos(b, 10 + i * 57, 56);
        lv_obj_set_style_bg_color(b, lv_color_hex(cols[i]), 0);
        lv_obj_set_style_radius(b, 15, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_all(b, 0, 0);
        if (i == 3) {
            lv_obj_set_style_border_color(b, lv_color_hex(0xFF4D5E), 0);
            lv_obj_set_style_border_opa(b, LV_OPA_50, 0);
            lv_obj_set_style_border_width(b, 1, 0);
        }
        lv_obj_t *icon = lv_obj_create(b);
        lv_obj_set_style_border_width(icon, 0, 0);
        lv_obj_set_style_bg_color(icon, i == 3 ? lv_color_hex(0xFF7480) : lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_pad_all(icon, 0, 0);
        lv_obj_clear_flag(icon, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
        if (i == 0) {
            lv_obj_set_size(icon, 16, 16);
            lv_obj_set_style_radius(icon, 8, 0);
            lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 16);
        } else if (i == 1) {
            lv_obj_set_size(icon, 16, 16);
            lv_obj_set_style_bg_opa(icon, LV_OPA_TRANSP, 0);
            lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 16);
            for (int p = 0; p < 2; p++) {
                lv_obj_t *bar = lv_obj_create(icon);
                lv_obj_set_size(bar, 5, 16);
                lv_obj_set_pos(bar, p * 11, 0);
                lv_obj_set_style_bg_color(bar, lv_color_hex(0xFFFFFF), 0);
                lv_obj_set_style_border_width(bar, 0, 0);
                lv_obj_set_style_radius(bar, 1, 0);
                lv_obj_set_style_pad_all(bar, 0, 0);
                lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
            }
        } else if (i == 2) {
            lv_obj_set_size(icon, 16, 16);
            lv_obj_set_style_bg_opa(icon, LV_OPA_TRANSP, 0);
            lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 16);
            lv_obj_t *pole = lv_obj_create(icon);
            lv_obj_set_size(pole, 2, 16);
            lv_obj_set_pos(pole, 1, 0);
            lv_obj_set_style_bg_color(pole, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_border_width(pole, 0, 0);
            lv_obj_set_style_radius(pole, 1, 0);
            lv_obj_clear_flag(pole, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *flag = lv_obj_create(icon);
            lv_obj_set_size(flag, 11, 8);
            lv_obj_set_pos(flag, 3, 1);
            lv_obj_set_style_bg_color(flag, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_border_width(flag, 0, 0);
            lv_obj_set_style_radius(flag, 1, 0);
            lv_obj_clear_flag(flag, LV_OBJ_FLAG_SCROLLABLE);
        } else {
            lv_obj_set_size(icon, 14, 14);
            lv_obj_set_style_radius(icon, 2, 0);
            lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 17);
        }
        lv_obj_t *l = lv_label_create(b);
        tur_acts[i] = l;
        lv_label_set_text(l, acts[i]);
        lv_obj_set_style_text_font(l, &font_ui_11, 0);
        lv_obj_set_style_text_color(l, i == 3 ? lv_color_hex(0xFF7480) : lv_color_hex(0xFFFFFF), 0);
        lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -12);
        lv_obj_add_event_cb(b, cbs[i], LV_EVENT_CLICKED, NULL);
    }
    lv_obj_t *luk = lv_button_create(tur_sheet);
    lv_obj_set_size(luk, 220, 36);
    lv_obj_align(luk, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_set_style_bg_color(luk, lv_color_hex(0x1B2330), 0);
    lv_obj_set_style_radius(luk, 12, 0);
    lv_obj_set_style_shadow_width(luk, 0, 0);
    tur_close = lv_label_create(luk);
    lv_obj_t *luk_l = tur_close;
    lv_label_set_text(luk_l, bike_tr(STR_CLOSE));
    lv_obj_set_style_text_color(luk_l, lv_color_hex(0xC1CAD8), 0);
    lv_obj_center(luk_l);
    lv_obj_add_event_cb(luk, btn_close_tur_cb, LV_EVENT_CLICKED, NULL);
}

static void build_popup(void)
{
    popup = lv_obj_create(lv_layer_top());
    lv_obj_set_size(popup, 228, 78);
    lv_obj_set_pos(popup, 6, 24);
    lv_obj_set_style_radius(popup, 16, 0);
    lv_obj_set_style_bg_color(popup, lv_color_hex(0x0C111B), 0);
    lv_obj_set_style_bg_opa(popup, LV_OPA_90, 0);
    lv_obj_set_style_border_color(popup, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_opa(popup, LV_OPA_20, 0);
    lv_obj_set_style_border_width(popup, 1, 0);
    lv_obj_set_style_pad_all(popup, 0, 0);
    lv_obj_clear_flag(popup, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(popup, LV_OBJ_FLAG_HIDDEN);

    popup_tile = lv_obj_create(popup);
    lv_obj_set_size(popup_tile, 49, 49);
    lv_obj_set_pos(popup_tile, 9, 8);
    lv_obj_set_style_radius(popup_tile, 12, 0);
    lv_obj_set_style_bg_color(popup_tile, lv_color_hex(0x2B60EF), 0);
    lv_obj_set_style_bg_grad_color(popup_tile, lv_color_hex(0x1B43C4), 0);
    lv_obj_set_style_bg_grad_dir(popup_tile, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(popup_tile, 0, 0);
    lv_obj_clear_flag(popup_tile, LV_OBJ_FLAG_SCROLLABLE);
    popup_icon = make_icon_canvas(popup_tile, &popup_icon_buf, 37, 37);
    lv_obj_center(popup_icon);

    lbl_pop_dist = make_label(popup, &font_ui_28, COL_FG);
    lv_obj_set_pos(lbl_pop_dist, 68, 8);
    lbl_pop_street = make_label(popup, &font_ui_14, lv_color_hex(0xE4EAF5));
    lv_obj_set_pos(lbl_pop_street, 68, 38);

    pop_track = lv_obj_create(popup);
    lv_obj_set_size(pop_track, 210, 4);
    lv_obj_set_pos(pop_track, 9, 64);
    lv_obj_set_style_bg_color(pop_track, lv_color_hex(0x2D374A), 0);
    lv_obj_set_style_bg_opa(pop_track, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(pop_track, 4, 0);
    lv_obj_set_style_border_width(pop_track, 0, 0);
    lv_obj_set_style_pad_all(pop_track, 0, 0);
    lv_obj_clear_flag(pop_track, LV_OBJ_FLAG_SCROLLABLE);
    pop_fill = lv_obj_create(pop_track);
    lv_obj_set_size(pop_fill, 105, 4);
    lv_obj_set_pos(pop_fill, 0, 0);
    lv_obj_set_style_bg_color(pop_fill, lv_color_hex(BIKE_HEX_ROUTE), 0);
    lv_obj_set_style_bg_opa(pop_fill, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(pop_fill, 4, 0);
    lv_obj_set_style_border_width(pop_fill, 0, 0);
    lv_obj_set_style_pad_all(pop_fill, 0, 0);
    lv_obj_clear_flag(pop_fill, LV_OBJ_FLAG_SCROLLABLE);

    zoom_buf = malloc(lv_draw_buf_width_to_stride(218, LV_COLOR_FORMAT_NATIVE) * 150);
    zoom_map = lv_canvas_create(popup);
    lv_canvas_set_buffer(zoom_map, zoom_buf, 218, 150, LV_COLOR_FORMAT_NATIVE);
    lv_obj_set_pos(zoom_map, 5, 62);
    lv_obj_set_style_radius(zoom_map, 11, 0);
    lv_obj_set_style_clip_corner(zoom_map, true, 0);
    lv_obj_add_flag(zoom_map, LV_OBJ_FLAG_HIDDEN);
    zoom_badge = make_label(popup, &font_ui_9, lv_color_hex(0xE1E6EF));
    lv_label_set_text(zoom_badge, bike_tr(STR_ZOOM_BADGE));
    lv_obj_set_style_bg_color(zoom_badge, lv_color_hex(0x0A0E15), 0);
    lv_obj_set_style_bg_opa(zoom_badge, LV_OPA_90, 0);
    lv_obj_set_style_pad_hor(zoom_badge, 6, 0);
    lv_obj_set_style_pad_ver(zoom_badge, 3, 0);
    lv_obj_set_style_radius(zoom_badge, 5, 0);
    lv_obj_set_pos(zoom_badge, 150, 68);
    lv_obj_add_flag(zoom_badge, LV_OBJ_FLAG_HIDDEN);
    zoom_scale = make_label(popup, &font_ui_9, lv_color_hex(0xE1E6EF));
    lv_label_set_text(zoom_scale, "20 m");
    lv_obj_set_pos(zoom_scale, 16, 128);
    lv_obj_add_flag(zoom_scale, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *make_row(lv_obj_t *parent, int y, const char *title, lv_event_cb_t cb, int id)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_size(row, 228, 31);
    lv_obj_set_pos(row, 6, y);
    style_card(row, 10);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(row, cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);
    lv_obj_t *lab = make_label(row, &font_ui_13, COL_FG);
    lv_label_set_text(lab, title);
    lv_obj_align(lab, LV_ALIGN_LEFT_MID, 11, 0);
    return row;
}

static const char *power_feat_name(int feat)
{
    static const bike_str_id_t names[] = {STR_BACKLIGHT, STR_AUTO_DIM, STR_STATIC_MAP, STR_NO_ANIM, STR_LOW_CPU,
                                          STR_GPS_SAVE, STR_FIELDS_1HZ, STR_WIFI_OFF, STR_STREET_NAMES};
    return bike_tr(names[feat]);
}

static void power_feat_value(int feat, char *buf, size_t n)
{
    const bike_ui_config_t *ui = &g_app->ui;
    switch (feat) {
    case BIKE_PWR_FEAT_BACKLIGHT:
        snprintf(buf, n, "%u%%", ui->backlight_pct);
        break;
    case BIKE_PWR_FEAT_AUTODIM:
        snprintf(buf, n, "%s", ui->auto_dim ? bike_tr(STR_ON) : bike_tr(STR_OFF));
        break;
    case BIKE_PWR_FEAT_STATIC:
        if (ui->static_map) {
            snprintf(buf, n, "%u %s", ui->static_heading_deg, bike_tr(STR_DEG));
        } else {
            snprintf(buf, n, "%s", bike_tr(STR_OFF));
        }
        break;
    case BIKE_PWR_FEAT_ROADS:
        snprintf(buf, n, "%s", ui->road_names == BIKE_ROAD_NAMES_ALL
                                   ? bike_tr(STR_ROADS_ALL)
                                   : ui->road_names == BIKE_ROAD_NAMES_NONE ? bike_tr(STR_ROADS_NONE)
                                                                            : bike_tr(STR_ROADS_FEW));
        break;
    default: {
        uint8_t on = 0;
        if (feat == BIKE_PWR_FEAT_ANIM) {
            on = ui->no_anim;
        } else if (feat == BIKE_PWR_FEAT_CPU) {
            on = ui->low_cpu;
        } else if (feat == BIKE_PWR_FEAT_GPS) {
            on = ui->gps_save;
        } else if (feat == BIKE_PWR_FEAT_FIELDS) {
            on = ui->fields_1hz;
        } else if (feat == BIKE_PWR_FEAT_WIFI) {
            on = ui->wifi_off;
        }
        snprintf(buf, n, "%s", on ? bike_tr(STR_ON) : bike_tr(STR_OFF));
        break;
    }
    }
}

static void power_commit(void)
{
    bike_power_mark_custom(&g_app->ui);
    persist_ui();
    apply_theme();
    bike_map_invalidate();
    last_map_zoom = -1;
}

static void power_preset_cb(lv_event_t *e)
{
    int preset = (int)(intptr_t)lv_event_get_user_data(e);
    if (g_app == NULL || preset > BIKE_POWER_LONG) {
        return;
    }
    bike_power_apply_preset(&g_app->ui, (uint8_t)preset);
    persist_ui();
    apply_theme();
    bike_map_invalidate();
    last_map_zoom = -1;
}

static void power_row_cb(lv_event_t *e)
{
    int feat = (int)(intptr_t)lv_event_get_user_data(e);
    if (g_app == NULL) {
        return;
    }
    bike_ui_config_t *ui = &g_app->ui;
    if (feat == BIKE_PWR_FEAT_BACKLIGHT) {
        if (ui->backlight_pct >= 100) {
            ui->backlight_pct = 60;
        } else if (ui->backlight_pct >= 60) {
            ui->backlight_pct = 45;
        } else if (ui->backlight_pct >= 45) {
            ui->backlight_pct = 30;
        } else {
            ui->backlight_pct = 100;
        }
    } else if (feat == BIKE_PWR_FEAT_AUTODIM) {
        ui->auto_dim = ui->auto_dim ? 0 : 1;
    } else if (feat == BIKE_PWR_FEAT_STATIC) {
        if (!ui->static_map) {
            ui->static_map = 1;
            ui->static_heading_deg = 30;
        } else if (ui->static_heading_deg == 30) {
            ui->static_heading_deg = 60;
        } else if (ui->static_heading_deg == 60) {
            ui->static_heading_deg = 90;
        } else {
            ui->static_map = 0;
            ui->static_heading_deg = 30;
        }
    } else if (feat == BIKE_PWR_FEAT_ANIM) {
        ui->no_anim = ui->no_anim ? 0 : 1;
    } else if (feat == BIKE_PWR_FEAT_CPU) {
        ui->low_cpu = ui->low_cpu ? 0 : 1;
    } else if (feat == BIKE_PWR_FEAT_GPS) {
        ui->gps_save = ui->gps_save ? 0 : 1;
    } else if (feat == BIKE_PWR_FEAT_FIELDS) {
        ui->fields_1hz = ui->fields_1hz ? 0 : 1;
    } else if (feat == BIKE_PWR_FEAT_WIFI) {
        ui->wifi_off = ui->wifi_off ? 0 : 1;
    } else if (feat == BIKE_PWR_FEAT_ROADS) {
        ui->road_names = (uint8_t)((ui->road_names + 1) % 3);
    }
    power_commit();
}

static void refresh_power(void)
{
    if ((!power_open && !adv_open) || g_app == NULL || scr_power == NULL) {
        return;
    }
    bike_power_estimate_t est;
    bike_power_estimate_t internal;
    bool module = bike_board_battery_module_attached();
    bike_power_estimate(&g_app->ui, g_app->battery_pct, module, false, &est);
    bike_power_estimate(&g_app->ui, g_app->battery_pct, false, false, &internal);
    char buf[72];
    snprintf(buf, sizeof(buf), "%d%%", (int)(g_app->battery_pct + 0.5f));
    set_text_if_changed(power_pct, buf);
    {
        char hours[24];
        bike_power_format_hours(internal.remain_min, hours, sizeof(hours));
        if (module) {
            char mod[24];
            bike_power_format_hours(est.remain_min, mod, sizeof(mod));
            snprintf(buf, sizeof(buf), bike_tr(STR_MODULE_PAIR), hours, mod);
        } else {
            snprintf(buf, sizeof(buf), bike_tr(STR_REMAIN_LEFT), hours);
        }
        set_text_if_changed(power_remain, buf);
    }
    if (adv_remain) {
        bike_power_format_remain(est.remain_min, buf, sizeof(buf));
        set_text_if_changed(adv_remain, buf);
    }
    if (module) {
        snprintf(buf, sizeof(buf), "%s", bike_tr(STR_CAP_MODULE));
    } else {
        int mv = bike_board_battery_mv();
        if (mv > 0) {
            snprintf(buf, sizeof(buf), bike_tr(STR_CAP_INTERNAL_V), mv / 1000, (mv % 1000) / 10);
        } else {
            snprintf(buf, sizeof(buf), "%s", bike_tr(STR_CAP_INTERNAL));
        }
    }
    set_text_if_changed(power_cap, buf);

    float parts[5] = {est.screen_ma, est.cpu_ma, est.gps_ma, est.ble_ma, est.wifi_ma};
    uint32_t colors[5] = {0xF0C14A, 0x4C7DFF, 0x34D27B, 0xC084FC, 0xFF4D5E};
    int x = 0;
    float total = est.total_ma > 1.0f ? est.total_ma : 1.0f;
    for (int i = 0; i < 5; i++) {
        int w = (int)(parts[i] / total * 216.0f + 0.5f);
        if (i == 4) {
            w = 216 - x;
        }
        if (w < 0) {
            w = 0;
        }
        lv_obj_set_pos(power_bar[i], x, 0);
        lv_obj_set_width(power_bar[i], w > 0 ? w : 1);
        lv_obj_set_style_bg_color(power_bar[i], lv_color_hex(colors[i]), 0);
        if (w <= 0) {
            lv_obj_add_flag(power_bar[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(power_bar[i], LV_OBJ_FLAG_HIDDEN);
        }
        x += w;
    }
    snprintf(buf, sizeof(buf), bike_tr(STR_PWR_LEGEND_LIVE), est.screen_ma, est.cpu_ma, est.gps_ma, est.ble_ma,
             est.wifi_ma);
    set_text_if_changed(power_legend, buf);

    uint8_t preset = bike_power_detect_preset(&g_app->ui);
    for (int i = 0; i < 3; i++) {
        bool on = preset == (uint8_t)i;
        lv_obj_set_style_bg_color(power_preset_btn[i], lv_color_hex(on ? 0x1B2540 : BIKE_HEX_CARD), 0);
        lv_obj_set_style_border_color(power_preset_btn[i], lv_color_hex(on ? 0x4C7DFF : BIKE_HEX_BORDER), 0);
        if (power_preset_hrs[i]) {
            bike_ui_config_t choice = g_app->ui;
            bike_power_estimate_t one;
            bike_power_apply_preset(&choice, (uint8_t)i);
            bike_power_estimate(&choice, g_app->battery_pct, module, false, &one);
            bike_power_format_hours(one.remain_min, buf, sizeof(buf));
            set_text_if_changed(power_preset_hrs[i], buf);
        }
    }
    if (power_custom_lbl) {
        if (preset == BIKE_POWER_CUSTOM) {
            lv_obj_clear_flag(power_custom_lbl, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(power_custom_lbl, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (!adv_open) {
        return;
    }
    for (int i = 0; i < BIKE_PWR_FEAT_COUNT; i++) {
        power_feat_value(i, buf, sizeof(buf));
        set_text_if_changed(power_vals[i], buf);
        float save_ma = bike_power_feature_save_ma(&g_app->ui, i);
        int save_min = bike_power_feature_save_min(&g_app->ui, g_app->battery_pct, module, i);
        if (save_ma > -0.4f && save_ma < 0.4f) {
            save_ma = bike_power_feature_offer_ma(&g_app->ui, i);
            save_min = bike_power_feature_offer_min(&g_app->ui, g_app->battery_pct, module, i);
        }
        if (save_ma > 0.4f) {
            if (save_min >= 60) {
                snprintf(buf, sizeof(buf), bike_tr(STR_SAVE_H), save_ma, (save_min + 30) / 60);
            } else if (save_min > 0) {
                snprintf(buf, sizeof(buf), bike_tr(STR_SAVE_MIN), save_ma, save_min);
            } else {
                snprintf(buf, sizeof(buf), bike_tr(STR_SAVE_MA), save_ma);
            }
        } else if (save_ma < -0.4f) {
            snprintf(buf, sizeof(buf), bike_tr(STR_COST_MA), -save_ma);
        } else {
            snprintf(buf, sizeof(buf), "%s", bike_tr(STR_ZERO_MA));
        }
        set_text_if_changed(power_save[i], buf);
    }
}

static void open_avanceret(lv_event_t *e)
{
    (void)e;
    power_open = false;
    adv_open = true;
    load_screen_now(scr_adv);
    lv_obj_move_foreground(status);
    refresh_power();
}

static void build_power(void)
{
    scr_power = lv_obj_create(NULL);
    style_screen(scr_power);
    lv_obj_t *back = make_label(scr_power, &font_ui_17, COL_FG);
    lv_label_set_text(back, "<");
    lv_obj_set_pos(back, 10, 26);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, btn_back_cb, LV_EVENT_CLICKED, NULL);
    power_title = make_label(scr_power, &font_ui_17, COL_FG);
    lv_label_set_text(power_title, bike_tr(STR_POWER));
    lv_obj_set_pos(power_title, 28, 26);
    power_custom_lbl = make_label(scr_power, &font_ui_9, lv_color_hex(0xF0C14A));
    lv_label_set_text(power_custom_lbl, bike_tr(STR_PRESET_CUSTOM));
    lv_obj_align(power_custom_lbl, LV_ALIGN_TOP_RIGHT, -8, 30);
    lv_obj_add_flag(power_custom_lbl, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *card = lv_obj_create(scr_power);
    lv_obj_set_size(card, 224, 44);
    lv_obj_set_pos(card, 8, 48);
    style_card(card, 12);
    power_pct = make_label(card, &font_ui_17, COL_FG);
    lv_label_set_text(power_pct, "100%");
    lv_obj_set_pos(power_pct, 10, 2);
    power_remain = make_label(card, &font_ui_11, COL_FG);
    lv_label_set_text(power_remain, "");
    lv_obj_set_pos(power_remain, 62, 6);
    lv_obj_set_width(power_remain, 154);
    lv_label_set_long_mode(power_remain, LV_LABEL_LONG_CLIP);
    power_cap = make_label(card, &font_ui_9, COL_MUTED);
    lv_label_set_text(power_cap, bike_tr(STR_CAP_INTERNAL));
    lv_obj_set_pos(power_cap, 10, 26);

    lv_obj_t *bar = lv_obj_create(scr_power);
    lv_obj_set_size(bar, 216, 8);
    lv_obj_set_pos(bar, 12, 98);
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_set_style_radius(bar, 4, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < 5; i++) {
        power_bar[i] = lv_obj_create(bar);
        lv_obj_set_size(power_bar[i], 20, 8);
        lv_obj_set_style_radius(power_bar[i], 2, 0);
        lv_obj_set_style_border_width(power_bar[i], 0, 0);
        lv_obj_set_style_pad_all(power_bar[i], 0, 0);
        lv_obj_clear_flag(power_bar[i], LV_OBJ_FLAG_SCROLLABLE);
    }
    power_legend = make_label(scr_power, &font_ui_9, COL_MUTED);
    lv_label_set_text(power_legend, bike_tr(STR_PWR_LEGEND));
    lv_obj_set_pos(power_legend, 10, 108);
    lv_obj_set_width(power_legend, 220);
    lv_label_set_long_mode(power_legend, LV_LABEL_LONG_CLIP);

    const char *presets[] = {bike_tr(STR_PRESET_NORMAL), bike_tr(STR_PRESET_SAVER), bike_tr(STR_PRESET_LONG)};
    for (int i = 0; i < 3; i++) {
        power_preset_btn[i] = lv_obj_create(scr_power);
        lv_obj_set_size(power_preset_btn[i], 224, 46);
        lv_obj_set_pos(power_preset_btn[i], 8, 126 + i * 52);
        style_card(power_preset_btn[i], 12);
        lv_obj_add_flag(power_preset_btn[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(power_preset_btn[i], power_preset_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        power_preset_labs[i] = make_label(power_preset_btn[i], &font_ui_16, COL_FG);
        lv_label_set_text(power_preset_labs[i], presets[i]);
        lv_obj_align(power_preset_labs[i], LV_ALIGN_LEFT_MID, 12, 0);
        power_preset_hrs[i] = make_label(power_preset_btn[i], &font_ui_13, COL_MUTED);
        lv_label_set_text(power_preset_hrs[i], "");
        lv_obj_align(power_preset_hrs[i], LV_ALIGN_RIGHT_MID, -12, 0);
    }

    lv_obj_t *adv = lv_obj_create(scr_power);
    lv_obj_set_size(adv, 224, 32);
    lv_obj_set_pos(adv, 8, 284);
    style_card(adv, 10);
    lv_obj_add_flag(adv, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(adv, open_avanceret, LV_EVENT_CLICKED, NULL);
    power_adv_lab = make_label(adv, &font_ui_13, COL_FG);
    lv_label_set_text(power_adv_lab, bike_tr(STR_ADVANCED));
    lv_obj_align(power_adv_lab, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_t *chev = make_label(adv, &font_ui_12, lv_color_hex(0x8490A3));
    lv_label_set_text(chev, ">");
    lv_obj_align(chev, LV_ALIGN_RIGHT_MID, -10, 0);
}

static void build_avanceret(void)
{
    scr_adv = lv_obj_create(NULL);
    style_screen(scr_adv);
    lv_obj_t *back = make_label(scr_adv, &font_ui_17, COL_FG);
    lv_label_set_text(back, "<");
    lv_obj_set_pos(back, 10, 26);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, btn_back_cb, LV_EVENT_CLICKED, NULL);
    adv_title = make_label(scr_adv, &font_ui_17, COL_FG);
    lv_label_set_text(adv_title, bike_tr(STR_ADVANCED));
    lv_obj_set_pos(adv_title, 28, 26);
    adv_remain = make_label(scr_adv, &font_ui_11, COL_MUTED);
    lv_label_set_text(adv_remain, "");
    lv_obj_set_pos(adv_remain, 10, 50);
    lv_obj_set_width(adv_remain, 220);
    lv_label_set_long_mode(adv_remain, LV_LABEL_LONG_CLIP);

    power_list = lv_obj_create(scr_adv);
    lv_obj_set_size(power_list, 240, 248);
    lv_obj_set_pos(power_list, 0, 70);
    lv_obj_set_style_bg_opa(power_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(power_list, 0, 0);
    lv_obj_set_style_pad_all(power_list, 0, 0);
    lv_obj_set_scroll_dir(power_list, LV_DIR_VER);
    lv_obj_add_flag(power_list, LV_OBJ_FLAG_SCROLLABLE);

    for (int i = 0; i < BIKE_PWR_FEAT_COUNT; i++) {
        power_rows[i] = lv_obj_create(power_list);
        lv_obj_set_size(power_rows[i], 224, 36);
        lv_obj_set_pos(power_rows[i], 8, i * 40);
        style_card(power_rows[i], 10);
        lv_obj_add_flag(power_rows[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(power_rows[i], power_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        power_names[i] = make_label(power_rows[i], &font_ui_12, COL_FG);
        lv_label_set_text(power_names[i], power_feat_name(i));
        lv_obj_set_pos(power_names[i], 8, 3);
        lv_obj_set_width(power_names[i], 140);
        lv_label_set_long_mode(power_names[i], LV_LABEL_LONG_DOT);
        power_save[i] = make_label(power_rows[i], &font_ui_9, COL_MUTED);
        lv_label_set_text(power_save[i], "0 mA");
        lv_obj_set_pos(power_save[i], 8, 19);
        power_vals[i] = make_label(power_rows[i], &font_ui_12, COL_MUTED);
        lv_label_set_text(power_vals[i], bike_tr(STR_OFF));
        lv_obj_align(power_vals[i], LV_ALIGN_RIGHT_MID, -8, 0);
    }
}

static void batt_prompt_cb(lv_event_t *e)
{
    int yes = (int)(intptr_t)lv_event_get_user_data(e);
    batt_prompt_done = true;
    force_batt_prompt = false;
    if (batt_prompt) {
        lv_obj_add_flag(batt_prompt, LV_OBJ_FLAG_HIDDEN);
    }
    if (yes && g_app) {
        bike_power_apply_preset(&g_app->ui, BIKE_POWER_SPARE);
        persist_ui();
        apply_theme();
        bike_map_invalidate();
        last_map_zoom = -1;
    }
}

static void build_batt_prompt(void)
{
    batt_prompt = lv_obj_create(lv_layer_top());
    lv_obj_set_size(batt_prompt, 224, 62);
    lv_obj_set_pos(batt_prompt, 8, 196);
    style_card(batt_prompt, 12);
    lv_obj_set_style_bg_color(batt_prompt, lv_color_hex(0x1B2433), 0);
    lv_obj_clear_flag(batt_prompt, LV_OBJ_FLAG_SCROLLABLE);
    batt_msg = make_label(batt_prompt, &font_ui_11, COL_FG);
    lv_label_set_text(batt_msg, bike_tr(STR_BATT_PROMPT));
    lv_obj_t *msg = batt_msg;
    lv_obj_set_pos(msg, 8, 6);
    lv_obj_set_width(msg, 208);
    lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
    lv_obj_t *yes = lv_obj_create(batt_prompt);
    lv_obj_set_size(yes, 96, 26);
    lv_obj_set_pos(yes, 10, 30);
    style_card(yes, 8);
    lv_obj_set_style_bg_color(yes, lv_color_hex(0x1B2540), 0);
    lv_obj_add_flag(yes, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(yes, batt_prompt_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    batt_yes = make_label(yes, &font_ui_12, COL_FG);
    lv_label_set_text(batt_yes, bike_tr(STR_YES));
    lv_obj_t *yes_l = batt_yes;
    lv_obj_center(yes_l);
    lv_obj_t *no = lv_obj_create(batt_prompt);
    lv_obj_set_size(no, 96, 26);
    lv_obj_set_pos(no, 116, 30);
    style_card(no, 8);
    lv_obj_add_flag(no, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(no, batt_prompt_cb, LV_EVENT_CLICKED, (void *)(intptr_t)0);
    batt_no = make_label(no, &font_ui_12, COL_FG);
    lv_label_set_text(batt_no, bike_tr(STR_NO));
    lv_obj_t *no_l = batt_no;
    lv_obj_center(no_l);
    lv_obj_add_flag(batt_prompt, LV_OBJ_FLAG_HIDDEN);
}

static void refresh_batt_prompt(bike_app_t *app)
{
    if (batt_prompt == NULL || app == NULL) {
        return;
    }
    if (app->rec.state == BIKE_REC_RECORDING && seen_rec_state != BIKE_REC_RECORDING) {
        batt_prompt_done = false;
    }
    seen_rec_state = app->rec.state;
    bool ride = lv_screen_active() == scr_ride && !menu_open && !power_open && !adv_open;
    bool normal = bike_power_detect_preset(&app->ui) == BIKE_POWER_NORMAL;
    bool low = app->battery_pct <= 30.5f;
    if (ride && normal && (force_batt_prompt || (low && !batt_prompt_done))) {
        lv_obj_clear_flag(batt_prompt, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(batt_prompt);
    } else {
        lv_obj_add_flag(batt_prompt, LV_OBJ_FLAG_HIDDEN);
    }
}

static void build_menu(void)
{
    scr_menu = lv_obj_create(NULL);
    style_screen(scr_menu);
    lv_obj_t *back = make_label(scr_menu, &font_ui_17, COL_FG);
    lv_label_set_text(back, "<");
    lv_obj_set_pos(back, 10, 26);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, btn_back_cb, LV_EVENT_CLICKED, NULL);
    menu_title = make_label(scr_menu, &font_ui_17, COL_FG);
    lv_label_set_text(menu_title, bike_tr(STR_MENU));
    lv_obj_set_pos(menu_title, 28, 26);

    const char *names[] = {bike_tr(STR_RIDE), bike_tr(STR_DATA_FIELDS), bike_tr(STR_MAP_HEADING), bike_tr(STR_SENSORS),
                           bike_tr(STR_ROUTES), bike_tr(STR_BRIGHTNESS), bike_tr(STR_SAVER_MODE), bike_tr(STR_STREET_NAMES),
                           bike_tr(STR_POWER), bike_tr(STR_LANGUAGE)};
    for (int i = 0; i < 10; i++) {
        menu_rows[i] = make_row(scr_menu, 44 + i * 24, names[i], menu_row_cb, i);
        lv_obj_set_height(menu_rows[i], 22);
        menu_labs[i] = lv_obj_get_child(menu_rows[i], 0);
        lv_obj_set_width(menu_labs[i], i == 6 ? 108 : 128);
        lv_label_set_long_mode(menu_labs[i], LV_LABEL_LONG_DOT);
        menu_vals[i] = make_label(menu_rows[i], &font_ui_11, COL_MUTED);
        lv_obj_set_width(menu_vals[i], i == 0 ? 70 : 88);
        lv_label_set_long_mode(menu_vals[i], LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(menu_vals[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_align(menu_vals[i], LV_ALIGN_RIGHT_MID, i == 6 ? -40 : -18, 0);
        if (i == 0) {
            menu_rec_dot = lv_obj_create(menu_rows[i]);
            lv_obj_set_size(menu_rec_dot, 6, 6);
            lv_obj_align(menu_rec_dot, LV_ALIGN_RIGHT_MID, -62, 0);
            lv_obj_set_style_radius(menu_rec_dot, 3, 0);
            lv_obj_set_style_bg_color(menu_rec_dot, lv_color_hex(0xFF4D5E), 0);
            lv_obj_set_style_border_width(menu_rec_dot, 0, 0);
            lv_obj_clear_flag(menu_rec_dot, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_add_flag(menu_rec_dot, LV_OBJ_FLAG_HIDDEN);
        }
        if (i != 6) {
            lv_obj_t *chev = make_label(menu_rows[i], &font_ui_12, lv_color_hex(0x8490A3));
            lv_label_set_text(chev, ">");
            lv_obj_align(chev, LV_ALIGN_RIGHT_MID, -8, 0);
        }
    }
    lv_obj_add_event_cb(menu_rows[6], spare_long_cb, LV_EVENT_LONG_PRESSED, NULL);
    menu_leaf = make_icon_canvas(menu_rows[6], &menu_leaf_buf, 12, 12);
    lv_obj_align(menu_leaf, LV_ALIGN_LEFT_MID, 10, 0);
    draw_leaf_icon(menu_leaf, 12, lv_color_hex(0xA3AEBF));
    lv_obj_align(lv_obj_get_child(menu_rows[6], 0), LV_ALIGN_LEFT_MID, 26, 0);
    spare_switch = lv_obj_create(menu_rows[6]);
    lv_obj_set_size(spare_switch, 27, 16);
    lv_obj_align(spare_switch, LV_ALIGN_RIGHT_MID, -8, 0);
    lv_obj_set_style_radius(spare_switch, 10, 0);
    lv_obj_set_style_bg_color(spare_switch, lv_color_hex(0x303A4C), 0);
    lv_obj_set_style_border_width(spare_switch, 1, 0);
    lv_obj_set_style_border_color(spare_switch, lv_color_hex(0x536075), 0);
    lv_obj_clear_flag(spare_switch, LV_OBJ_FLAG_SCROLLABLE);
    pass_touch(spare_switch);
    spare_knob = lv_obj_create(spare_switch);
    lv_obj_set_size(spare_knob, 10, 10);
    lv_obj_align(spare_knob, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_set_style_radius(spare_knob, 5, 0);
    lv_obj_set_style_bg_color(spare_knob, lv_color_hex(0xD5DCE7), 0);
    lv_obj_set_style_border_width(spare_knob, 0, 0);
    lv_obj_clear_flag(spare_knob, LV_OBJ_FLAG_SCROLLABLE);

    menu_attr = make_label(scr_menu, &font_ui_9, lv_color_hex(0x929DAE));
    lv_label_set_text(menu_attr, bike_tr(STR_OSM_ATTR));
    lv_obj_set_width(menu_attr, 228);
    lv_label_set_long_mode(menu_attr, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(menu_attr, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(menu_attr, LV_ALIGN_BOTTOM_MID, 0, -6);
}

static const char *field_unit_hint(uint8_t id)
{
    switch (id) {
    case BIKE_FIELD_SPEED:
    case BIKE_FIELD_AVG_SPEED:
        return bike_tr(STR_UNIT_KMH);
    case BIKE_FIELD_HR:
        return bike_tr(STR_UNIT_BPM);
    case BIKE_FIELD_POWER:
        return bike_tr(STR_UNIT_W);
    case BIKE_FIELD_CADENCE:
        return bike_tr(STR_UNIT_RPM);
    case BIKE_FIELD_DISTANCE:
    case BIKE_FIELD_REMAINING:
        return bike_tr(STR_UNIT_KM);
    case BIKE_FIELD_TIME:
    case BIKE_FIELD_LAP_TIME:
        return bike_tr(STR_UNIT_HMS);
    case BIKE_FIELD_ELEV:
        return bike_tr(STR_UNIT_M);
    default:
        return "";
    }
}

static const char *field_title(uint8_t id)
{
    switch (id) {
    case BIKE_FIELD_SPEED:
        return bike_tr(STR_FIELD_SPEED);
    case BIKE_FIELD_HR:
        return bike_tr(STR_FIELD_HR);
    case BIKE_FIELD_POWER:
        return bike_tr(STR_FIELD_POWER);
    case BIKE_FIELD_CADENCE:
        return bike_tr(STR_FIELD_CADENCE);
    case BIKE_FIELD_DISTANCE:
        return bike_tr(STR_FIELD_DISTANCE);
    case BIKE_FIELD_TIME:
        return bike_tr(STR_FIELD_TIME);
    case BIKE_FIELD_ELEV:
        return bike_tr(STR_FIELD_ELEV);
    default:
        return bike_field_caption(id);
    }
}

static void build_picker(void)
{
    scr_picker = lv_obj_create(NULL);
    style_screen(scr_picker);
    lv_obj_t *back = make_label(scr_picker, &font_ui_17, COL_FG);
    lv_label_set_text(back, "<");
    lv_obj_set_pos(back, 10, 26);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, btn_back_cb, LV_EVENT_CLICKED, NULL);
    picker_title = make_label(scr_picker, &font_ui_17, COL_FG);
    lv_label_set_text(picker_title, bike_tr(STR_PICK_FIELD));
    lv_obj_set_width(picker_title, 190);
    lv_label_set_long_mode(picker_title, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(picker_title, 28, 24);
    picker_sub = make_label(scr_picker, &font_ui_11, COL_MUTED);
    lv_label_set_text(picker_sub, "");
    lv_obj_set_pos(picker_sub, 28, 44);

    for (int i = 0; i < BIKE_FIELD_COUNT; i++) {
        picker_rows[i] = make_row(scr_picker, 64 + i * 35, field_title((uint8_t)i), picker_choice_cb, i);
        lv_obj_set_height(picker_rows[i], 31);
        picker_labs[i] = lv_obj_get_child(picker_rows[i], 0);
        picker_units[i] = make_label(picker_rows[i], &font_ui_11, lv_color_hex(BIKE_HEX_UNIT));
        lv_label_set_text(picker_units[i], field_unit_hint((uint8_t)i));
        lv_obj_t *unit = picker_units[i];
        lv_obj_align(unit, LV_ALIGN_RIGHT_MID, -28, 0);
        picker_checks[i] = lv_obj_create(picker_rows[i]);
        lv_obj_set_size(picker_checks[i], 17, 17);
        lv_obj_align(picker_checks[i], LV_ALIGN_RIGHT_MID, -8, 0);
        lv_obj_set_style_radius(picker_checks[i], 9, 0);
        lv_obj_set_style_bg_color(picker_checks[i], lv_color_hex(0x3D6DE8), 0);
        lv_obj_set_style_border_width(picker_checks[i], 0, 0);
        lv_obj_clear_flag(picker_checks[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *mark = lv_obj_create(picker_checks[i]);
        lv_obj_set_size(mark, 8, 5);
        lv_obj_center(mark);
        lv_obj_set_style_bg_opa(mark, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_color(mark, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_width(mark, 2, 0);
        lv_obj_set_style_border_side(mark, LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_radius(mark, 0, 0);
        lv_obj_set_style_transform_rotation(mark, -450, 0);
        lv_obj_clear_flag(mark, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(picker_checks[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void build_sens(void)
{
    scr_sens = lv_obj_create(NULL);
    style_screen(scr_sens);
    lv_obj_t *back = make_label(scr_sens, &font_ui_17, COL_FG);
    lv_label_set_text(back, "<");
    lv_obj_set_pos(back, 10, 26);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, btn_back_cb, LV_EVENT_CLICKED, NULL);
    sens_title = make_label(scr_sens, &font_ui_17, COL_FG);
    lv_label_set_text(sens_title, bike_tr(STR_SENSORS));
    lv_obj_set_pos(sens_title, 28, 26);
    lbl_sens_hr = make_label(scr_sens, &font_ui_16, COL_FG);
    lv_obj_set_pos(lbl_sens_hr, 16, 70);
    lbl_sens_cad = make_label(scr_sens, &font_ui_16, COL_FG);
    lv_obj_set_pos(lbl_sens_cad, 16, 104);
    lbl_sens_pwr = make_label(scr_sens, &font_ui_16, COL_FG);
    lv_obj_set_pos(lbl_sens_pwr, 16, 138);
}

static void build_spec(void)
{
    scr_spec = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_spec, lv_color_hex(0x0B0B0D), 0);
    lv_obj_set_style_pad_all(scr_spec, 0, 0);
    lv_obj_clear_flag(scr_spec, LV_OBJ_FLAG_SCROLLABLE);
    spec_title = make_label(scr_spec, &font_ui_18, lv_color_hex(0xFFFFFF));
    lv_label_set_text(spec_title, bike_tr(STR_SAVER_MODE));
    lv_obj_t *title = spec_title;
    lv_obj_set_pos(title, 40, 14);
    lv_obj_t *leaf = make_icon_canvas(scr_spec, &spec_leaf_buf, 22, 22);
    lv_obj_set_pos(leaf, 12, 16);
    draw_leaf_icon(leaf, 22, lv_color_hex(0xD0D0D0));
    spec_sub = make_label(scr_spec, &font_ui_9, lv_color_hex(0x929292));
    lv_label_set_text(spec_sub, bike_tr(STR_SPEC_SUB));
    lv_obj_t *sub = spec_sub;
    lv_obj_set_pos(sub, 40, 38);
    lv_obj_set_width(sub, 190);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_CLIP);
    const char *left[] = {bike_tr(STR_SPEC_LOOK), bike_tr(STR_SPEC_BACKLIGHT), bike_tr(STR_SPEC_SCREEN),
                          bike_tr(STR_SPEC_MAP), bike_tr(STR_SPEC_CPU), bike_tr(STR_SPEC_GPS), bike_tr(STR_SPEC_BLE),
                          bike_tr(STR_SPEC_FX), bike_tr(STR_SPEC_WIFI)};
    const char *right[] = {bike_tr(STR_SPEC_LOOK_VAL), "60%", bike_tr(STR_SPEC_SCREEN_VAL), bike_tr(STR_SPEC_MAP_VAL),
                           bike_tr(STR_SPEC_CPU_VAL), bike_tr(STR_SPEC_GPS_VAL), bike_tr(STR_SPEC_BLE_VAL),
                           bike_tr(STR_SPEC_FX_VAL), bike_tr(STR_OFF)};
    for (int i = 0; i < 9; i++) {
        spec_left[i] = make_label(scr_spec, &font_ui_9, lv_color_hex(0x9C9CA0));
        lv_label_set_text(spec_left[i], left[i]);
        lv_obj_set_pos(spec_left[i], 12, 58 + i * 19);
        spec_right[i] = make_label(scr_spec, &font_ui_9, lv_color_hex(0xE0E0E0));
        lv_label_set_text(spec_right[i], right[i]);
        lv_obj_t *b = spec_right[i];
        lv_obj_set_width(b, 120);
        lv_obj_set_style_text_align(b, LV_TEXT_ALIGN_RIGHT, 0);
        lv_label_set_long_mode(b, LV_LABEL_LONG_CLIP);
        lv_obj_align(b, LV_ALIGN_TOP_RIGHT, -12, 58 + i * 19);
    }
    spec_auto = make_label(scr_spec, &font_ui_9, lv_color_hex(0xE0E0E0));
    lv_label_set_text(spec_auto, bike_tr(STR_SPEC_AUTODIM_OFF));
    lv_obj_set_pos(spec_auto, 12, 236);
    spec_note = make_label(scr_spec, &font_ui_9, lv_color_hex(0xA5A5A8));
    lv_label_set_text(spec_note, bike_tr(STR_SPEC_AGGRESSIVE));
    lv_obj_t *auto_s = spec_note;
    lv_obj_set_pos(auto_s, 12, 250);
    lv_obj_set_width(auto_s, 216);
    lv_label_set_long_mode(auto_s, LV_LABEL_LONG_CLIP);
    spec_batt = make_label(scr_spec, &font_ui_11, lv_color_hex(0xFFFFFF));
    lv_label_set_text(spec_batt, bike_tr(STR_SPEC_ESTIMATE));
    lv_obj_t *batt = spec_batt;
    lv_obj_align(batt, LV_ALIGN_BOTTOM_MID, 0, -18);
    lv_obj_add_flag(leaf, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(leaf, btn_back_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(title, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(title, btn_back_cb, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < 9; i++) {
        lv_obj_t *line = lv_obj_create(scr_spec);
        lv_obj_set_size(line, 216, 1);
        lv_obj_set_pos(line, 12, 74 + i * 19);
        lv_obj_set_style_bg_color(line, lv_color_hex(0x2A2A2E), 0);
        lv_obj_set_style_border_width(line, 0, 0);
        lv_obj_set_style_radius(line, 0, 0);
        lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
    }
    lv_obj_t *batt_box = lv_obj_create(scr_spec);
    lv_obj_set_size(batt_box, 216, 36);
    lv_obj_align(batt_box, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_set_style_bg_color(batt_box, lv_color_hex(0x161616), 0);
    lv_obj_set_style_border_color(batt_box, lv_color_hex(0x2C2C30), 0);
    lv_obj_set_style_border_width(batt_box, 1, 0);
    lv_obj_set_style_radius(batt_box, 12, 0);
    lv_obj_clear_flag(batt_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_parent(batt, batt_box);
    lv_obj_center(batt);
}

static const char *field_title(uint8_t id);
static const char *field_unit_hint(uint8_t id);
static void layout_ride(void);
static void refresh_power(void);

static void relabel_ui(void)
{
    static const bike_str_id_t menu_ids[] = {STR_RIDE, STR_DATA_FIELDS, STR_MAP_HEADING, STR_SENSORS, STR_ROUTES,
                                             STR_BRIGHTNESS, STR_SAVER_MODE, STR_STREET_NAMES, STR_POWER, STR_LANGUAGE};
    static const bike_str_id_t spec_l[] = {STR_SPEC_LOOK, STR_SPEC_BACKLIGHT, STR_SPEC_SCREEN, STR_SPEC_MAP, STR_SPEC_CPU,
                                           STR_SPEC_GPS, STR_SPEC_BLE, STR_SPEC_FX, STR_SPEC_WIFI};
    static const bike_str_id_t spec_r[] = {STR_SPEC_LOOK_VAL, STR_COUNT, STR_SPEC_SCREEN_VAL, STR_SPEC_MAP_VAL,
                                           STR_SPEC_CPU_VAL, STR_SPEC_GPS_VAL, STR_SPEC_BLE_VAL, STR_SPEC_FX_VAL, STR_OFF};
    if (menu_title) {
        lv_label_set_text(menu_title, bike_tr(STR_MENU));
    }
    if (menu_attr) {
        lv_label_set_text(menu_attr, bike_tr(STR_OSM_ATTR));
    }
    for (int i = 0; i < 10; i++) {
        if (menu_labs[i]) {
            lv_label_set_text(menu_labs[i], bike_tr(menu_ids[i]));
        }
    }
    if (picker_title) {
        lv_label_set_text(picker_title, bike_tr(STR_PICK_FIELD));
    }
    for (int i = 0; i < BIKE_FIELD_COUNT; i++) {
        if (picker_labs[i]) {
            lv_label_set_text(picker_labs[i], field_title((uint8_t)i));
        }
        if (picker_units[i]) {
            lv_label_set_text(picker_units[i], field_unit_hint((uint8_t)i));
        }
    }
    if (sens_title) {
        lv_label_set_text(sens_title, bike_tr(STR_SENSORS));
    }
    if (spec_title) {
        lv_label_set_text(spec_title, bike_tr(STR_SAVER_MODE));
    }
    if (spec_sub) {
        lv_label_set_text(spec_sub, bike_tr(STR_SPEC_SUB));
    }
    for (int i = 0; i < 9; i++) {
        if (spec_left[i]) {
            lv_label_set_text(spec_left[i], bike_tr(spec_l[i]));
        }
        if (spec_right[i]) {
            lv_label_set_text(spec_right[i], i == 1 ? "60%" : bike_tr(spec_r[i]));
        }
    }
    if (spec_auto) {
        lv_label_set_text(spec_auto, bike_tr(STR_SPEC_AUTODIM_OFF));
    }
    if (spec_note) {
        lv_label_set_text(spec_note, bike_tr(STR_SPEC_AGGRESSIVE));
    }
    if (spec_batt && !spec_open) {
        lv_label_set_text(spec_batt, bike_tr(STR_SPEC_ESTIMATE));
    }
    if (power_title) {
        lv_label_set_text(power_title, bike_tr(STR_POWER));
    }
    if (power_custom_lbl) {
        lv_label_set_text(power_custom_lbl, bike_tr(STR_PRESET_CUSTOM));
    }
    if (power_legend) {
        lv_label_set_text(power_legend, bike_tr(STR_PWR_LEGEND));
    }
    if (power_preset_labs[0]) {
        lv_label_set_text(power_preset_labs[0], bike_tr(STR_PRESET_NORMAL));
        lv_label_set_text(power_preset_labs[1], bike_tr(STR_PRESET_SAVER));
        lv_label_set_text(power_preset_labs[2], bike_tr(STR_PRESET_LONG));
    }
    if (power_adv_lab) {
        lv_label_set_text(power_adv_lab, bike_tr(STR_ADVANCED));
    }
    if (adv_title) {
        lv_label_set_text(adv_title, bike_tr(STR_ADVANCED));
    }
    for (int i = 0; i < BIKE_PWR_FEAT_COUNT; i++) {
        if (power_names[i]) {
            lv_label_set_text(power_names[i], power_feat_name(i));
        }
    }
    if (batt_msg) {
        lv_label_set_text(batt_msg, bike_tr(STR_BATT_PROMPT));
    }
    if (batt_yes) {
        lv_label_set_text(batt_yes, bike_tr(STR_YES));
    }
    if (batt_no) {
        lv_label_set_text(batt_no, bike_tr(STR_NO));
    }
    if (tur_title) {
        lv_label_set_text(tur_title, bike_tr(STR_RIDE));
    }
    if (tur_acts[0]) {
        lv_label_set_text(tur_acts[0], bike_tr(STR_REC));
        lv_label_set_text(tur_acts[1], bike_tr(STR_PAUSE));
        lv_label_set_text(tur_acts[2], bike_tr(STR_LAP));
        lv_label_set_text(tur_acts[3], bike_tr(STR_STOP));
    }
    if (tur_close) {
        lv_label_set_text(tur_close, bike_tr(STR_CLOSE));
    }
    if (zoom_badge) {
        lv_label_set_text(zoom_badge, bike_tr(STR_ZOOM_BADGE));
    }
    if (pill_cap) {
        lv_label_set_text(pill_cap, bike_tr(STR_CAP_SPEED));
    }
    if (pill_unit) {
        lv_label_set_text(pill_unit, bike_tr(STR_UNIT_KMH));
    }
    shown_language = bike_i18n_lang();
    if (g_app) {
        layout_ride();
        refresh_power();
    }
}

void bike_ui_set_language(uint8_t lang, bool persist)
{
    if (g_app == NULL) {
        return;
    }
    g_app->ui.language = lang == BIKE_LANG_EN ? BIKE_LANG_EN : BIKE_LANG_DA;
    bike_i18n_set(g_app->ui.language);
    if (persist) {
        persist_ui();
    }
    relabel_ui();
}

void bike_ui_init(bike_app_t *app)
{
    g_app = app;
    g_heading_up = app->ui.heading_up != 0;
    bike_i18n_set(app->ui.language);
    bike_theme_set_saving(app->ui.spare != 0);
    build_ride();
    build_menu();
    build_picker();
    build_sens();
    build_spec();
    build_power();
    build_avanceret();
    build_status();
    dim_veil = lv_obj_create(lv_layer_top());
    lv_obj_set_size(dim_veil, 240, 320);
    lv_obj_set_pos(dim_veil, 0, 0);
    lv_obj_set_style_bg_color(dim_veil, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(dim_veil, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(dim_veil, 0, 0);
    lv_obj_clear_flag(dim_veil, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(dim_veil, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(dim_veil, LV_OBJ_FLAG_HIDDEN);
    build_popup();
    build_batt_prompt();
    apply_theme();
    load_screen_now(scr_ride);
    lv_obj_move_foreground(status);
}

static void format_turn_dist(bike_app_t *app, char *buf, size_t n)
{
    double m = force_zoom ? 80.0 : force_popup ? 150.0 : app->nav.next_turn_m;
    if (m >= 1000.0) {
        snprintf(buf, n, "%.1f km", m / 1000.0);
    } else {
        snprintf(buf, n, "%.0f m", m);
    }
}

static bool spare_map_urgent(bike_app_t *app)
{
    if (app->nav.off_route) {
        return true;
    }
    return app->nav.active && app->nav.next_turn != BIKE_TURN_NONE && app->nav.next_turn_m <= BIKE_TURN_POPUP_M;
}

static bool map_needs_redraw(bike_app_t *app)
{
    uint32_t now = bike_board_millis();
    if (last_map_zoom < 0 || app->route.count != last_route_count || g_ride_zoom != last_map_zoom) {
        return true;
    }
    if (app->ui.static_map) {
        if (spare_map_urgent(app) && (now - last_map_ms) >= 1000) {
            return true;
        }
        return bike_map_static_needs_redraw(app, g_heading_up, app->ui.static_heading_deg);
    }
    if (fabs(app->fix.lat_deg - last_map_lat) > 0.00001 || fabs(app->fix.lon_deg - last_map_lon) > 0.00001) {
        return true;
    }
    if (bike_map_heading_settling()) {
        return true;
    }
    if (fabsf(app->fix.course_deg - last_map_course) > 0.8f) {
        return true;
    }
    return false;
}

static void set_text_if_changed(lv_obj_t *label, const char *text)
{
    const char *cur = lv_label_get_text(label);
    if (cur == NULL || strcmp(cur, text) != 0) {
        lv_label_set_text(label, text);
    }
}

static void load_screen_now(lv_obj_t *scr)
{
    if (g_app && g_app->ui.no_anim) {
        lv_anim_delete_all();
    }
    lv_screen_load(scr);
}

static void pin_overlays(void)
{
    lv_obj_t *scr = lv_screen_active();
    if (status && lv_obj_get_parent(status) != scr) {
        lv_obj_set_parent(status, scr);
    }
    if (popup && lv_obj_get_parent(popup) != scr) {
        lv_obj_set_parent(popup, scr);
    }
    if (status) {
        if (spec_open) {
            lv_obj_add_flag(status, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(status, LV_OBJ_FLAG_HIDDEN);
            /* Sparetilstand keeps a still frame, so do not reshuffle overlays every tick. */
            if (!(g_app && g_app->ui.spare)) {
                lv_obj_move_foreground(status);
            }
        }
    }
    if (popup && !lv_obj_has_flag(popup, LV_OBJ_FLAG_HIDDEN)) {
        if (!(g_app && g_app->ui.spare)) {
            lv_obj_move_foreground(popup);
            if (status && !spec_open) {
                lv_obj_move_foreground(status);
            }
        }
    }
}

void bike_ui_refresh(bike_app_t *app)
{
    char buf[48];
    char unit[12];
    uint32_t now = bike_board_millis();
    if (app->ui.language != shown_language) {
        bike_i18n_set(app->ui.language);
        relabel_ui();
    }
    if (app->ui.fields_1hz && last_ui_ms != 0 && (now - last_ui_ms) < 1000 && !force_popup &&
        lv_screen_active() == scr_ride && !menu_open && !power_open && !adv_open) {
        if (app->ui.static_map && bike_layout_shows_map(app->ui.layout) && lv_screen_active() == scr_ride &&
            !map_needs_redraw(app)) {
            bike_map_draw_rider(map_canvas, 240, map_h > 0 ? map_h : 250, app, g_heading_up);
        } else if (app->ui.static_map && bike_layout_shows_map(app->ui.layout) && lv_screen_active() == scr_ride) {
            lv_canvas_set_buffer(map_canvas, map_buf, 240, map_h > 0 ? map_h : 250, LV_COLOR_FORMAT_NATIVE);
            bike_map_draw(map_canvas, 240, map_h > 0 ? map_h : 250, app, g_ride_zoom, g_heading_up);
            last_map_lat = app->fix.lat_deg;
            last_map_lon = app->fix.lon_deg;
            last_map_course = app->fix.course_deg;
            last_map_zoom = g_ride_zoom;
            last_route_count = app->route.count;
            last_map_ms = now;
        }
        return;
    }
    last_ui_ms = now;
    pin_overlays();

    if ((bike_power_muted_theme(&app->ui) ? 1 : 0) != (shown_spare ? 1 : 0)) {
        apply_theme();
    }
    if (app->ui.layout != shown_layout || memcmp(app->ui.slot, shown_slots, BIKE_FIELD_SLOTS) != 0) {
        layout_ride();
    }
    if (app->ui.road_names != shown_road_names) {
        shown_road_names = app->ui.road_names;
        last_map_zoom = -1;
    }
    g_heading_up = app->ui.heading_up != 0;

    snprintf(buf, sizeof(buf), "%02d:%02d", app->clock_h, app->clock_m);
    set_text_if_changed(lbl_clock, buf);
    uint8_t bars = 3;
#ifdef BIKE_SIM_DEMO
    bars = (app->fix.has_fix || !bike_sim_demo_playing()) ? 3 : 0;
#else
    bars = app->fix.has_fix ? 3 : 1;
#endif
    if (!bike_theme_saving()) {
        draw_wifi_icon(gps_icon, bars);
    }
    int pct = (int)app->battery_pct;
    if (pct < 8) {
        pct = 8;
    }
    if (pct > 100) {
        pct = 100;
    }
    int batt_w = 2 + (pct * 12) / 100;
    if (lv_obj_get_width(batt_fill) != batt_w) {
        lv_obj_set_width(batt_fill, batt_w);
    }

    bool overlay_blocked = menu_open || picker_open || sens_open || spec_open || power_open || adv_open;
    bool popup_on = data_turn_popup(app) && !overlay_blocked;
    bool zoom = popup_on && zoom_active(app);
    bool pill_on = map_turn_pill(app) && !overlay_blocked && lv_screen_active() == scr_ride;
    static bool was_popup, was_zoom, was_pill;
    if (popup_on != was_popup || zoom != was_zoom || pill_on != was_pill) {
        layout_ride();
        was_popup = popup_on;
        was_zoom = zoom;
        was_pill = pill_on;
        if (popup_on || pill_on) {
            bike_power_activity(&app->power, now);
        }
    }

    if (popup_on) {
        lv_obj_clear_flag(popup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(popup);
        lv_obj_move_foreground(status);
        bike_turn_t turn = force_popup || force_zoom ? BIKE_TURN_RIGHT : app->nav.next_turn;
        if (shown_pop_turn != turn) {
            draw_turn_icon(popup_icon, zoom ? 30 : 37, turn);
            shown_pop_turn = turn;
        }
        format_turn_dist(app, buf, sizeof(buf));
        set_text_if_changed(lbl_pop_dist, buf);
        const char *street = street_for_turn(app);
        lv_obj_set_width(lbl_pop_street, 148);
    lv_label_set_long_mode(lbl_pop_street, LV_LABEL_LONG_DOT);
    set_text_if_changed(lbl_pop_street, street ? street : bike_turn_label(turn));
        double dist = force_zoom ? 80.0 : force_popup ? 150.0 : app->nav.next_turn_m;
        int fill = (int)(210.0 * dist / BIKE_TURN_POPUP_M);
        if (fill < 8) {
            fill = 8;
        }
        if (fill > 210) {
            fill = 210;
        }
        if (lv_obj_get_width(pop_fill) != fill) {
            lv_obj_set_width(pop_fill, fill);
        }
        if (zoom) {
            lv_obj_set_size(popup, 228, 220);
            lv_obj_set_style_bg_color(popup, lv_color_hex(0x0D131E), 0);
            lv_obj_set_size(popup_tile, 39, 39);
            lv_obj_set_style_text_font(lbl_pop_dist, &font_ui_26, 0);
            lv_obj_clear_flag(zoom_map, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(zoom_badge, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(zoom_scale, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(pop_track, 9, 54);
            if (!app->ui.static_map || map_needs_redraw(app)) {
                bike_map_draw_junction(zoom_map, 218, 150, app, g_heading_up);
                last_map_lat = app->fix.lat_deg;
                last_map_lon = app->fix.lon_deg;
                last_map_course = app->fix.course_deg;
                last_map_zoom = g_ride_zoom;
                last_map_ms = now;
            }
        } else {
            lv_obj_set_size(popup, 228, 78);
            lv_obj_set_size(popup_tile, 49, 49);
            lv_obj_set_style_text_font(lbl_pop_dist, &font_ui_28, 0);
            lv_obj_add_flag(zoom_map, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(zoom_badge, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(zoom_scale, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(pop_track, 9, 64);
        }
    } else {
        lv_obj_add_flag(popup, LV_OBJ_FLAG_HIDDEN);
    }

    if (pill_on) {
        lv_obj_clear_flag(nav_banner, LV_OBJ_FLAG_HIDDEN);
        bike_turn_t turn = (force_popup || force_zoom || force_banner) ? BIKE_TURN_RIGHT : app->nav.next_turn;
        if (force_banner && !force_popup && !force_zoom) {
            turn = app->nav.next_turn != BIKE_TURN_NONE ? app->nav.next_turn : BIKE_TURN_RIGHT;
        }
        if (shown_turn != turn) {
            draw_turn_icon(nav_icon, 18, turn);
            shown_turn = turn;
        }
        if (force_zoom) {
            snprintf(buf, sizeof(buf), "80 m");
        } else if (force_popup) {
            snprintf(buf, sizeof(buf), "150 m");
        } else if (force_banner) {
            snprintf(buf, sizeof(buf), "250 m");
        } else {
            format_turn_dist(app, buf, sizeof(buf));
        }
        set_text_if_changed(lbl_nav_dist, buf);
    } else if (!popup_on) {
        lv_obj_add_flag(nav_banner, LV_OBJ_FLAG_HIDDEN);
    }

    int nshow = bike_layout_slot_count(app->ui.layout);
    if (zoom && (app->ui.layout == 6 || app->ui.layout == 4 || app->ui.layout == 2)) {
        nshow = 2;
    } else if (popup_on && app->ui.layout == 6) {
        nshow = 5;
    }
    for (int i = 0; i < nshow && i < BIKE_FIELD_SLOTS; i++) {
        if (lv_obj_has_flag(slot_box[i], LV_OBJ_FLAG_HIDDEN)) {
            continue;
        }
        bike_field_format(app->ui.slot[i], app, now, buf, sizeof(buf), unit, sizeof(unit));
        set_text_if_changed(slot_val[i], buf);
        set_text_if_changed(slot_unit[i], unit);
        if (app->ui.layout == 4 || (app->ui.layout == 6 && (i == 0 || i == 5))) {
            lv_point_t text_sz;
            const lv_font_t *font = lv_obj_get_style_text_font(slot_val[i], 0);
            lv_text_get_size(&text_sz, buf, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            int avail = lv_obj_get_width(slot_val[i]);
            if (text_sz.x > avail && font == &font_num_42) {
                lv_obj_set_style_text_font(slot_val[i], &font_num_34, 0);
            }
        }
    }
    if (app->ui.layout == 1 || app->ui.layout == BIKE_LAYOUT_MAP_SPEED) {
        bike_field_format(app->ui.slot[0], app, now, buf, sizeof(buf), unit, sizeof(unit));
        if (app->ui.layout == 1) {
            set_text_if_changed(single_val, buf);
            set_text_if_changed(single_unit, unit);
            set_text_if_changed(single_cap, bike_field_caption(app->ui.slot[0]));
        } else {
            set_text_if_changed(pill_val, buf);
            if (!zoom) {
                lv_point_t val_sz;
                lv_text_get_size(&val_sz, buf, &font_num_32, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
                lv_obj_set_align(pill_unit, LV_ALIGN_TOP_LEFT);
                lv_obj_set_pos(pill_unit, 52 + val_sz.x + 6, 18);
            }
        }
    }

    if (bike_layout_shows_map(app->ui.layout) && lv_screen_active() == scr_ride && app->ui.static_map &&
        !map_needs_redraw(app)) {
        bike_map_draw_rider(map_canvas, 240, map_h > 0 ? map_h : 250, app, g_heading_up);
    } else if (bike_layout_shows_map(app->ui.layout) && lv_screen_active() == scr_ride && map_needs_redraw(app)) {
        lv_canvas_set_buffer(map_canvas, map_buf, 240, map_h > 0 ? map_h : 250, LV_COLOR_FORMAT_NATIVE);
        bike_map_draw(map_canvas, 240, map_h > 0 ? map_h : 250, app, g_ride_zoom, g_heading_up);
        last_map_lat = app->fix.lat_deg;
        last_map_lon = app->fix.lon_deg;
        last_map_course = app->fix.course_deg;
        last_map_zoom = g_ride_zoom;
        last_route_count = app->route.count;
        last_map_ms = now;
        float mpp = bike_map_mpp();
        int metres = 300;
        int px = (int)(metres / (mpp > 0.05f ? mpp : 1.0f));
        if (px < 24) {
            metres = 100;
            px = (int)(metres / mpp);
        }
        if (px > 70) {
            px = 70;
        }
        if (px < 24) {
            px = 24;
        }
        snprintf(buf, sizeof(buf), "%d m", metres);
        set_text_if_changed(scale_lbl, buf);
        if (lv_obj_get_width(scale_bar) != px) {
            lv_obj_set_width(scale_bar, px);
        }
    }

    if (menu_open) {
        bool recording = app->rec.state == BIKE_REC_RECORDING;
        lv_label_set_text(menu_vals[0], recording ? bike_tr(STR_RECORDING) : "");
        lv_obj_set_style_text_color(menu_vals[0], lv_color_hex(0xFF4D5E), 0);
        if (menu_rec_dot) {
            if (recording) {
                lv_obj_clear_flag(menu_rec_dot, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(menu_rec_dot, LV_OBJ_FLAG_HIDDEN);
            }
        }
        lv_label_set_text(menu_vals[1], layout_name(app->ui.layout));
        lv_label_set_text(menu_vals[2], g_heading_up ? bike_tr(STR_HEADING_UP) : bike_tr(STR_NORTH_UP));
        lv_label_set_text(menu_vals[3], bike_tr(STR_SENSORS_CONNECTED));
        lv_label_set_text(menu_vals[4], "");
        snprintf(buf, sizeof(buf), "%u%%", app->ui.backlight_pct);
        lv_label_set_text(menu_vals[5], buf);
        lv_label_set_text(menu_vals[6], "");
        lv_label_set_text(menu_vals[7], app->ui.road_names == BIKE_ROAD_NAMES_ALL
                                            ? bike_tr(STR_ROADS_ALL)
                                            : app->ui.road_names == BIKE_ROAD_NAMES_NONE ? bike_tr(STR_ROADS_NONE)
                                                                                         : bike_tr(STR_ROADS_FEW));
        lv_label_set_text(menu_vals[8], app->ui.power_preset == BIKE_POWER_SPARE
                                            ? bike_tr(STR_PRESET_SAVER)
                                            : app->ui.power_preset == BIKE_POWER_LONG
                                                  ? bike_tr(STR_PRESET_LONG)
                                                  : app->ui.power_preset == BIKE_POWER_CUSTOM ? bike_tr(STR_PRESET_CUSTOM_SHORT)
                                                                                              : bike_tr(STR_PRESET_NORMAL));
        lv_label_set_text(menu_vals[9], app->ui.language == BIKE_LANG_EN ? bike_tr(STR_LANG_EN) : bike_tr(STR_LANG_DA));
    }
    refresh_power();
    refresh_batt_prompt(app);
    if (spec_open && spec_batt && g_app) {
        bike_power_estimate_t est;
        bike_ui_config_t spare;
        char remain[48];
        char line[72];
        spare = g_app->ui;
        bike_power_apply_preset(&spare, BIKE_POWER_SPARE);
        bike_power_estimate(&spare, g_app->battery_pct, bike_board_battery_module_attached(), false, &est);
        bike_power_format_remain(est.remain_min, remain, sizeof(remain));
        snprintf(line, sizeof(line), bike_tr(STR_SPEC_ESTIMATE_FMT), remain);
        set_text_if_changed(spec_batt, line);
    }
    if (dim_veil) {
        uint8_t bl = bike_power_backlight(&app->power);
        bool ride = lv_screen_active() == scr_ride && !menu_open && !power_open && !adv_open;
        if (ride && bl < 100) {
            lv_opa_t opa = (lv_opa_t)((100 - bl) * 90 / 100);
            lv_obj_set_style_bg_opa(dim_veil, opa, 0);
            lv_obj_clear_flag(dim_veil, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(dim_veil);
            if (status) {
                lv_obj_move_foreground(status);
            }
        } else {
            lv_obj_add_flag(dim_veil, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (picker_open && picker_slot >= 0) {
        for (int i = 0; i < BIKE_FIELD_COUNT; i++) {
            bool sel = app->ui.slot[picker_slot] == i;
            lv_obj_set_style_border_color(picker_rows[i], lv_color_hex(sel ? 0x4C7DFF : BIKE_HEX_BORDER), 0);
            lv_obj_set_style_bg_color(picker_rows[i], lv_color_hex(sel ? 0x1B2540 : BIKE_HEX_CARD), 0);
            if (picker_checks[i]) {
                if (sel) {
                    lv_obj_clear_flag(picker_checks[i], LV_OBJ_FLAG_HIDDEN);
                } else {
                    lv_obj_add_flag(picker_checks[i], LV_OBJ_FLAG_HIDDEN);
                }
            }
        }
    }
    if (tur_open) {
        uint32_t es = bike_ride_elapsed_s(&app->ride, now);
        snprintf(buf, sizeof(buf), "%lu:%02lu:%02lu", (unsigned long)(es / 3600), (unsigned long)((es / 60) % 60),
                 (unsigned long)(es % 60));
        lv_label_set_text(lbl_tur_time, buf);
        if (tur_rec_dot) {
            if (app->rec.state == BIKE_REC_RECORDING) {
                lv_obj_clear_flag(tur_rec_dot, LV_OBJ_FLAG_HIDDEN);
                lv_obj_align_to(tur_rec_dot, lbl_tur_time, LV_ALIGN_OUT_LEFT_MID, -6, 0);
            } else {
                lv_obj_add_flag(tur_rec_dot, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
    if (sens_open) {
        snprintf(buf, sizeof(buf), bike_tr(STR_SENS_HR), app->sensors.heart_rate);
        lv_label_set_text(lbl_sens_hr, buf);
        snprintf(buf, sizeof(buf), bike_tr(STR_SENS_CAD), app->sensors.cadence_rpm);
        lv_label_set_text(lbl_sens_cad, buf);
        snprintf(buf, sizeof(buf), bike_tr(STR_SENS_PWR), app->sensors.power_w);
        lv_label_set_text(lbl_sens_pwr, buf);
    }
#ifdef BIKE_SIM_DEMO
    if (demo_lbl) {
        lv_label_set_text(demo_lbl, bike_sim_demo_playing() ? bike_tr(STR_DEMO_STOP) : bike_tr(STR_DEMO));
        if (!demo_visible || popup_on || !lv_obj_has_flag(nav_banner, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_add_flag(demo_btn, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(demo_btn, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(demo_btn, LV_ALIGN_BOTTOM_RIGHT, -8, app->ui.layout == BIKE_LAYOUT_MAP ? -68 : -8);
        }
    }
#endif
}

void bike_ui_show_scene(const char *scene)
{
    if (g_app == NULL || scene == NULL) {
        return;
    }
    force_popup = false;
    force_zoom = false;
    force_banner = false;
    bike_power_apply_preset(&g_app->ui, BIKE_POWER_NORMAL);
    close_overlays();
    if (strcmp(scene, "kort") == 0 || strcmp(scene, "ride") == 0) {
        g_app->ui.layout = BIKE_LAYOUT_MAP;
        g_app->ui.slot[0] = BIKE_FIELD_SPEED;
        g_app->ui.slot[1] = BIKE_FIELD_DISTANCE;
    } else if (strcmp(scene, "nav") == 0) {
        g_app->ui.layout = BIKE_LAYOUT_MAP;
        g_app->ui.slot[0] = BIKE_FIELD_SPEED;
        g_app->ui.slot[1] = BIKE_FIELD_DISTANCE;
        force_banner = true;
    } else if (strcmp(scene, "data6") == 0 || strcmp(scene, "settings") == 0) {
        g_app->ui.layout = 6;
    } else if (strcmp(scene, "data4") == 0) {
        g_app->ui.layout = 4;
        g_app->ui.slot[0] = BIKE_FIELD_SPEED;
        g_app->ui.slot[1] = BIKE_FIELD_HR;
        g_app->ui.slot[2] = BIKE_FIELD_DISTANCE;
        g_app->ui.slot[3] = BIKE_FIELD_TIME;
    } else if (strcmp(scene, "data2") == 0) {
        g_app->ui.layout = 2;
        g_app->ui.slot[0] = BIKE_FIELD_SPEED;
        g_app->ui.slot[1] = BIKE_FIELD_DISTANCE;
    } else if (strcmp(scene, "data1") == 0) {
        g_app->ui.layout = 1;
    } else if (strcmp(scene, "kortfart") == 0) {
        g_app->ui.layout = BIKE_LAYOUT_MAP_SPEED;
    } else if (strcmp(scene, "picker") == 0 || strcmp(scene, "fields") == 0) {
        g_app->ui.layout = 6;
        g_app->ui.slot[1] = BIKE_FIELD_HR;
        apply_theme();
        open_picker(1);
        return;
    } else if (strcmp(scene, "menu") == 0) {
        g_app->ui.layout = 6;
        if (g_app->rec.state != BIKE_REC_RECORDING) {
            bike_app_toggle_record(g_app);
        }
        apply_theme();
        open_menu();
        return;
    } else if (strcmp(scene, "tur") == 0) {
        g_app->ui.layout = 6;
        if (g_app->rec.state != BIKE_REC_RECORDING) {
            bike_app_toggle_record(g_app);
        }
        apply_theme();
        show_ride();
        open_tur();
        return;
    } else if (strcmp(scene, "popup") == 0) {
        g_app->ui.layout = BIKE_LAYOUT_MAP_SPEED;
        force_popup = true;
    } else if (strcmp(scene, "popupfart") == 0) {
        g_app->ui.layout = 1;
        force_popup = true;
    } else if (strcmp(scene, "zoom") == 0) {
        g_app->ui.layout = BIKE_LAYOUT_MAP_SPEED;
        force_zoom = true;
    } else if (strcmp(scene, "zoomdata") == 0) {
        g_app->ui.layout = 6;
        force_zoom = true;
    } else if (strcmp(scene, "zoomfart") == 0) {
        g_app->ui.layout = 1;
        force_zoom = true;
    } else if (strcmp(scene, "sparekort") == 0) {
        g_app->ui.layout = BIKE_LAYOUT_MAP;
        g_app->ui.slot[0] = BIKE_FIELD_SPEED;
        g_app->ui.slot[1] = BIKE_FIELD_DISTANCE;
        bike_power_apply_preset(&g_app->ui, BIKE_POWER_SPARE);
    } else if (strcmp(scene, "sparedata") == 0) {
        g_app->ui.layout = 6;
        bike_power_apply_preset(&g_app->ui, BIKE_POWER_SPARE);
    } else if (strcmp(scene, "strom") == 0 || strcmp(scene, "stromspare") == 0 || strcmp(scene, "stromspar") == 0 ||
               strcmp(scene, "stromlang") == 0 || strcmp(scene, "stromcustom") == 0 || strcmp(scene, "avanceret") == 0) {
        if (strcmp(scene, "stromspare") == 0 || strcmp(scene, "stromspar") == 0) {
            bike_power_apply_preset(&g_app->ui, BIKE_POWER_SPARE);
        } else if (strcmp(scene, "stromlang") == 0) {
            bike_power_apply_preset(&g_app->ui, BIKE_POWER_LONG);
        } else if (strcmp(scene, "stromcustom") == 0) {
            bike_power_apply_preset(&g_app->ui, BIKE_POWER_NORMAL);
            g_app->ui.backlight_pct = 30;
            g_app->ui.auto_dim = 1;
            g_app->ui.static_map = 1;
            g_app->ui.static_heading_deg = 90;
            g_app->ui.road_names = BIKE_ROAD_NAMES_NONE;
            bike_power_mark_custom(&g_app->ui);
        } else {
            bike_power_apply_preset(&g_app->ui, BIKE_POWER_NORMAL);
        }
        apply_theme();
        if (strcmp(scene, "avanceret") == 0) {
            adv_open = true;
            load_screen_now(scr_adv);
        } else {
            power_open = true;
            load_screen_now(scr_power);
        }
        lv_obj_move_foreground(status);
        refresh_power();
        return;
    } else if (strcmp(scene, "batt30") == 0) {
        bike_power_apply_preset(&g_app->ui, BIKE_POWER_NORMAL);
        g_app->ui.layout = BIKE_LAYOUT_MAP;
        g_app->battery_pct = 30.0f;
        force_batt_prompt = true;
        apply_theme();
        show_ride();
        refresh_batt_prompt(g_app);
        return;
    } else if (strcmp(scene, "sparespec") == 0 || strcmp(scene, "sensors") == 0) {
        apply_theme();
        if (strcmp(scene, "sensors") == 0) {
            sens_open = true;
            load_screen_now(scr_sens);
        } else {
            spec_open = true;
            load_screen_now(scr_spec);
        }
        lv_obj_move_foreground(status);
        return;
    }
    apply_theme();
    show_ride();
}

void bike_ui_set_demo_visible(bool visible)
{
    demo_visible = visible;
}

bool bike_ui_spare(void)
{
    return g_app && g_app->ui.low_cpu;
}

uint32_t bike_ui_refresh_ms(void)
{
    if (g_app && g_app->ui.static_map) {
        return 50;
    }
    return bike_ui_spare() ? 40 : 16;
}
