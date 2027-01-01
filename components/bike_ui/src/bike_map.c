#include "bike_map.h"

#include "bike_board.h"
#include "bike_fields.h"
#include "bike_fonts.h"
#include "bike_gpx.h"
#include "bike_roads.h"
#include "bike_theme.h"
#include "bike_tiles.h"
#include "bike_vmap.h"

#include "lvgl.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

#if LV_USE_LODEPNG
#include "draw/lv_draw_buf.h"
#include "libs/lodepng/lodepng.h"
#endif

#define TILE_CACHE 9
#define TILE_PNG_MAX (128 * 1024)
#define COL_LAND_R BIKE_MAP_LAND_R
#define COL_LAND_G BIKE_MAP_LAND_G
#define COL_LAND_B BIKE_MAP_LAND_B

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
static float g_anchor_x;
static float g_anchor_y;
static double g_clat;
static double g_clon;
static float g_mpp;
static float g_coslat;
static bool g_junction;
static float g_shown_course;
static float g_target_course;
static bool g_have_course;
static uint32_t g_draw_us;
static uint8_t *g_vmap;
static bool g_vmap_tried;
#define VMAP_MAX (768 * 1024)
#define VMAP_MAX_PTS 768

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
        g_route_best = malloc(sizeof(float) * 240 * 320);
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

static void tone_rgb(uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (!bike_theme_saving()) {
        return;
    }
    /* Soft mute: keep hue, pull toward gray, and dim a little. Roads stay readable. */
    uint8_t yv = (uint8_t)((*r * 30 + *g * 59 + *b * 11) / 100);
    *r = (uint8_t)(((*r * 72 + yv * 28) / 100) * 94 / 100);
    *g = (uint8_t)(((*g * 72 + yv * 28) / 100) * 94 / 100);
    *b = (uint8_t)(((*b * 72 + yv * 28) / 100) * 94 / 100);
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

static uint16_t *g_static_bg;
static bool g_static_valid;
static int g_static_mw;
static int g_static_mh;
static int g_static_zoom;
static double g_static_lat;
static double g_static_lon;
static float g_static_course;
static bool g_static_heading_up;
static float g_rider_sx;
static float g_rider_sy;

void bike_map_invalidate(void)
{
    if (g_cache) {
        memset(g_cache, 0, sizeof(tile_slot_t) * TILE_CACHE);
    }
    g_static_valid = false;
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

static void local_to_screen(float dx, float dy, float course_deg, bool heading_up, int mw, int mh, float *sx,
                            float *sy)
{
    if (heading_up) {
        float rad = course_deg * (float)M_PI / 180.0f;
        float s = sinf(rad);
        float c = cosf(rad);
        float rx = dx * c + dy * s;
        float ry = -dx * s + dy * c;
        dx = rx;
        dy = ry;
    }
    *sx = dx + (g_anchor_x > 0.0f ? g_anchor_x : (float)mw * 0.5f);
    *sy = dy + (g_anchor_y > 0.0f ? g_anchor_y : (float)mh * 0.5f);
}

/* Local metres around the rider. Accurate enough for one screen, and float-only
 * so the ESP32-S3 FPU can project every road point without software doubles. */
static void lonlat_to_local_px(double lat, double lon, float *dx, float *dy)
{
    *dx = (float)((lon - g_clon) * 111320.0 * (double)g_coslat) / g_mpp;
    *dy = (float)(-(lat - g_clat) * 110540.0) / g_mpp;
}

uint32_t bike_map_last_draw_us(void)
{
    return g_draw_us;
}

float bike_map_mpp(void)
{
    return g_mpp > 0.01f ? g_mpp : 1.0f;
}

float bike_map_north_deg(bool heading_up, float course_deg)
{
    return heading_up ? -course_deg : 0.0f;
}

bool bike_map_heading_settling(void)
{
    if (bike_theme_saving()) {
        return false;
    }
    float delta = g_target_course - g_shown_course;
    while (delta > 180.0f) {
        delta -= 360.0f;
    }
    while (delta < -180.0f) {
        delta += 360.0f;
    }
    return fabsf(delta) > 0.4f;
}

static float dist_to_seg(float px, float py, float x0, float y0, float x1, float y1);

static float wrap_delta(float delta)
{
    while (delta > 180.0f) {
        delta -= 360.0f;
    }
    while (delta < -180.0f) {
        delta += 360.0f;
    }
    return delta;
}

static float smooth_course(float course, float speed_kmh)
{
    if (!g_have_course) {
        g_shown_course = course;
        g_target_course = course;
        g_have_course = true;
        return g_shown_course;
    }
    if (speed_kmh >= 2.0f) {
        g_target_course = course;
    }
    g_shown_course = wrap_delta(g_shown_course + wrap_delta(g_target_course - g_shown_course) * 0.28f);
    if (g_shown_course < 0.0f) {
        g_shown_course += 360.0f;
    }
    return g_shown_course;
}

static bool vmap_ensure(void)
{
    if (bike_vmap_ready()) {
        return true;
    }
    if (g_vmap_tried) {
        return false;
    }
    g_vmap_tried = true;
    g_vmap = malloc(VMAP_MAX);
    if (g_vmap == NULL) {
        return false;
    }
    size_t got = 0;
    if (!bike_board_map_read(g_vmap, VMAP_MAX, &got) || !bike_vmap_load(g_vmap, got)) {
        return false;
    }
    return true;
}

static bool feature_visible(const bike_vmap_feature_t *f, double lat, double lon, double dlat, double dlon)
{
    double min_lat = f->min_lat_e7 / 1e7;
    double max_lat = f->max_lat_e7 / 1e7;
    double min_lon = f->min_lon_e7 / 1e7;
    double max_lon = f->max_lon_e7 / 1e7;
    return !(max_lat < lat - dlat || min_lat > lat + dlat || max_lon < lon - dlon || min_lon > lon + dlon);
}

static int project_feature(const bike_vmap_feature_t *f, float course, bool heading_up, int mw, int mh, float *xs,
                           float *ys)
{
    int n = f->count;
    if (n > VMAP_MAX_PTS) {
        n = VMAP_MAX_PTS;
    }
    for (int i = 0; i < n; i++) {
        double lat, lon;
        float dx, dy;
        bike_vmap_point(f, (uint16_t)i, &lat, &lon);
        lonlat_to_local_px(lat, lon, &dx, &dy);
        local_to_screen(dx, dy, course, heading_up, mw, mh, &xs[i], &ys[i]);
    }
    return n;
}

static void fill_poly(const float *xs, const float *ys, int n, uint8_t r, uint8_t g, uint8_t b)
{
    if (n < 3) {
        return;
    }
    float miny = ys[0], maxy = ys[0];
    for (int i = 1; i < n; i++) {
        if (ys[i] < miny) {
            miny = ys[i];
        }
        if (ys[i] > maxy) {
            maxy = ys[i];
        }
    }
    int y0 = (int)floorf(miny);
    int y1 = (int)ceilf(maxy);
    if (y0 < 0) {
        y0 = 0;
    }
    if (y1 >= g_mh) {
        y1 = g_mh - 1;
    }
    for (int y = y0; y <= y1; y++) {
        float hits[48];
        int nh = 0;
        float scan = (float)y + 0.5f;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            float y_a = ys[i];
            float y_b = ys[j];
            if ((y_a <= scan && y_b > scan) || (y_b <= scan && y_a > scan)) {
                float t = (scan - y_a) / (y_b - y_a);
                if (nh < 48) {
                    hits[nh++] = xs[i] + t * (xs[j] - xs[i]);
                }
            }
        }
        for (int a = 1; a < nh; a++) {
            float key = hits[a];
            int b = a - 1;
            while (b >= 0 && hits[b] > key) {
                hits[b + 1] = hits[b];
                b--;
            }
            hits[b + 1] = key;
        }
        for (int a = 0; a + 1 < nh; a += 2) {
            int x0 = (int)ceilf(hits[a]);
            int x1 = (int)floorf(hits[a + 1]);
            if (x0 < 0) {
                x0 = 0;
            }
            if (x1 >= g_mw) {
                x1 = g_mw - 1;
            }
            for (int x = x0; x <= x1; x++) {
                put_565(x, y, rgb565(r, g, b));
            }
        }
    }
}

static float dist2_to_seg(float px, float py, float x0, float y0, float x1, float y1)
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
    float qx = x0 + dx * t - px;
    float qy = y0 + dy * t - py;
    return qx * qx + qy * qy;
}

