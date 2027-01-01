#include "bike_map.h"

#include "bike_board.h"
#include "bike_fonts.h"
#include "bike_gpx.h"
#include "bike_roads.h"
#include "bike_tiles.h"

#include "lvgl.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#if LV_USE_LODEPNG
#include "draw/lv_draw_buf.h"
#include "libs/lodepng/lodepng.h"
#endif

#define TILE_CACHE 9
#define TILE_PNG_MAX (128 * 1024)
#define COL_LAND_R 11
#define COL_LAND_G 18
#define COL_LAND_B 32

typedef struct {
    int z;
    int x;
    int y;
    bool valid;
    uint16_t px[BIKE_TILE_SIZE * BIKE_TILE_SIZE];
} tile_slot_t;

static tile_slot_t *g_cache;
static uint8_t *g_png;
static float *g_route_best;
static int g_cache_clock;
static lv_draw_buf_t *g_db;
static int g_mw;
static int g_mh;

static bool map_bufs_ready(void)
{
    if (g_cache == NULL) {
        g_cache = malloc(sizeof(tile_slot_t) * TILE_CACHE);
        if (g_cache) {
            memset(g_cache, 0, sizeof(tile_slot_t) * TILE_CACHE);
        }
    }
    if (g_png == NULL) {
        g_png = malloc(TILE_PNG_MAX);
    }
    if (g_route_best == NULL) {
        g_route_best = malloc(sizeof(float) * 240 * 240);
    }
    return g_cache != NULL && g_png != NULL && g_route_best != NULL;
}

static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static void rgb565_split(uint16_t c, int *r, int *g, int *b)
{
    *r = ((c >> 11) & 0x1F) * 255 / 31;
    *g = ((c >> 5) & 0x3F) * 255 / 63;
    *b = (c & 0x1F) * 255 / 31;
}

static void canvas_bind(lv_obj_t *canvas, int mw, int mh)
{
    g_db = lv_canvas_get_draw_buf(canvas);
    g_mw = mw;
    g_mh = mh;
}

static void put_565(int x, int y, uint16_t c)
{
    if (g_db == NULL || x < 0 || y < 0 || x >= g_mw || y >= g_mh) {
        return;
    }
    uint16_t *row = (uint16_t *)(g_db->data + y * g_db->header.stride);
    row[x] = c;
}

static uint16_t get_565(int x, int y)
{
    if (g_db == NULL || x < 0 || y < 0 || x >= g_mw || y >= g_mh) {
        return rgb565(COL_LAND_R, COL_LAND_G, COL_LAND_B);
    }
    uint16_t *row = (uint16_t *)(g_db->data + y * g_db->header.stride);
    return row[x];
}

static void blend_rgb(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    if (a == 0 || x < 0 || y < 0 || x >= g_mw || y >= g_mh) {
        return;
    }
    if (a >= 250) {
        put_565(x, y, rgb565(r, g, b));
        return;
    }
    int cr, cg, cb;
    rgb565_split(get_565(x, y), &cr, &cg, &cb);
    uint8_t nr = (uint8_t)((r * a + cr * (255 - a)) / 255);
    uint8_t ng = (uint8_t)((g * a + cg * (255 - a)) / 255);
    uint8_t nb = (uint8_t)((b * a + cb * (255 - a)) / 255);
    put_565(x, y, rgb565(nr, ng, nb));
}

void bike_map_invalidate(void)
{
    if (g_cache) {
        memset(g_cache, 0, sizeof(tile_slot_t) * TILE_CACHE);
    }
}

static tile_slot_t *cache_find(int z, int x, int y)
{
    if (g_cache == NULL) {
        return NULL;
    }
    for (int i = 0; i < TILE_CACHE; i++) {
        if (g_cache[i].valid && g_cache[i].z == z && g_cache[i].x == x && g_cache[i].y == y) {
            return &g_cache[i];
        }
    }
    return NULL;
}

