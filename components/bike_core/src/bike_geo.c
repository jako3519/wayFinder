#include "bike_geo.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double deg2rad(double d)
{
    return d * (M_PI / 180.0);
}

static double rad2deg(double r)
{
    return r * (180.0 / M_PI);
}

double bike_haversine_m(double lat1_deg, double lon1_deg, double lat2_deg, double lon2_deg)
{
    const double r = 6371000.0;
    double lat1 = deg2rad(lat1_deg);
    double lat2 = deg2rad(lat2_deg);
    double dlat = deg2rad(lat2_deg - lat1_deg);
    double dlon = deg2rad(lon2_deg - lon1_deg);
    double a = sin(dlat / 2.0) * sin(dlat / 2.0) +
               cos(lat1) * cos(lat2) * sin(dlon / 2.0) * sin(dlon / 2.0);
    double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
    return r * c;
}

double bike_bearing_deg(double lat1_deg, double lon1_deg, double lat2_deg, double lon2_deg)
{
    double lat1 = deg2rad(lat1_deg);
    double lat2 = deg2rad(lat2_deg);
    double dlon = deg2rad(lon2_deg - lon1_deg);
    double y = sin(dlon) * cos(lat2);
    double x = cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(dlon);
    double brng = rad2deg(atan2(y, x));
    if (brng < 0.0) {
        brng += 360.0;
    }
    return brng;
}

double bike_heading_delta_deg(double from_deg, double to_deg)
{
    double d = to_deg - from_deg;
    while (d > 180.0) {
        d -= 360.0;
    }
    while (d <= -180.0) {
        d += 360.0;
    }
    return d;
}

double bike_knots_to_kmh(double knots)
{
    return knots * 1.852;
}

double bike_mps_to_kmh(double mps)
{
    return mps * 3.6;
}

bool bike_nmea_coord_to_deg(const char *dm, char hemi, double *out_deg)
{
    if (dm == NULL || dm[0] == '\0' || out_deg == NULL) {
        return false;
    }
    char *end = NULL;
    double raw = strtod(dm, &end);
    if (end == dm) {
        return false;
    }
    double degrees = floor(raw / 100.0);
    double minutes = raw - degrees * 100.0;
    double deg = degrees + minutes / 60.0;
    hemi = (char)toupper((unsigned char)hemi);
    if (hemi == 'S' || hemi == 'W') {
        deg = -deg;
    } else if (hemi != 'N' && hemi != 'E') {
        return false;
    }
    *out_deg = deg;
    return true;
}