static void stroke_polyline(const float *xs, const float *ys, int n, float width, uint8_t r, uint8_t g, uint8_t b)
{
    float radius = width * 0.5f;
    float outer = radius + 0.65f;
    float inner = radius - 0.35f;
    if (inner < 0.15f) {
        inner = 0.15f;
    }
    float outer2 = outer * outer;
    float inner2 = inner * inner;
    float pad = outer + 0.6f;
    for (int i = 1; i < n; i++) {
        int x0 = (int)floorf(fminf(xs[i - 1], xs[i]) - pad);
        int x1 = (int)ceilf(fmaxf(xs[i - 1], xs[i]) + pad);
        int y0 = (int)floorf(fminf(ys[i - 1], ys[i]) - pad);
        int y1 = (int)ceilf(fmaxf(ys[i - 1], ys[i]) + pad);
        if (x1 < 0 || y1 < 0 || x0 >= g_mw || y0 >= g_mh) {
            continue;
        }
        if (x0 < 0) {
            x0 = 0;
        }
        if (y0 < 0) {
            y0 = 0;
        }
        if (x1 >= g_mw) {
            x1 = g_mw - 1;
        }
        if (y1 >= g_mh) {
            y1 = g_mh - 1;
        }
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                float d2 = dist2_to_seg((float)x + 0.5f, (float)y + 0.5f, xs[i - 1], ys[i - 1], xs[i], ys[i]);
                if (d2 >= outer2) {
                    continue;
                }
                if (d2 <= inner2) {
                    put_565(x, y, rgb565(r, g, b));
                    continue;
                }
                float cover = (outer - sqrtf(d2)) / (outer - inner);
                if (cover > 1.0f) {
                    cover = 1.0f;
                }
                blend_rgb(x, y, r, g, b, (uint8_t)(cover * 255.0f));
            }
        }
    }
}

