#include "bike_gps.h"

#include "bike_geo.h"

#include <math.h>
#include <string.h>

void bike_gps_fix_from_nmea(const bike_nmea_fix_t *nmea, uint32_t now_ms, bike_gps_fix_t *out)
{
    memset(out, 0, sizeof(*out));
    out->has_fix = nmea->has_fix;
    out->lat_deg = nmea->lat_deg;
    out->lon_deg = nmea->lon_deg;
    out->speed_kmh = nmea->speed_kmh;
    out->course_deg = nmea->course_deg;
    out->altitude_m = nmea->altitude_m;
    out->satellites = nmea->satellites;
    out->year = nmea->year;
    out->month = nmea->month;
    out->day = nmea->day;
    out->hour = nmea->hour;
    out->minute = nmea->minute;
    out->second = nmea->second;
    out->has_time = nmea->has_time;
    out->has_date = nmea->has_date;
    out->stamp_ms = now_ms;
}

void bike_gps_nmea_init(bike_gps_nmea_src_t *src)
{
    bike_nmea_parser_init(&src->nmea);
}

bool bike_gps_nmea_feed_byte(bike_gps_nmea_src_t *src, char c, uint32_t now_ms, bike_gps_fix_t *out)
{
    if (!bike_nmea_feed_byte(&src->nmea, c)) {
        return false;
    }
    bike_gps_fix_from_nmea(&src->nmea.fix, now_ms, out);
    return true;
}

void bike_gps_gpx_init(bike_gps_gpx_src_t *src, const bike_gpx_track_t *track, double speed_factor)
{
    memset(src, 0, sizeof(*src));
    src->track = track;
    src->speed_factor = (speed_factor > 0.0) ? speed_factor : 1.0;
}

void bike_gps_gpx_start(bike_gps_gpx_src_t *src, uint32_t now_ms)
{
    src->start_ms = now_ms;
    src->running = true;
    src->index = 0;
}

static int64_t track_time_or_synth(const bike_gpx_track_t *track, size_t i)
{
    if (track->points[i].unix_s != 0) {
        return track->points[i].unix_s;
    }
    /* 4 seconds per point when timestamps are missing. */
    return (int64_t)i * 4;
}

bool bike_gps_gpx_poll(bike_gps_gpx_src_t *src, uint32_t now_ms, bike_gps_fix_t *out)
{
    if (!src->running || src->track == NULL || src->track->count < 2) {
        return false;
    }
    const bike_gpx_track_t *tr = src->track;
    int64_t t0 = track_time_or_synth(tr, 0);
    int64_t t_last = track_time_or_synth(tr, tr->count - 1);
    double elapsed_s = ((double)(now_ms - src->start_ms) / 1000.0) * src->speed_factor;
    double play_t = (double)t0 + elapsed_s;
    if (play_t >= (double)t_last) {
        play_t = (double)t_last;
    }

    size_t i = src->index;
    while (i + 1 < tr->count && (double)track_time_or_synth(tr, i + 1) < play_t) {
        i++;
    }
    src->index = i;

    const bike_gpx_point_t *a = &tr->points[i];
    const bike_gpx_point_t *b = &tr->points[(i + 1 < tr->count) ? i + 1 : i];
    int64_t ta = track_time_or_synth(tr, i);
    int64_t tb = track_time_or_synth(tr, (i + 1 < tr->count) ? i + 1 : i);
    double span = (double)(tb - ta);
    double u = (span > 0.0) ? ((play_t - (double)ta) / span) : 0.0;
    if (u < 0.0) {
        u = 0.0;
    }
    if (u > 1.0) {
        u = 1.0;
    }

    memset(out, 0, sizeof(*out));
    out->has_fix = true;
    out->lat_deg = a->lat_deg + (b->lat_deg - a->lat_deg) * u;
    out->lon_deg = a->lon_deg + (b->lon_deg - a->lon_deg) * u;
    out->altitude_m = a->ele_m + (b->ele_m - a->ele_m) * (float)u;
    out->satellites = 10;
    out->course_deg = (float)bike_bearing_deg(a->lat_deg, a->lon_deg, b->lat_deg, b->lon_deg);
    double dist = bike_haversine_m(a->lat_deg, a->lon_deg, b->lat_deg, b->lon_deg);
    if (span > 0.0) {
        out->speed_kmh = (float)bike_mps_to_kmh(dist / span);
    }
    if (a->unix_s != 0) {
        int64_t tod = a->unix_s % 86400;
        if (tod < 0) {
            tod += 86400;
        }
        out->hour = (int)(tod / 3600);
        out->minute = (int)((tod % 3600) / 60);
        out->second = (int)(tod % 60);
        out->has_time = true;
        /* Civil date from Unix days (Howard Hinnant). */
        int64_t z = a->unix_s / 86400 + 719468;
        int64_t era = (z >= 0 ? z : z - 146096) / 146097;
        unsigned doe = (unsigned)(z - era * 146097);
        unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        int y = (int)yoe + (int)era * 400;
        unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        unsigned mp = (5 * doy + 2) / 153;
        unsigned d = doy - (153 * mp + 2) / 5 + 1;
        unsigned m = mp + (mp < 10 ? 3 : -9);
        y += (m <= 2);
        out->year = y;
        out->month = (int)m;
        out->day = (int)d;
        out->has_date = true;
    }
    out->stamp_ms = now_ms;
    return true;
}