static tile_slot_t *cache_load(int z, int x, int y)
{
    tile_slot_t *hit = cache_find(z, x, y);
    if (hit) {
        return hit;
    }
#if LV_USE_LODEPNG
    size_t got = 0;
    if (g_png == NULL || !bike_board_tile_read(z, x, y, g_png, TILE_PNG_MAX, &got) || got == 0 ||
        got >= TILE_PNG_MAX) {
        return NULL;
    }
    unsigned char *out = NULL;
    unsigned ww = 0, hh = 0;
    if (lodepng_decode32(&out, &ww, &hh, g_png, got) != 0 || out == NULL) {
        return NULL;
    }
    lv_draw_buf_t *decoded = (lv_draw_buf_t *)out;
    if (ww != BIKE_TILE_SIZE || hh != BIKE_TILE_SIZE || decoded->data == NULL) {
        lv_draw_buf_destroy(decoded);
        return NULL;
    }
    tile_slot_t *slot = &g_cache[g_cache_clock++ % TILE_CACHE];
    slot->z = z;
    slot->x = x;
    slot->y = y;
    slot->valid = true;
    for (int yrow = 0; yrow < BIKE_TILE_SIZE; yrow++) {
        const uint8_t *row = decoded->data + yrow * decoded->header.stride;
        for (int xcol = 0; xcol < BIKE_TILE_SIZE; xcol++) {
            const uint8_t *px = row + xcol * 4;
            slot->px[yrow * BIKE_TILE_SIZE + xcol] = rgb565(px[0], px[1], px[2]);
        }
    }
    lv_draw_buf_destroy(decoded);
    return slot;
#else
    (void)z;
    (void)x;
    (void)y;
    return NULL;
#endif
}

static uint16_t sample_tile(int z, double wx, double wy, bool smooth)
{
    int tx = (int)floor(wx / BIKE_TILE_SIZE);
    int ty = (int)floor(wy / BIKE_TILE_SIZE);
    tile_slot_t *slot = cache_load(z, tx, ty);
    if (slot == NULL) {
        return rgb565(COL_LAND_R, COL_LAND_G, COL_LAND_B);
    }
    double fx = wx - tx * BIKE_TILE_SIZE;
    double fy = wy - ty * BIKE_TILE_SIZE;
    if (!smooth) {
        int x0 = (int)floor(fx);
        int y0 = (int)floor(fy);
        if (x0 < 0) {
            x0 = 0;
        }
        if (y0 < 0) {
            y0 = 0;
        }
        if (x0 >= BIKE_TILE_SIZE) {
            x0 = BIKE_TILE_SIZE - 1;
        }
        if (y0 >= BIKE_TILE_SIZE) {
            y0 = BIKE_TILE_SIZE - 1;
        }
        return slot->px[y0 * BIKE_TILE_SIZE + x0];
    }
    int x0 = (int)floor(fx);
    int y0 = (int)floor(fy);
    int x1 = x0 + 1;
    int y1 = y0 + 1;
    double ax = fx - x0;
    double ay = fy - y0;
    if (x0 < 0) {
        x0 = 0;
    }
    if (y0 < 0) {
        y0 = 0;
    }
    if (x0 >= BIKE_TILE_SIZE) {
        x0 = BIKE_TILE_SIZE - 1;
    }
    if (y0 >= BIKE_TILE_SIZE) {
        y0 = BIKE_TILE_SIZE - 1;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x1 >= BIKE_TILE_SIZE) {
        /* Cross-tile bilinear would need the neighbour. Fall back to edge pixel. */
        x1 = BIKE_TILE_SIZE - 1;
    }
    if (y1 >= BIKE_TILE_SIZE) {
        y1 = BIKE_TILE_SIZE - 1;
    }
    int r00, g00, b00, r10, g10, b10, r01, g01, b01, r11, g11, b11;
    rgb565_split(slot->px[y0 * BIKE_TILE_SIZE + x0], &r00, &g00, &b00);
    rgb565_split(slot->px[y0 * BIKE_TILE_SIZE + x1], &r10, &g10, &b10);
    rgb565_split(slot->px[y1 * BIKE_TILE_SIZE + x0], &r01, &g01, &b01);
    rgb565_split(slot->px[y1 * BIKE_TILE_SIZE + x1], &r11, &g11, &b11);
    int r = (int)((r00 * (1 - ax) + r10 * ax) * (1 - ay) + (r01 * (1 - ax) + r11 * ax) * ay + 0.5);
    int g = (int)((g00 * (1 - ax) + g10 * ax) * (1 - ay) + (g01 * (1 - ax) + g11 * ax) * ay + 0.5);
    int b = (int)((b00 * (1 - ax) + b10 * ax) * (1 - ay) + (b01 * (1 - ax) + b11 * ax) * ay + 0.5);
    return rgb565((uint8_t)r, (uint8_t)g, (uint8_t)b);
}