static void road_style(uint8_t cls, int zoom, float *width, uint8_t *r, uint8_t *g, uint8_t *b, bool *casing)
{
    *casing = cls >= 3;
    if (cls >= 5) {
        *width = zoom >= 15 ? 5.2f : 4.0f;
        *r = BIKE_ROAD_PRIMARY_R;
        *g = BIKE_ROAD_PRIMARY_G;
        *b = BIKE_ROAD_PRIMARY_B;
    } else if (cls == 4) {
        *width = zoom >= 15 ? 4.2f : 3.2f;
        *r = BIKE_ROAD_SECOND_R;
        *g = BIKE_ROAD_SECOND_G;
        *b = BIKE_ROAD_SECOND_B;
    } else if (cls == 3) {
        *width = zoom >= 15 ? 2.6f : 2.0f;
        *r = BIKE_ROAD_MINOR_R;
        *g = BIKE_ROAD_MINOR_G;
        *b = BIKE_ROAD_MINOR_B;
    } else {
        *width = 1.6f;
        *r = BIKE_ROAD_MINOR_R;
        *g = BIKE_ROAD_MINOR_G;
        *b = BIKE_ROAD_MINOR_B;
    }
    if (g_junction) {
        /* The mini-map is small, so streets need more contrast than the ride map. */
        *width += 3.2f;
        *r = 0xC5;
        *g = 0xD0;
        *b = 0xE0;
        *casing = true;
    }
    tone_rgb(r, g, b);
}

