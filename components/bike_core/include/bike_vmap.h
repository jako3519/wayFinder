#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    BIKE_VMAP_WATER = 1,
    BIKE_VMAP_PARK = 2,
    BIKE_VMAP_FOREST = 3,
    BIKE_VMAP_GRASS = 4,
    BIKE_VMAP_ROAD = 5
};

typedef struct {
    uint8_t kind;
    uint8_t cls;
    uint16_t count;
    int32_t min_lat_e7;
    int32_t min_lon_e7;
    int32_t max_lat_e7;
    int32_t max_lon_e7;
    const uint8_t *pts; /* count pairs of little-endian int32 lat_e7, lon_e7 */
} bike_vmap_feature_t;

bool bike_vmap_load(const uint8_t *data, size_t len);
bool bike_vmap_ready(void);
uint32_t bike_vmap_count(void);
/* O(1) lookup. bike_vmap_load builds the offset table. */
bool bike_vmap_feature(uint32_t index, bike_vmap_feature_t *out);
void bike_vmap_point(const bike_vmap_feature_t *feature, uint16_t index, double *lat, double *lon);

#ifdef __cplusplus
}
#endif