static void world_to_screen(double wx, double wy, double cx, double cy, float course_deg, bool heading_up,
                            int mw, int mh, double *sx, double *sy)
{
    double dx = wx - cx;
    double dy = wy - cy;
    if (heading_up) {
        float rad = course_deg * (float)M_PI / 180.0f;
        float s = sinf(rad);
        float c = cosf(rad);
        double rx = dx * c + dy * s;
        double ry = -dx * s + dy * c;
        dx = rx;
        dy = ry;
    }
    *sx = dx + mw / 2.0;
    *sy = dy + mh / 2.0;
}

static float dist_to_seg(float px, float py, float x0, float y0, float x1, float y1)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len2 = dx * dx + dy * dy;
    float t = 0.0f;
    if (len2 > 0.0001f) {
        t = ((px - x0) * dx + (py - y0) * dy) / len2;
        if (t < 0.0f) {
            t = 0.0f;
        } else if (t > 1.0f) {
            t = 1.0f;
        }
    }
    float qx = x0 + dx * t;
    float qy = y0 + dy * t;
    return hypotf(px - qx, py - qy);
}

static void stroke_route(bike_app_t *app, double cx, double cy, int zoom, float course, bool heading_up, int mw,
                         int mh)
{
    if (app->route.count < 2) {
        return;
    }
    static float sx[BIKE_GPX_MAX_POINTS];
    static float sy[BIKE_GPX_MAX_POINTS];
    size_t n = app->route.count;
    if (n > BIKE_GPX_MAX_POINTS) {
        n = BIKE_GPX_MAX_POINTS;
    }
    for (size_t i = 0; i < n; i++) {
        double wx, wy, x, y;
        bike_lonlat_to_world_px(app->route.points[i].lon_deg, app->route.points[i].lat_deg, zoom, &wx, &wy);
        world_to_screen(wx, wy, cx, cy, course, heading_up, mw, mh, &x, &y);
        sx[i] = (float)x;
        sy[i] = (float)y;
    }

    float *best = g_route_best;
    int cells = mw * mh;
    if (best == NULL || cells > 240 * 240) {
        return;
    }
    for (int i = 0; i < cells; i++) {
        best[i] = 1e6f;
    }
    for (size_t i = 1; i < n; i++) {
        int x0 = (int)floorf((sx[i - 1] < sx[i] ? sx[i - 1] : sx[i]) - 9);
        int x1 = (int)ceilf((sx[i - 1] > sx[i] ? sx[i - 1] : sx[i]) + 9);
        int y0 = (int)floorf((sy[i - 1] < sy[i] ? sy[i - 1] : sy[i]) - 9);
        int y1 = (int)ceilf((sy[i - 1] > sy[i] ? sy[i - 1] : sy[i]) + 9);
        if (x0 < 0) {
            x0 = 0;
        }
        if (y0 < 0) {
            y0 = 0;
        }
        if (x1 >= mw) {
            x1 = mw - 1;
        }
        if (y1 >= mh) {
            y1 = mh - 1;
        }
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                float d = dist_to_seg((float)x + 0.5f, (float)y + 0.5f, sx[i - 1], sy[i - 1], sx[i], sy[i]);
                int idx = y * mw + x;
                if (d < best[idx]) {
                    best[idx] = d;
                }
            }
        }
    }
    for (int y = 0; y < mh; y++) {
        for (int x = 0; x < mw; x++) {
            float d = best[y * mw + x];
            if (d > 7.6f) {
                continue;
            }
            if (d <= 2.15f) {
                blend_rgb(x, y, 142, 210, 255, 255);
            } else if (d < 3.15f) {
                float t = (3.15f - d) / 1.0f;
                blend_rgb(x, y, 236, 246, 255, (uint8_t)(t * 230));
                blend_rgb(x, y, 142, 210, 255, (uint8_t)(180 + t * 60));
            } else {
                float t = (7.6f - d) / 4.45f;
                blend_rgb(x, y, 36, 92, 138, (uint8_t)(t * t * 150));
            }
        }
    }
}