static void draw_vector_map(double lat, double lon, double cx, double cy, int zoom, float course, bool heading_up,
                            int mw, int mh)
{
    double mpp = 156543.03392 * cos(lat * M_PI / 180.0) / (double)(1 << zoom);
    double radius_m = hypot(mw, mh) * mpp;
    double dlat = radius_m / 110540.0;
    double dlon = radius_m / (111320.0 * cos(lat * M_PI / 180.0) + 1.0);
    float xs[VMAP_MAX_PTS];
    float ys[VMAP_MAX_PTS];
    uint32_t count = bike_vmap_count();
    static uint16_t visible[2048];
    int nvis = 0;

    /* One scan of the file. Later passes only touch features near the rider. */
    for (uint32_t i = 0; i < count && nvis < 2048; i++) {
        bike_vmap_feature_t f;
        if (!bike_vmap_feature(i, &f) || !feature_visible(&f, lat, lon, dlat, dlon)) {
            continue;
        }
        if (f.kind == BIKE_VMAP_ROAD) {
            if (zoom < 15 && f.cls == 1) {
                continue;
            }
            if (zoom < 14 && f.cls <= 3) {
                continue;
            }
        }
        visible[nvis++] = (uint16_t)i;
    }

    for (int pass = 0; pass < 4; pass++) {
        uint8_t want = pass == 0 ? BIKE_VMAP_GRASS : pass == 1 ? BIKE_VMAP_FOREST : pass == 2 ? BIKE_VMAP_PARK : BIKE_VMAP_WATER;
        uint8_t r = BIKE_MAP_GRASS_R, g = BIKE_MAP_GRASS_G, b = BIKE_MAP_GRASS_B;
        if (want == BIKE_VMAP_FOREST) {
            r = BIKE_MAP_FOREST_R;
            g = BIKE_MAP_FOREST_G;
            b = BIKE_MAP_FOREST_B;
        } else if (want == BIKE_VMAP_PARK) {
            r = BIKE_MAP_PARK_R;
            g = BIKE_MAP_PARK_G;
            b = BIKE_MAP_PARK_B;
        } else if (want == BIKE_VMAP_WATER) {
            r = BIKE_MAP_WATER_R;
            g = BIKE_MAP_WATER_G;
            b = BIKE_MAP_WATER_B;
        }
        tone_rgb(&r, &g, &b);
        for (int v = 0; v < nvis; v++) {
            bike_vmap_feature_t f;
            if (!bike_vmap_feature(visible[v], &f) || f.kind != want) {
                continue;
            }
            int n = project_feature(&f, course, heading_up, mw, mh, xs, ys);
            fill_poly(xs, ys, n, r, g, b);
        }
    }

    for (int casing_pass = 1; casing_pass >= 0; casing_pass--) {
        for (uint8_t cls = 1; cls <= 6; cls++) {
            for (int v = 0; v < nvis; v++) {
                bike_vmap_feature_t f;
                if (!bike_vmap_feature(visible[v], &f) || f.kind != BIKE_VMAP_ROAD || f.cls != cls) {
                    continue;
                }
                float width;
                uint8_t r, g, b;
                bool casing;
                road_style(cls, zoom, &width, &r, &g, &b, &casing);
                if (casing_pass && !casing) {
                    continue;
                }
                int n = project_feature(&f, course, heading_up, mw, mh, xs, ys);
                if (casing_pass) {
                    uint8_t cr = BIKE_MAP_CASING_R, cg = BIKE_MAP_CASING_G, cb = BIKE_MAP_CASING_B;
                    tone_rgb(&cr, &cg, &cb);
                    stroke_polyline(xs, ys, n, width + 2.2f, cr, cg, cb);
                } else {
                    stroke_polyline(xs, ys, n, width, r, g, b);
                }
            }
        }
    }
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
        float dx, dy;
        lonlat_to_local_px(app->route.points[i].lat_deg, app->route.points[i].lon_deg, &dx, &dy);
        local_to_screen(dx, dy, course, heading_up, mw, mh, &sx[i], &sy[i]);
    }

    float *best = g_route_best;
    int cells = mw * mh;
    if (best == NULL || cells > 240 * 320) {
        return;
    }
    for (int i = 0; i < cells; i++) {
        best[i] = 1e6f;
    }
    for (size_t i = 1; i < n; i++) {
        int x0 = (int)floorf((sx[i - 1] < sx[i] ? sx[i - 1] : sx[i]) - 16);
        int x1 = (int)ceilf((sx[i - 1] > sx[i] ? sx[i - 1] : sx[i]) + 16);
        int y0 = (int)floorf((sy[i - 1] < sy[i] ? sy[i - 1] : sy[i]) - 16);
        int y1 = (int)ceilf((sy[i - 1] > sy[i] ? sy[i - 1] : sy[i]) + 16);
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
            if (d > 10.2f) {
                continue;
            }
            bool saving = bike_theme_saving();
            uint8_t rr = BIKE_ROUTE_R;
            uint8_t rg = BIKE_ROUTE_G;
            uint8_t rb = BIKE_ROUTE_B;
            (void)saving;
            if (d <= 4.1f) {
                blend_rgb(x, y, rr, rg, rb, 255);
            } else if (d < 5.8f) {
                float t = (5.8f - d) / 1.7f;
                blend_rgb(x, y, BIKE_ROUTE_CASE_R, BIKE_ROUTE_CASE_G, BIKE_ROUTE_CASE_B, (uint8_t)(t * 230));
                blend_rgb(x, y, rr, rg, rb, (uint8_t)(180 + t * 70));
            } else if (!saving) {
                float t = (10.2f - d) / 4.4f;
                blend_rgb(x, y, BIKE_ROUTE_R, BIKE_ROUTE_G, BIKE_ROUTE_B, (uint8_t)(t * t * 90));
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

static void rot_pt(float cx, float cy, float s, float c, float lx, float ly, float *ox, float *oy)
{
    *ox = cx + lx * c + ly * s;
    *oy = cy - lx * s + ly * c;
}

static void draw_rider(int cx, int cy, float course_deg, bool heading_up)
{
    float heading = heading_up ? 0.0f : course_deg;
    float rad = heading * (float)M_PI / 180.0f;
    float s = sinf(rad);
    float c = cosf(rad);
    bool saving = bike_theme_saving();

    /* Faceted chevron from the approved mockup, tip toward travel. */
    float tipx, tipy, rx, ry, lx, ly, nx, ny, mx, my;
    rot_pt((float)cx, (float)cy, s, c, 0.0f, -13.0f, &tipx, &tipy);
    rot_pt((float)cx, (float)cy, s, c, 11.2f, 12.4f, &rx, &ry);
    rot_pt((float)cx, (float)cy, s, c, -11.2f, 12.4f, &lx, &ly);
    rot_pt((float)cx, (float)cy, s, c, 0.0f, 6.4f, &nx, &ny);
    rot_pt((float)cx, (float)cy, s, c, 6.2f, 9.6f, &mx, &my);

    if (true) {
        for (int y = cy + 8; y <= cy + 16; y++) {
            for (int x = cx - 12; x <= cx + 12; x++) {
                float d = hypotf(((float)x + 0.5f - (float)cx) / 10.0f, ((float)y + 0.5f - (float)(cy + 12)) / 2.6f);
                if (d < 1.0f) {
                    blend_rgb(x, y, 0, 0, 0, (uint8_t)((1.0f - d) * 80));
                }
            }
        }
    }

    uint8_t o = 255;
    (void)saving;
    stroke_polyline((float[]){tipx, rx, nx, lx, tipx}, (float[]){tipy, ry, ny, ly, tipy}, 5, 1.7f, o, o, o);
    fill_triangle(tipx, tipy, rx, ry, nx, ny, 0x24, 0x3F, 0xC8, 255);
    fill_triangle(tipx, tipy, lx, ly, nx, ny, 0x46, 0x66, 0xF5, 255);
    fill_triangle(tipx, tipy, nx, ny, mx, my, 0x30, 0x50, 0xE0, 255);
}

static bool label_hits_route(int tx, int ty, int tw, int th);

static void draw_label_text(lv_layer_t *layer, const char *text, int x, int y, lv_color_t color)
{
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.font = &font_ui_9;
    dsc.color = color;
    dsc.text = text;
    dsc.opa = LV_OPA_COVER;
    lv_area_t area = {x, y, x + 150, y + 18};
    lv_draw_label(layer, &dsc, &area);
}

static void draw_label_text_opa(lv_layer_t *layer, const char *text, int x, int y, lv_color_t color, lv_opa_t opa)
{
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.font = &font_ui_9;
    dsc.color = color;
    dsc.text = text;
    dsc.opa = opa;
    lv_area_t area = {x, y, x + 140, y + 14};
    lv_draw_label(layer, &dsc, &area);
}

static void fill_name_pill(int x, int y, int w, int h, lv_opa_t opa)
{
    int radius = h / 2;
    for (int py = y; py < y + h; py++) {
        for (int px = x; px < x + w; px++) {
            int dx = 0;
            int dy = 0;
            if (px < x + radius) {
                dx = (x + radius) - px;
            } else if (px >= x + w - radius) {
                dx = px - (x + w - radius - 1);
            }
            if (py < y + radius) {
                dy = (y + radius) - py;
            } else if (py >= y + h - radius) {
                dy = py - (y + h - radius - 1);
            }
            if (dx * dx + dy * dy > radius * radius) {
                continue;
            }
            blend_rgb(px, py, 0x08, 0x0C, 0x12, opa);
        }
    }
}

static bool pill_blocked(int x, int y, int w, int h, int mw, int mh)
{
    if (x < 4 || y < 24 || x + w > mw - 4 || y + h > mh - 4) {
        return true;
    }
    /* Compass and menu sit on the map corners. */
    if (y < 62 && (x < 42 || x + w > mw - 42)) {
        return true;
    }
    /* Scale bracket sits in the lower-left of the ride map. */
    if (!g_junction && x < 100 && y + h > mh - 42) {
        return true;
    }
    if (x < g_anchor_x + 22 && x + w > g_anchor_x - 22 && y < g_anchor_y + 24 && y + h > g_anchor_y - 26) {
        return true;
    }
    return label_hits_route(x, y, w, h);
}

static void draw_few_labels(lv_obj_t *canvas, bike_app_t *app, float course, bool heading_up, int mw, int mh)
{
    const char *here = NULL;
    const char *next = NULL;
    if (app->fix.has_fix) {
        /* The bundled road lines sit off the GPX in places, so allow a wide snap. */
        here = bike_roads_nearest(app->fix.lat_deg, app->fix.lon_deg, 220.0);
    }
    if (app->nav.active && app->nav.next_turn != BIKE_TURN_NONE && app->nav.next_turn != BIKE_TURN_ARRIVE &&
        app->route.count >= 2) {
        size_t start = app->nav.next_turn_index;
        if (start >= app->route.count) {
            start = app->route.count - 1;
        }
        const char *fallback = NULL;
        for (size_t k = start; k < app->route.count && k < start + 10; k++) {
            const char *name = bike_roads_nearest(app->route.points[k].lat_deg, app->route.points[k].lon_deg, 180.0);
            if (name == NULL) {
                continue;
            }
            if (fallback == NULL) {
                fallback = name;
            }
            if (here == NULL || strcmp(name, here) != 0) {
                next = name;
                break;
            }
        }
        /* Stay quiet when the turn continues on the same street. */
        if (next == NULL && fallback != NULL && (here == NULL || strcmp(fallback, here) != 0)) {
            next = fallback;
        }
    }
    if (here == NULL && next == NULL) {
        return;
    }

    lv_opa_t opa = bike_map_heading_settling() ? LV_OPA_30 : LV_OPA_80;
    lv_opa_t text_opa = bike_map_heading_settling() ? LV_OPA_40 : LV_OPA_COVER;
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    if (next != NULL) {
        float dx, dy, sx, sy;
        lonlat_to_local_px(app->nav.next_turn_lat, app->nav.next_turn_lon, &dx, &dy);
        local_to_screen(dx, dy, course, heading_up, mw, mh, &sx, &sy);
        lv_point_t size;
        lv_text_get_size(&size, next, &font_ui_9, 0, 0, 120, LV_TEXT_FLAG_NONE);
        int pw = size.x + 10;
        int ph = 14;
        int px = (int)sx - pw / 2;
        int py = (int)sy - ph - 10;
        static const int nudges[][2] = {{0, -18}, {34, -14}, {-34, -14}, {42, 6}, {-42, 6}, {0, -34},
                                        {52, -24}, {-52, -24}, {28, 22}, {-28, 22}};
        bool placed = false;
        for (int i = 0; i < 10 && !placed; i++) {
            int tx = px + nudges[i][0];
            int ty = py + nudges[i][1];
            if (tx < 6) {
                tx = 6;
            }
            if (tx + pw > mw - 6) {
                tx = mw - 6 - pw;
            }
            if (!pill_blocked(tx, ty, pw, ph, mw, mh)) {
                px = tx;
                py = ty;
                placed = true;
            }
        }
        if (placed) {
            fill_name_pill(px, py, pw, ph, opa);
            draw_label_text_opa(&layer, next, px + 5, py + 2, lv_color_hex(0xFFFFFF), text_opa);
        }
    }

    if (here != NULL) {
        lv_point_t size;
        lv_text_get_size(&size, here, &font_ui_9, 0, 0, 140, LV_TEXT_FLAG_NONE);
        int pw = size.x + 12;
        int ph = 15;
        if (pw > mw - 16) {
            pw = mw - 16;
        }
        int base_y = mh > 280 ? mh - 72 : mh - 22;
        bool placed_here = false;
        for (int row = 0; row < 5 && !placed_here; row++) {
            int py = base_y - row * 16;
            int xs[] = {(mw - pw) / 2, mw - pw - 8, 8, mw - pw - 8, 8};
            for (int i = 0; i < 5; i++) {
                int px = xs[i];
                if (px < 6) {
                    px = 6;
                }
                if (px + pw > mw - 6) {
                    px = mw - 6 - pw;
                }
                if (!pill_blocked(px, py, pw, ph, mw, mh)) {
                    fill_name_pill(px, py, pw, ph, opa);
                    draw_label_text_opa(&layer, here, px + 6, py + 2, lv_color_hex(0xFFFFFF), text_opa);
                    placed_here = true;
                    break;
                }
            }
        }
    }
    lv_canvas_finish_layer(canvas, &layer);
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
    for (int y = ty; y < y1; y++) {
        for (int x = tx; x < x1; x++) {
            if (g_route_best[y * g_mw + x] < 14.0f) {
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
    if (app->ui.road_names == BIKE_ROAD_NAMES_NONE) {
        return;
    }
    if (app->ui.road_names == BIKE_ROAD_NAMES_FEW) {
        draw_few_labels(canvas, app, course, heading_up, mw, mh);
        return;
    }
    const char *names[8];
    double lats[8];
    double lons[8];
    double radius = zoom >= 15 ? 340.0 : 640.0;
    /* Query around the map centre so the junction mini-map labels the crossing, not the rider. */
    double lat = g_clat;
    double lon = g_clon;
    if (lat == 0.0 && lon == 0.0) {
        lat = app->fix.has_fix ? app->fix.lat_deg : 56.1572;
        lon = app->fix.has_fix ? app->fix.lon_deg : 10.2107;
    }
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
        bool duplicate = false;
        for (int p = 0; p < placed; p++) {
            if (strcmp(draw_names[p], names[i]) == 0) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            continue;
        }
        float dx, dy, sx, sy;
        lonlat_to_local_px(lats[i], lons[i], &dx, &dy);
        local_to_screen(dx, dy, course, heading_up, mw, mh, &sx, &sy);
        if (sx < 18 || sy < 28 || sx > mw - 18 || sy > mh - 14) {
            continue;
        }
        lv_point_t size;
        lv_text_get_size(&size, names[i], &font_ui_9, 0, 0, 160, LV_TEXT_FLAG_NONE);
        if (size.x > mw - 16) {
            continue;
        }
        /* Sit the name beside the rider instead of under the arrow. */
        if (hypot(sx - g_anchor_x, sy - g_anchor_y) < 36.0) {
            sx += (sx <= g_anchor_x) ? -(size.x * 0.45 + 16.0) : (size.x * 0.45 + 16.0);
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
            if (ty < 26) {
                ty = 26;
            }
            if (ty + size.y > mh - 8) {
                ty = mh - 8 - size.y;
            }
            bool hits_rider = tx < g_anchor_x + 18 && tx + size.x > g_anchor_x - 18 && ty < g_anchor_y + 18 &&
                              ty + size.y > g_anchor_y - 18;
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
        lv_color_t halo = lv_color_hex(BIKE_HEX_LABEL_HALO);
        draw_label_text(&layer, draw_names[i], draw_x[i] - 1, draw_y[i], halo);
        draw_label_text(&layer, draw_names[i], draw_x[i] + 1, draw_y[i], halo);
        draw_label_text(&layer, draw_names[i], draw_x[i], draw_y[i] - 1, halo);
        draw_label_text(&layer, draw_names[i], draw_x[i], draw_y[i] + 1, halo);
        draw_label_text(&layer, draw_names[i], draw_x[i], draw_y[i],
                        lv_color_hex(bike_theme_saving() ? 0xE4E8EE : BIKE_HEX_LABEL));
    }
    lv_canvas_finish_layer(canvas, &layer);
}

void bike_map_draw(lv_obj_t *canvas, int mw, int mh, bike_app_t *app, int zoom, bool heading_up)
{
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (canvas == NULL || app == NULL || !map_bufs_ready()) {
        return;
    }
    lv_canvas_fill_bg(canvas, lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_MAP : BIKE_HEX_MAP_BG), LV_OPA_COVER);
    canvas_bind(canvas, mw, mh);
    g_junction = false;
    g_anchor_x = mw * 0.5f;
    g_anchor_y = mh * 0.68f;

    double lat = app->fix.has_fix ? app->fix.lat_deg : 56.1572;
    double lon = app->fix.has_fix ? app->fix.lon_deg : 10.2107;
    double cx, cy;
    bike_lonlat_to_world_px(lon, lat, zoom, &cx, &cy);
    g_clat = lat;
    g_clon = lon;
    g_coslat = (float)cos(lat * M_PI / 180.0);
    g_mpp = (float)(156543.03392 * (double)g_coslat / (double)(1 << zoom));
    float course = smooth_course(app->fix.course_deg, app->fix.speed_kmh);

    struct timespec t_map0, t_map1, t_route1;
    clock_gettime(CLOCK_MONOTONIC, &t_map0);
    if (vmap_ensure()) {
        draw_vector_map(lat, lon, cx, cy, zoom, course, heading_up, mw, mh);
    } else {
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
        for (int y = 0; y < mh; y++) {
            for (int x = 0; x < mw; x++) {
                double dx = x + 0.5 - g_anchor_x;
                double dy = y + 0.5 - g_anchor_y;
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
                uint16_t px = sample_tile(zoom, wx, wy, true);
                if (bike_theme_saving()) {
                    int r, g, b;
                    rgb565_split(px, &r, &g, &b);
                    uint8_t rr = (uint8_t)r, gg = (uint8_t)g, bb = (uint8_t)b;
                    tone_rgb(&rr, &gg, &bb);
                    px = rgb565(rr, gg, bb);
                }
                put_565(x, y, px);
            }
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &t_map1);
    stroke_route(app, cx, cy, zoom, course, heading_up, mw, mh);
    clock_gettime(CLOCK_MONOTONIC, &t_route1);
    draw_labels(canvas, app, cx, cy, zoom, course, heading_up, mw, mh);
    if (app->ui.static_map) {
        size_t stride = g_db->header.stride;
        size_t bytes = stride * (size_t)mh;
        if (g_static_bg == NULL || g_static_mw != mw || g_static_mh != mh) {
            free(g_static_bg);
            g_static_bg = malloc(bytes);
            g_static_mw = mw;
            g_static_mh = mh;
        }
        if (g_static_bg != NULL) {
            memcpy(g_static_bg, g_db->data, bytes);
            g_static_valid = true;
            g_static_zoom = zoom;
            g_static_lat = lat;
            g_static_lon = lon;
            g_static_course = course;
            g_static_heading_up = heading_up;
        }
    } else {
        g_static_valid = false;
    }
    draw_rider((int)g_anchor_x, (int)g_anchor_y, course, heading_up);
    g_rider_sx = g_anchor_x;
    g_rider_sy = g_anchor_y;
    lv_obj_invalidate(canvas);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    g_draw_us = (uint32_t)((t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_nsec - t0.tv_nsec) / 1000);
    if (getenv("BIKE_MAP_BENCH") != NULL) {
        uint32_t map_us = (uint32_t)((t_map1.tv_sec - t_map0.tv_sec) * 1000000 + (t_map1.tv_nsec - t_map0.tv_nsec) / 1000);
        uint32_t route_us = (uint32_t)((t_route1.tv_sec - t_map1.tv_sec) * 1000000 + (t_route1.tv_nsec - t_map1.tv_nsec) / 1000);
        fprintf(stderr, "map_draw_us %u vector_us %u route_us %u\n", (unsigned)g_draw_us, (unsigned)map_us,
                (unsigned)route_us);
    }
}

static void snap_junction_to_road(double *lat, double *lon)
{
    if (!bike_vmap_ready()) {
        return;
    }
    double best = 1e12;
    double best_lat = *lat;
    double best_lon = *lon;
    uint32_t count = bike_vmap_count();
    float coslat = (float)cos(*lat * M_PI / 180.0);
    for (uint32_t i = 0; i < count; i++) {
        bike_vmap_feature_t f;
        if (!bike_vmap_feature(i, &f) || f.kind != BIKE_VMAP_ROAD || f.cls < 3) {
            continue;
        }
        for (uint16_t p = 0; p < f.count; p++) {
            double plat, plon;
            bike_vmap_point(&f, p, &plat, &plon);
            double dy = (plat - *lat) * 110540.0;
            double dx = (plon - *lon) * 111320.0 * (double)coslat;
            double d = dx * dx + dy * dy;
            if (d < best) {
                best = d;
                best_lat = plat;
                best_lon = plon;
            }
        }
    }
    /* GPX turn vertices can sit off the street mesh. Frame the nearby junction. */
    if (best < 220.0 * 220.0 && best > 18.0 * 18.0) {
        *lat = best_lat;
        *lon = best_lon;
    }
}

static void draw_route_chevrons(bike_app_t *app, float course, bool heading_up, int mw, int mh)
{
    if (app->route.count < 2) {
        return;
    }
    float traveled = 0.0f;
    float next_mark = 18.0f;
    size_t n = app->route.count;
    if (n > BIKE_GPX_MAX_POINTS) {
        n = BIKE_GPX_MAX_POINTS;
    }
    for (size_t i = 1; i < n; i++) {
        float dx0, dy0, dx1, dy1, x0, y0, x1, y1;
        lonlat_to_local_px(app->route.points[i - 1].lat_deg, app->route.points[i - 1].lon_deg, &dx0, &dy0);
        lonlat_to_local_px(app->route.points[i].lat_deg, app->route.points[i].lon_deg, &dx1, &dy1);
        local_to_screen(dx0, dy0, course, heading_up, mw, mh, &x0, &y0);
        local_to_screen(dx1, dy1, course, heading_up, mw, mh, &x1, &y1);
        float seg = hypotf(x1 - x0, y1 - y0);
        if (seg < 0.5f) {
            continue;
        }
        float ux = (x1 - x0) / seg;
        float uy = (y1 - y0) / seg;
        while (next_mark <= traveled + seg) {
            float t = next_mark - traveled;
            float cx = x0 + ux * t;
            float cy = y0 + uy * t;
            if (cx > 10 && cy > 10 && cx < mw - 10 && cy < mh - 10) {
                float px = -uy;
                float py = ux;
                float tipx = cx + ux * 5.0f;
                float tipy = cy + uy * 5.0f;
                float lx = cx - ux * 3.5f + px * 4.0f;
                float ly = cy - uy * 3.5f + py * 4.0f;
                float rx = cx - ux * 3.5f - px * 4.0f;
                float ry = cy - uy * 3.5f - py * 4.0f;
                stroke_polyline((float[]){lx, tipx, rx}, (float[]){ly, tipy, ry}, 3, 1.6f, 255, 255, 255);
            }
            next_mark += 26.0f;
        }
        traveled += seg;
    }
}

void bike_map_draw_junction(lv_obj_t *canvas, int mw, int mh, bike_app_t *app, bool heading_up)
{
    if (canvas == NULL || app == NULL || !map_bufs_ready()) {
        return;
    }
    const int zoom = 16;
    /* Block fill: streets and parks sit on top, so the gaps read as city blocks. */
    lv_canvas_fill_bg(canvas, lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_MAP : 0x2A3344), LV_OPA_COVER);
    canvas_bind(canvas, mw, mh);
    g_junction = true;

    double turn_lat = app->nav.next_turn_lat;
    double turn_lon = app->nav.next_turn_lon;
    if (turn_lat == 0.0 && turn_lon == 0.0) {
        turn_lat = app->fix.has_fix ? app->fix.lat_deg : 56.1572;
        turn_lon = app->fix.has_fix ? app->fix.lon_deg : 10.2107;
    }
    if (vmap_ensure()) {
        snap_junction_to_road(&turn_lat, &turn_lon);
    }
    double cx, cy;
    bike_lonlat_to_world_px(turn_lon, turn_lat, zoom, &cx, &cy);
    g_clat = turn_lat;
    g_clon = turn_lon;
    g_coslat = (float)cos(turn_lat * M_PI / 180.0);
    g_mpp = (float)(156543.03392 * (double)g_coslat / (double)(1 << zoom));
    float course = smooth_course(app->fix.course_deg, app->fix.speed_kmh);

    /* Keep the junction in the middle and let the rider arrow travel toward it. */
    g_anchor_x = mw * 0.50f;
    g_anchor_y = mh * 0.40f;

    if (vmap_ensure()) {
        draw_vector_map(turn_lat, turn_lon, cx, cy, zoom, course, heading_up, mw, mh);
    }
    stroke_route(app, cx, cy, zoom, course, heading_up, mw, mh);
    draw_route_chevrons(app, course, heading_up, mw, mh);
    draw_labels(canvas, app, cx, cy, zoom, course, heading_up, mw, mh);

    double rider_lat = app->fix.has_fix ? app->fix.lat_deg : turn_lat;
    double rider_lon = app->fix.has_fix ? app->fix.lon_deg : turn_lon;
    float dx, dy, sx, sy;
    lonlat_to_local_px(rider_lat, rider_lon, &dx, &dy);
    local_to_screen(dx, dy, course, heading_up, mw, mh, &sx, &sy);
    /* If the rider is still outside the junction crop, park the arrow on the approach. */
    if (sx < 18 || sy < 18 || sx > mw - 18 || sy > mh - 18) {
        sx = mw * 0.50f;
        sy = mh * 0.78f;
    }
    draw_rider((int)sx, (int)sy, course, heading_up);

    /* 20 m bracket, matching the junction mockup scale. */
    int bar = (int)(20.0f / (g_mpp > 0.05f ? g_mpp : 1.0f) + 0.5f);
    if (bar < 12) {
        bar = 12;
    }
    if (bar > 48) {
        bar = 48;
    }
    int bx = 14;
    int by = mh - 28;
    for (int x = bx; x <= bx + bar; x++) {
        put_565(x, by, rgb565(0xE1, 0xE6, 0xEF));
        put_565(x, by + 1, rgb565(0xE1, 0xE6, 0xEF));
    }
    for (int y = by - 4; y <= by + 1; y++) {
        put_565(bx, y, rgb565(0xE1, 0xE6, 0xEF));
        put_565(bx + bar, y, rgb565(0xE1, 0xE6, 0xEF));
    }
    g_junction = false;
    lv_obj_invalidate(canvas);
}

static void static_rider_screen(bike_app_t *app, bool heading_up, int mw, int mh, float *sx, float *sy, float *arrow_course)
{
    double lat = app->fix.has_fix ? app->fix.lat_deg : g_static_lat;
    double lon = app->fix.has_fix ? app->fix.lon_deg : g_static_lon;
    float dx, dy;
    g_clat = g_static_lat;
    g_clon = g_static_lon;
    g_coslat = (float)cos(g_static_lat * M_PI / 180.0);
    lonlat_to_local_px(lat, lon, &dx, &dy);
    local_to_screen(dx, dy, g_static_course, heading_up, mw, mh, sx, sy);
    if (heading_up) {
        *arrow_course = wrap_delta(app->fix.course_deg - g_static_course);
        if (*arrow_course < 0.0f) {
            *arrow_course += 360.0f;
        }
    } else {
        *arrow_course = app->fix.course_deg;
    }
}

bool bike_map_static_needs_redraw(bike_app_t *app, bool heading_up, int heading_deg)
{
    if (app == NULL || !g_static_valid || g_static_bg == NULL) {
        return true;
    }
    if (heading_up != g_static_heading_up) {
        return true;
    }
    float delta = wrap_delta(app->fix.course_deg - g_static_course);
    if (fabsf(delta) > (float)heading_deg) {
        return true;
    }
    float sx, sy, arrow;
    g_anchor_x = (float)g_static_mw * 0.5f;
    g_anchor_y = (float)g_static_mh * 0.68f;
    static_rider_screen(app, heading_up, g_static_mw, g_static_mh, &sx, &sy, &arrow);
    if (sx < 28.0f || sy < 28.0f || sx > (float)g_static_mw - 28.0f || sy > (float)g_static_mh - 28.0f) {
        return true;
    }
    return false;
}

bool bike_map_draw_rider(lv_obj_t *canvas, int mw, int mh, bike_app_t *app, bool heading_up)
{
    if (canvas == NULL || app == NULL || !g_static_valid || g_static_bg == NULL) {
        return false;
    }
    canvas_bind(canvas, mw, mh);
    if (g_db == NULL || mw != g_static_mw || mh != g_static_mh) {
        return false;
    }
    memcpy(g_db->data, g_static_bg, g_db->header.stride * (size_t)mh);
    float sx, sy, arrow;
    static_rider_screen(app, heading_up, mw, mh, &sx, &sy, &arrow);
    g_anchor_x = (float)mw * 0.5f;
    g_anchor_y = (float)mh * 0.68f;
    /* Arrow follows the live heading even while the map stays frozen. */
    draw_rider((int)(sx + 0.5f), (int)(sy + 0.5f), arrow, false);
    g_rider_sx = sx;
    g_rider_sy = sy;
    lv_obj_invalidate(canvas);
    return true;
}
