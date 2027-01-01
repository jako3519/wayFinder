#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

bool bike_roads_load(const char *text, size_t len);
/* Nearest named road within max_m. Returns NULL if none. */
const char *bike_roads_nearest(double lat_deg, double lon_deg, double max_m);

#ifdef __cplusplus
}
#endif
