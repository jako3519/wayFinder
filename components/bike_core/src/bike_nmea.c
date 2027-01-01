#include "bike_nmea.h"

#include "bike_geo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

uint8_t bike_nmea_checksum(const char *sentence)
{
    if (sentence == NULL) {
        return 0;
    }
    const char *p = sentence;
    if (*p == '$') {
        p++;
    }
    uint8_t cs = 0;
    while (*p && *p != '*' && *p != '\r' && *p != '\n') {
        cs ^= (uint8_t)*p;
        p++;
    }
    return cs;
}

static bool checksum_ok(const char *line)
{
    const char *star = strchr(line, '*');
    if (star == NULL || star[1] == '\0' || star[2] == '\0') {
        return false;
    }
    int hi = hex_nibble(star[1]);
    int lo = hex_nibble(star[2]);
    if (hi < 0 || lo < 0) {
        return false;
    }
    return bike_nmea_checksum(line) == (uint8_t)((hi << 4) | lo);
}

/* Split in place. Returns field count. Empty fields are kept. */
static int split_fields(char *line, char **fields, int max_fields)
{
    int n = 0;
    char *p = line;
    if (*p == '$') {
        p++;
    }
    fields[n++] = p;
    while (*p && n < max_fields) {
        if (*p == ',' || *p == '*') {
            char end = *p;
            *p = '\0';
            p++;
            if (end == '*') {
                break;
            }
            fields[n++] = p;
            continue;
        }
        p++;
    }
    return n;
}

static bool talker_is(const char *field0, const char *type)
{
    size_t n = strlen(field0);
    if (n < 5) {
        return false;
    }
    return strcmp(field0 + (n - 3), type) == 0;
}

static void parse_hms(const char *tod, bike_nmea_fix_t *fix)
{
    if (tod == NULL || strlen(tod) < 6) {
        return;
    }
    fix->hour = (tod[0] - '0') * 10 + (tod[1] - '0');
    fix->minute = (tod[2] - '0') * 10 + (tod[3] - '0');
    fix->second = (tod[4] - '0') * 10 + (tod[5] - '0');
    fix->has_time = true;
}

static void parse_rmc(char **f, int n, bike_nmea_fix_t *fix)
{
    if (n < 10) {
        return;
    }
    parse_hms(f[1], fix);
    bool active = (f[2][0] == 'A');
    double lat = 0, lon = 0;
    bool coords = bike_nmea_coord_to_deg(f[3], f[4][0], &lat) &&
                  bike_nmea_coord_to_deg(f[5], f[6][0], &lon);
    if (active && coords) {
        fix->lat_deg = lat;
        fix->lon_deg = lon;
        fix->has_fix = true;
        fix->valid = true;
    } else if (!active) {
        fix->has_fix = false;
    }
    if (f[7][0] != '\0') {
        fix->speed_kmh = (float)bike_knots_to_kmh(strtod(f[7], NULL));
        fix->has_speed = true;
    }
    if (f[8][0] != '\0') {
        fix->course_deg = (float)strtod(f[8], NULL);
        fix->has_course = true;
    }
    if (strlen(f[9]) >= 6) {
        fix->day = (f[9][0] - '0') * 10 + (f[9][1] - '0');
        fix->month = (f[9][2] - '0') * 10 + (f[9][3] - '0');
        int yy = (f[9][4] - '0') * 10 + (f[9][5] - '0');
        fix->year = (yy >= 80) ? (1900 + yy) : (2000 + yy);
        fix->has_date = true;
    }
}

static void parse_gga(char **f, int n, bike_nmea_fix_t *fix)
{
    if (n < 10) {
        return;
    }
    parse_hms(f[1], fix);
    double lat = 0, lon = 0;
    bool coords = bike_nmea_coord_to_deg(f[2], f[3][0], &lat) &&
                  bike_nmea_coord_to_deg(f[4], f[5][0], &lon);
    int quality = atoi(f[6]);
    fix->fix_quality = (uint8_t)quality;
    if (f[7][0] != '\0') {
        fix->satellites = (uint8_t)atoi(f[7]);
    }
    if (quality > 0 && coords) {
        fix->lat_deg = lat;
        fix->lon_deg = lon;
        fix->has_fix = true;
        fix->valid = true;
    } else if (quality == 0) {
        fix->has_fix = false;
    }
    if (n > 9 && f[9][0] != '\0') {
        fix->altitude_m = (float)strtod(f[9], NULL);
        fix->has_altitude = true;
    }
}

void bike_nmea_parser_init(bike_nmea_parser_t *parser)
{
    memset(parser, 0, sizeof(*parser));
}

bool bike_nmea_feed_line(bike_nmea_parser_t *parser, const char *line)
{
    if (parser == NULL || line == NULL) {
        return false;
    }
    while (*line == '\r' || *line == '\n' || *line == ' ') {
        line++;
    }
    if (*line != '$') {
        return false;
    }
    if (!checksum_ok(line)) {
        return false;
    }

    char buf[128];
    strncpy(buf, line, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char *nl = strpbrk(buf, "\r\n");
    if (nl) {
        *nl = '\0';
    }

    char *fields[20];
    int n = split_fields(buf, fields, 20);
    if (n < 1) {
        return false;
    }
    if (talker_is(fields[0], "RMC")) {
        parse_rmc(fields, n, &parser->fix);
        return true;
    }
    if (talker_is(fields[0], "GGA")) {
        parse_gga(fields, n, &parser->fix);
        return true;
    }
    return false;
}

bool bike_nmea_feed_byte(bike_nmea_parser_t *parser, char c)
{
    if (c == '\n' || c == '\r') {
        if (parser->line_len == 0) {
            return false;
        }
        parser->line[parser->line_len] = '\0';
        parser->line_len = 0;
        return bike_nmea_feed_line(parser, parser->line);
    }
    if (parser->line_len + 1 >= sizeof(parser->line)) {
        parser->line_len = 0;
        return false;
    }
    parser->line[parser->line_len++] = c;
    return false;
}

const bike_nmea_fix_t *bike_nmea_fix(const bike_nmea_parser_t *parser)
{
    return &parser->fix;
}
