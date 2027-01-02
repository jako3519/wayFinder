#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

bool bike_roads_load(const char *text, size_t len);
/* Nearest named road within max_m. Returns NULL if none. */
const char *bike_roads_nearest(double lat_deg, double lon_deg, double max_m);
/* Nearby unique street names for upright map labels. Returns the count written. */
int bike_roads_nearby_labels(double lat_deg, double lon_deg, double radius_m, const char **names,
                             double *lats, double *lons, int max_out);

#ifdef __cplusplus
}
#endif