static float edge(float ax, float ay, float bx, float by, float px, float py)
{
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

static void fill_triangle(float x0, float y0, float x1, float y1, float x2, float y2, uint8_t r, uint8_t g,
                          uint8_t b, uint8_t a)
{
    int minx = (int)floorf(fminf(x0, fminf(x1, x2))) - 1;
    int maxx = (int)ceilf(fmaxf(x0, fmaxf(x1, x2))) + 1;
    int miny = (int)floorf(fminf(y0, fminf(y1, y2))) - 1;
    int maxy = (int)ceilf(fmaxf(y0, fmaxf(y1, y2))) + 1;
    float area = edge(x0, y0, x1, y1, x2, y2);
    if (fabsf(area) < 0.01f) {
        return;
    }
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            float px = (float)x + 0.5f;
            float py = (float)y + 0.5f;
            float w0 = edge(x1, y1, x2, y2, px, py);
            float w1 = edge(x2, y2, x0, y0, px, py);
            float w2 = edge(x0, y0, x1, y1, px, py);
            bool inside = area > 0 ? (w0 >= 0 && w1 >= 0 && w2 >= 0) : (w0 <= 0 && w1 <= 0 && w2 <= 0);
            if (!inside) {
                /* 1px coverage for anti-aliased edges. */
                float d0 = fabsf(w0) / (hypotf(x2 - x1, y2 - y1) + 0.001f);
                float d1 = fabsf(w1) / (hypotf(x0 - x2, y0 - y2) + 0.001f);
                float d2 = fabsf(w2) / (hypotf(x1 - x0, y1 - y0) + 0.001f);
                float d = d0;
                if (d1 < d) {
                    d = d1;
                }
                if (d2 < d) {
                    d = d2;
                }
                if (d > 0.85f) {
                    continue;
                }
                uint8_t ca = (uint8_t)(a * (0.85f - d) / 0.85f);
                blend_rgb(x, y, r, g, b, ca);
                continue;
            }
            blend_rgb(x, y, r, g, b, a);
        }
    }
}

static void draw_rider(int cx, int cy, float course_deg, bool heading_up)
{
    float heading = heading_up ? 0.0f : course_deg;
    float rad = heading * (float)M_PI / 180.0f;
    float s = sinf(rad);
    float c = cosf(rad);

    float tipx = cx + s * 11.5f;
    float tipy = cy - c * 11.5f;
    float lx = cx - c * 7.4f - s * 6.4f;
    float ly = cy - s * 7.4f + c * 6.4f;
    float rx = cx + c * 7.4f - s * 6.4f;
    float ry = cy + s * 7.4f + c * 6.4f;

    fill_triangle(tipx + 1.1f, tipy + 1.5f, lx + 1.1f, ly + 1.5f, rx + 1.1f, ry + 1.5f, 0, 0, 0, 90);
    fill_triangle(cx + s * 13.2f, cy - c * 13.2f, cx - c * 8.6f - s * 7.6f, cy - s * 8.6f + c * 7.6f,
                  cx + c * 8.6f - s * 7.6f, cy + s * 8.6f + c * 7.6f, 255, 255, 255, 255);
    fill_triangle(tipx, tipy, lx, ly, rx, ry, 245, 196, 66, 255);
}

