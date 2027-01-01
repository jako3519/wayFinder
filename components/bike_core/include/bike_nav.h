#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "bike_gpx.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BIKE_TURN_NONE = 0,
    BIKE_TURN_LEFT,
    BIKE_TURN_RIGHT,
    BIKE_TURN_SLIGHT_LEFT,
    BIKE_TURN_SLIGHT_RIGHT,
    BIKE_TURN_SHARP_LEFT,
    BIKE_TURN_SHARP_RIGHT,
    BIKE_TURN_UTURN,
    BIKE_TURN_ROUNDABOUT,
    BIKE_TURN_ARRIVE,
} bike_turn_t;

typedef struct {
    const bike_gpx_track_t *route;
    bool active;
    size_t nearest_index;
    double remaining_m;
    double off_route_m;
    bool off_route;
    bike_turn_t next_turn;
    double next_turn_m;
    double next_turn_lat;
    double next_turn_lon;
    size_t next_turn_index;
    uint32_t eta_s;
} bike_nav_t;

#define BIKE_OFF_ROUTE_M 45.0

void bike_nav_init(bike_nav_t *nav);
void bike_nav_set_route(bike_nav_t *nav, const bike_gpx_track_t *route);
void bike_nav_start(bike_nav_t *nav);
void bike_nav_stop(bike_nav_t *nav);
void bike_nav_update(bike_nav_t *nav, double lat_deg, double lon_deg);
void bike_nav_update_speed(bike_nav_t *nav, double lat_deg, double lon_deg, float speed_kmh);

const char *bike_turn_label(bike_turn_t turn);

#ifdef __cplusplus
}
#endif
