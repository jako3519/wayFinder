#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BIKE_TILE_SIZE 256
#define BIKE_MAP_ZOOM 14

typedef struct {
    int z;
    int x;
    int y;
    int px; /* pixel inside the tile, 0..255 */
    int py;
} bike_tile_pos_t;

void bike_lonlat_to_tile(double lon_deg, double lat_deg, int zoom, bike_tile_pos_t *out);

/* Pixel offset of a coordinate relative to a tile origin at the same zoom. */
void bike_lonlat_to_world_px(double lon_deg, double lat_deg, int zoom, double *wx, double *wy);

#ifdef __cplusplus
}
#endif