static void draw_label_text(lv_layer_t *layer, const char *text, int x, int y, lv_color_t color)
{
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.font = &font_ui_12;
    dsc.color = color;
    dsc.text = text;
    dsc.opa = LV_OPA_COVER;
    lv_area_t area = {x, y, x + 140, y + 16};
    lv_draw_label(layer, &dsc, &area);
}

static bool label_hits_route(int tx, int ty, int tw, int th)
{
    if (g_route_best == NULL) {
        return false;
    }
    int x1 = tx + tw;
    int y1 = ty + th;
    if (tx < 0) {
        tx = 0;
    }
    if (ty < 0) {
        ty = 0;
    }
    if (x1 > g_mw) {
        x1 = g_mw;
    }
    if (y1 > g_mh) {
        y1 = g_mh;
    }
    for (int y = ty; y < y1; y += 2) {
        for (int x = tx; x < x1; x += 3) {
            if (g_route_best[y * g_mw + x] < 10.0f) {
                return true;
            }
        }
    }
    return false;
}

static bool boxes_overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh)
{
    return ax < bx + bw + 8 && ax + aw + 8 > bx && ay < by + bh + 6 && ay + ah + 6 > by;
}

static void draw_labels(lv_obj_t *canvas, bike_app_t *app, double cx, double cy, int zoom, float course,
                        bool heading_up, int mw, int mh)
{
    const char *names[8];
    double lats[8];
    double lons[8];
    double radius = zoom >= 15 ? 340.0 : 640.0;
    double lat = app->fix.has_fix ? app->fix.lat_deg : 56.1572;
    double lon = app->fix.has_fix ? app->fix.lon_deg : 10.2107;
    int n = bike_roads_nearby_labels(lat, lon, radius, names, lats, lons, 8);
    int placed = 0;
    const char *draw_names[4];
    int draw_x[4];
    int draw_y[4];
    int draw_w[4];
    int draw_h[4];
    int max_labels = mh > 180 ? 3 : 2;
    static const int nudge_y[] = {0, -18, 18, -32, 32};

    for (int i = 0; i < n && placed < max_labels; i++) {
        double wx, wy, sx, sy;
        bike_lonlat_to_world_px(lons[i], lats[i], zoom, &wx, &wy);
        world_to_screen(wx, wy, cx, cy, course, heading_up, mw, mh, &sx, &sy);
        if (sx < 18 || sy < 52 || sx > mw - 18 || sy > mh - 14) {
            continue;
        }
        lv_point_t size;
        lv_text_get_size(&size, names[i], &font_ui_12, 0, 0, 150, LV_TEXT_FLAG_NONE);
        if (size.x > mw - 16) {
            continue;
        }
        /* Sit the name beside the rider instead of under the arrow. */
        if (hypot(sx - mw / 2.0, sy - mh / 2.0) < 36.0) {
            sx += (sx <= mw / 2.0) ? -(size.x * 0.45 + 16.0) : (size.x * 0.45 + 16.0);
        }
        bool placed_here = false;
        for (int ntry = 0; ntry < 5 && !placed_here; ntry++) {
            int tx = (int)sx - size.x / 2;
            int ty = (int)sy - size.y / 2 + nudge_y[ntry];
            if (tx < 6) {
                tx = 6;
            }
            if (tx + size.x > mw - 6) {
                tx = mw - 6 - size.x;
            }
            if (ty < 52) {
                ty = 52;
            }
            if (ty + size.y > mh - 8) {
                ty = mh - 8 - size.y;
            }
            bool hits_rider = tx < mw / 2 + 18 && tx + size.x > mw / 2 - 18 && ty < mh / 2 + 18 &&
                              ty + size.y > mh / 2 - 18;
            if (hits_rider || label_hits_route(tx, ty, size.x, size.y)) {
                continue;
            }
            bool clash = false;
            for (int p = 0; p < placed; p++) {
                if (boxes_overlap(tx, ty, size.x, size.y, draw_x[p], draw_y[p], draw_w[p], draw_h[p])) {
                    clash = true;
                    break;
                }
            }
            if (clash) {
                continue;
            }
            draw_names[placed] = names[i];
            draw_x[placed] = tx;
            draw_y[placed] = ty;
            draw_w[placed] = size.x;
            draw_h[placed] = size.y;
            placed++;
            placed_here = true;
        }
    }
    if (placed == 0) {
        return;
    }

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    for (int i = 0; i < placed; i++) {
        lv_color_t halo = lv_color_hex(0x0B1220);
        draw_label_text(&layer, draw_names[i], draw_x[i] - 1, draw_y[i], halo);
        draw_label_text(&layer, draw_names[i], draw_x[i] + 1, draw_y[i], halo);
        draw_label_text(&layer, draw_names[i], draw_x[i], draw_y[i] - 1, halo);
        draw_label_text(&layer, draw_names[i], draw_x[i], draw_y[i] + 1, halo);
        draw_label_text(&layer, draw_names[i], draw_x[i], draw_y[i], lv_color_hex(0xD5DEE8));
    }
    lv_canvas_finish_layer(canvas, &layer);
}

