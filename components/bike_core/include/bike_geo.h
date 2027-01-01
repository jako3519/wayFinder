#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Great-circle distance in metres (WGS84 sphere). */
double bike_haversine_m(double lat1_deg, double lon1_deg, double lat2_deg, double lon2_deg);

/* Initial bearing from point 1 to point 2, degrees in [0, 360). */
double bike_bearing_deg(double lat1_deg, double lon1_deg, double lat2_deg, double lon2_deg);

/* Smallest signed turn from heading `from_deg` to `to_deg`, in (-180, 180]. */
double bike_heading_delta_deg(double from_deg, double to_deg);

double bike_knots_to_kmh(double knots);
double bike_mps_to_kmh(double mps);

/* Convert NMEA ddmm.mmmm plus hemisphere to signed decimal degrees. */
bool bike_nmea_coord_to_deg(const char *dm, char hemi, double *out_deg);

#ifdef __cplusplus
}
#endif
