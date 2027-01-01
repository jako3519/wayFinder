#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool valid;
    bool has_fix;
    double lat_deg;
    double lon_deg;
    float speed_kmh;
    float course_deg;
    float altitude_m;
    uint8_t satellites;
    uint8_t fix_quality;
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    bool has_time;
    bool has_date;
    bool has_speed;
    bool has_course;
    bool has_altitude;
} bike_nmea_fix_t;

typedef struct {
    bike_nmea_fix_t fix;
    char line[128];
    size_t line_len;
} bike_nmea_parser_t;

void bike_nmea_parser_init(bike_nmea_parser_t *parser);

/* XOR of bytes between '$' and '*'. Returns 0 if the sentence is malformed. */
uint8_t bike_nmea_checksum(const char *sentence);

/* Feed one complete NMEA sentence, with or without CR/LF. Returns true if a field changed. */
bool bike_nmea_feed_line(bike_nmea_parser_t *parser, const char *line);

/* Feed a raw UART byte. Returns true when a sentence completed and updated the fix. */
bool bike_nmea_feed_byte(bike_nmea_parser_t *parser, char c);

const bike_nmea_fix_t *bike_nmea_fix(const bike_nmea_parser_t *parser);

#ifdef __cplusplus
}
#endif
