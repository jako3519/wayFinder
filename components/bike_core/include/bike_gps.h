#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "bike_gpx.h"
#include "bike_nmea.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool has_fix;
    double lat_deg;
    double lon_deg;
    float speed_kmh;
    float course_deg;
    float altitude_m;
    uint8_t satellites;
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    bool has_time;
    bool has_date;
    uint32_t stamp_ms;
} bike_gps_fix_t;

typedef struct {
    bike_nmea_parser_t nmea;
} bike_gps_nmea_src_t;

typedef struct {
    const bike_gpx_track_t *track;
    double speed_factor;
    uint32_t start_ms;
    bool running;
    size_t index;
} bike_gps_gpx_src_t;

void bike_gps_nmea_init(bike_gps_nmea_src_t *src);
bool bike_gps_nmea_feed_byte(bike_gps_nmea_src_t *src, char c, uint32_t now_ms, bike_gps_fix_t *out);

void bike_gps_gpx_init(bike_gps_gpx_src_t *src, const bike_gpx_track_t *track, double speed_factor);
void bike_gps_gpx_start(bike_gps_gpx_src_t *src, uint32_t now_ms);
bool bike_gps_gpx_poll(bike_gps_gpx_src_t *src, uint32_t now_ms, bike_gps_fix_t *out);

void bike_gps_fix_from_nmea(const bike_nmea_fix_t *nmea, uint32_t now_ms, bike_gps_fix_t *out);

#ifdef __cplusplus
}
#endif
