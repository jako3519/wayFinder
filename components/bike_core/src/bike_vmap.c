#include "bike_vmap.h"

#include <stdlib.h>
#include <string.h>

static const uint8_t *g_data;
static size_t g_len;
static uint32_t g_count;
static uint32_t *g_off;

static uint16_t rd_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int32_t rd_i32(const uint8_t *p)
{
    return (int32_t)rd_u32(p);
}

bool bike_vmap_load(const uint8_t *data, size_t len)
{
    g_data = NULL;
    g_len = 0;
    g_count = 0;
    free(g_off);
    g_off = NULL;
    if (data == NULL || len < 12 || memcmp(data, "WFV1", 4) != 0) {
        return false;
    }
    uint32_t count = rd_u32(data + 4);
    if (count == 0 || count > 20000) {
        return false;
    }
    uint32_t *off = malloc(sizeof(uint32_t) * count);
    if (off == NULL) {
        return false;
    }
    const uint8_t *p = data + 12;
    const uint8_t *end = data + len;
    for (uint32_t i = 0; i < count; i++) {
        if (p + 20 > end) {
            free(off);
            return false;
        }
        uint16_t n = rd_u16(p + 2);
        size_t bytes = 20u + (size_t)n * 8u;
        if (n < 2 || p + bytes > end) {
            free(off);
            return false;
        }
        off[i] = (uint32_t)(p - data);
        p += bytes;
    }
    g_data = data;
    g_len = len;
    g_count = count;
    g_off = off;
    return true;
}

bool bike_vmap_ready(void)
{
    return g_data != NULL && g_off != NULL && g_count > 0;
}

uint32_t bike_vmap_count(void)
{
    return g_count;
}

bool bike_vmap_feature(uint32_t index, bike_vmap_feature_t *out)
{
    if (!bike_vmap_ready() || out == NULL || index >= g_count) {
        return false;
    }
    const uint8_t *p = g_data + g_off[index];
    out->kind = p[0];
    out->cls = p[1];
    out->count = rd_u16(p + 2);
    out->min_lat_e7 = rd_i32(p + 4);
    out->min_lon_e7 = rd_i32(p + 8);
    out->max_lat_e7 = rd_i32(p + 12);
    out->max_lon_e7 = rd_i32(p + 16);
    out->pts = p + 20;
    return true;
}

void bike_vmap_point(const bike_vmap_feature_t *feature, uint16_t index, double *lat, double *lon)
{
    const uint8_t *p = feature->pts + (size_t)index * 8u;
    *lat = rd_i32(p) / 1e7;
    *lon = rd_i32(p + 4) / 1e7;
}