void bike_map_draw(lv_obj_t *canvas, int mw, int mh, bike_app_t *app, int zoom, bool heading_up)
{
    if (canvas == NULL || app == NULL || !map_bufs_ready()) {
        return;
    }
    lv_canvas_fill_bg(canvas, lv_color_hex(0x0B1220), LV_OPA_COVER);
    canvas_bind(canvas, mw, mh);

    double lat = app->fix.has_fix ? app->fix.lat_deg : 56.1572;
    double lon = app->fix.has_fix ? app->fix.lon_deg : 10.2107;
    double cx, cy;
    bike_lonlat_to_world_px(lon, lat, zoom, &cx, &cy);
    float course = app->fix.course_deg;
    if (app->fix.speed_kmh < 3.0f) {
        heading_up = false;
    }

    int reach = (mw > mh ? mw : mh) / 2 + BIKE_TILE_SIZE;
    int tx0 = (int)floor((cx - reach) / BIKE_TILE_SIZE);
    int ty0 = (int)floor((cy - reach) / BIKE_TILE_SIZE);
    int tx1 = (int)floor((cx + reach) / BIKE_TILE_SIZE);
    int ty1 = (int)floor((cy + reach) / BIKE_TILE_SIZE);
    for (int ty = ty0; ty <= ty1; ty++) {
        for (int tx = tx0; tx <= tx1; tx++) {
            cache_load(zoom, tx, ty);
        }
    }

    bool smooth = true;
    for (int y = 0; y < mh; y++) {
        for (int x = 0; x < mw; x++) {
            double dx = x + 0.5 - mw / 2.0;
            double dy = y + 0.5 - mh / 2.0;
            double wx, wy;
            if (heading_up) {
                float rad = course * (float)M_PI / 180.0f;
                float s = sinf(rad);
                float c = cosf(rad);
                wx = cx + dx * c - dy * s;
                wy = cy + dx * s + dy * c;
            } else {
                wx = cx + dx;
                wy = cy + dy;
            }
            put_565(x, y, sample_tile(zoom, wx, wy, smooth));
        }
    }

    stroke_route(app, cx, cy, zoom, course, heading_up, mw, mh);
    draw_labels(canvas, app, cx, cy, zoom, course, heading_up, mw, mh);
    draw_rider(mw / 2, mh / 2, course, heading_up);
    lv_obj_invalidate(canvas);
}
