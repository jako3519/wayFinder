#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BIKE_GPX_MAX_POINTS 4096
#define BIKE_GPX_MAX_NAME 48

typedef struct {
    double lat_deg;
    double lon_deg;
    float ele_m;
    int64_t unix_s; /* 0 if the point has no timestamp */
    bool has_ele;
} bike_gpx_point_t;

typedef struct {
    char name[BIKE_GPX_MAX_NAME];
    bike_gpx_point_t *points;
    size_t count;
    size_t capacity;
} bike_gpx_track_t;

void bike_gpx_track_init(bike_gpx_track_t *track, bike_gpx_point_t *storage, size_t capacity);
void bike_gpx_track_clear(bike_gpx_track_t *track);

/* Parse GPX XML from a memory buffer. Accepts trkpt and rtept. */
bool bike_gpx_parse(const char *xml, size_t len, bike_gpx_track_t *track);

/* Load a GPX file from disk (simulator / tests). */
bool bike_gpx_load_file(const char *path, bike_gpx_track_t *track, char *file_buf, size_t file_buf_len);

/* Compact route: u16 count, then count * (i32 lat_e7, i32 lon_e7, i16 ele_m). Little-endian. */
bool bike_gpx_parse_compact(const uint8_t *data, size_t len, bike_gpx_track_t *track);
size_t bike_gpx_write_compact(const bike_gpx_track_t *track, uint8_t *out, size_t out_len);

double bike_gpx_length_m(const bike_gpx_track_t *track);

#ifdef __cplusplus
}
#endif
