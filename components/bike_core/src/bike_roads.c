#include "bike_roads.h"

#include "bike_geo.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define ROADS_MAX_NAMES 800
#define ROADS_MAX_SEGS 6000
#define ROAD_NAME_LEN 40

typedef struct {
    char name[ROAD_NAME_LEN];
} road_name_t;

typedef struct {
    uint16_t name;
    float lat1;
    float lon1;
    float lat2;
    float lon2;
} road_seg_t;

static road_name_t *g_names;
static road_seg_t *g_segs;
static int g_name_count;
static int g_seg_count;

static void roads_reset(void)
{
    free(g_names);
    free(g_segs);
    g_names = NULL;
    g_segs = NULL;
    g_name_count = 0;
    g_seg_count = 0;
}

bool bike_roads_load(const char *text, size_t len)
{
    roads_reset();
    if (text == NULL || len == 0) {
        return false;
    }
    g_names = calloc(ROADS_MAX_NAMES, sizeof(road_name_t));
    g_segs = calloc(ROADS_MAX_SEGS, sizeof(road_seg_t));
    if (g_names == NULL || g_segs == NULL) {
        roads_reset();
        return false;
    }

    int current = -1;
    int have_prev = 0;
    float prev_lat = 0;
    float prev_lon = 0;
    size_t i = 0;
    while (i < len) {
        size_t start = i;
        while (i < len && text[i] != '\n') {
            i++;
        }
        size_t n = i - start;
        if (i < len) {
            i++;
        }
        if (n == 0 || text[start] == '#') {
            continue;
        }
        if (text[start] == 'N' && n >= 3 && text[start + 1] == ' ') {
            if (g_name_count >= ROADS_MAX_NAMES) {
                current = -1;
                have_prev = 0;
                continue;
            }
            size_t copy = n - 2;
            if (copy >= ROAD_NAME_LEN) {
                copy = ROAD_NAME_LEN - 1;
            }
            memcpy(g_names[g_name_count].name, text + start + 2, copy);
            g_names[g_name_count].name[copy] = 0;
            current = g_name_count++;
            have_prev = 0;
            continue;
        }
        if (current < 0) {
            continue;
        }
        char line[64];
        if (n >= sizeof(line)) {
            n = sizeof(line) - 1;
        }
        memcpy(line, text + start, n);
        line[n] = 0;
        char *end = NULL;
        float lat = strtof(line, &end);
        if (end == line) {
            continue;
        }
        float lon = strtof(end, NULL);
        if (have_prev && g_seg_count < ROADS_MAX_SEGS) {
            g_segs[g_seg_count].name = (uint16_t)current;
            g_segs[g_seg_count].lat1 = prev_lat;
            g_segs[g_seg_count].lon1 = prev_lon;
            g_segs[g_seg_count].lat2 = lat;
            g_segs[g_seg_count].lon2 = lon;
            g_seg_count++;
        }
        prev_lat = lat;
        prev_lon = lon;
        have_prev = 1;
    }
    return g_seg_count > 0;
}

static double seg_dist_m(double lat, double lon, const road_seg_t *s)
{
    /* Local metres. Good enough for a nearest-street lookup. */
    double mx = 111320.0 * cos(lat * 3.141592653589793 / 180.0);
    double my = 110540.0;
    double ax = (s->lon1 - lon) * mx;
    double ay = (s->lat1 - lat) * my;
    double bx = (s->lon2 - lon) * mx;
    double by = (s->lat2 - lat) * my;
    double dx = bx - ax;
    double dy = by - ay;
    double len2 = dx * dx + dy * dy;
    double t = 0;
    if (len2 > 1e-6) {
        t = -(ax * dx + ay * dy) / len2;
        if (t < 0) {
            t = 0;
        } else if (t > 1) {
            t = 1;
        }
    }
    double px = ax + t * dx;
    double py = ay + t * dy;
    return sqrt(px * px + py * py);
}

const char *bike_roads_nearest(double lat_deg, double lon_deg, double max_m)
{
    if (g_segs == NULL || g_seg_count == 0) {
        return NULL;
    }
    double best = max_m;
    int best_name = -1;
    for (int i = 0; i < g_seg_count; i++) {
        double d = seg_dist_m(lat_deg, lon_deg, &g_segs[i]);
        if (d < best) {
            best = d;
            best_name = g_segs[i].name;
        }
    }
    if (best_name < 0) {
        return NULL;
    }
    return g_names[best_name].name;
}

int bike_roads_nearby_labels(double lat_deg, double lon_deg, double radius_m, const char **names,
                             double *lats, double *lons, int max_out)
{
    if (g_segs == NULL || names == NULL || lats == NULL || lons == NULL || max_out <= 0) {
        return 0;
    }
    if (max_out > 12) {
        max_out = 12;
    }

    static double best_d[ROADS_MAX_NAMES];
    static int best_seg[ROADS_MAX_NAMES];
    for (int n = 0; n < g_name_count; n++) {
        best_d[n] = radius_m;
        best_seg[n] = -1;
    }
    for (int i = 0; i < g_seg_count; i++) {
        int n = g_segs[i].name;
        double d = seg_dist_m(lat_deg, lon_deg, &g_segs[i]);
        if (d < best_d[n]) {
            best_d[n] = d;
            best_seg[n] = i;
        }
    }

    int chosen_seg[12];
    double chosen_d[12];
    int count = 0;
    for (int n = 0; n < g_name_count; n++) {
        if (best_seg[n] < 0) {
            continue;
        }
        int slot = count;
        if (count < max_out) {
            count++;
        } else if (best_d[n] >= chosen_d[max_out - 1]) {
            continue;
        } else {
            slot = max_out - 1;
        }
        while (slot > 0 && best_d[n] < chosen_d[slot - 1]) {
            chosen_d[slot] = chosen_d[slot - 1];
            chosen_seg[slot] = chosen_seg[slot - 1];
            slot--;
        }
        chosen_d[slot] = best_d[n];
        chosen_seg[slot] = best_seg[n];
    }
    for (int i = 0; i < count; i++) {
        const road_seg_t *s = &g_segs[chosen_seg[i]];
        names[i] = g_names[s->name].name;
        lats[i] = 0.5 * (s->lat1 + s->lat2);
        lons[i] = 0.5 * (s->lon1 + s->lon2);
    }
    return count;
}
