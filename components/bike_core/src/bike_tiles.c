#include "bike_tiles.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void bike_lonlat_to_world_px(double lon_deg, double lat_deg, int zoom, double *wx, double *wy)
{
    double n = (double)(1 << zoom);
    double lat = lat_deg * M_PI / 180.0;
    *wx = (lon_deg + 180.0) / 360.0 * n * BIKE_TILE_SIZE;
    double siny = sin(lat);
    if (siny > 0.9999) {
        siny = 0.9999;
    }
    if (siny < -0.9999) {
        siny = -0.9999;
    }
    *wy = (0.5 - log((1.0 + siny) / (1.0 - siny)) / (4.0 * M_PI)) * n * BIKE_TILE_SIZE;
}

void bike_lonlat_to_tile(double lon_deg, double lat_deg, int zoom, bike_tile_pos_t *out)
{
    double wx, wy;
    bike_lonlat_to_world_px(lon_deg, lat_deg, zoom, &wx, &wy);
    out->z = zoom;
    out->x = (int)floor(wx / BIKE_TILE_SIZE);
    out->y = (int)floor(wy / BIKE_TILE_SIZE);
    out->px = (int)wx % BIKE_TILE_SIZE;
    out->py = (int)wy % BIKE_TILE_SIZE;
    if (out->px < 0) {
        out->px += BIKE_TILE_SIZE;
    }
    if (out->py < 0) {
        out->py += BIKE_TILE_SIZE;
    }
}
