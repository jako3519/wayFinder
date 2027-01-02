#include "bike_nav.h"

#include "bike_i18n.h"

#include "bike_geo.h"

#include <math.h>
#include <string.h>

void bike_nav_init(bike_nav_t *nav)
{
    memset(nav, 0, sizeof(*nav));
}

void bike_nav_set_route(bike_nav_t *nav, const bike_gpx_track_t *route)
{
    nav->route = route;
    nav->nearest_index = 0;
    nav->remaining_m = route ? bike_gpx_length_m(route) : 0;
    nav->next_turn = BIKE_TURN_NONE;
    nav->next_turn_m = 0;
}

void bike_nav_start(bike_nav_t *nav)
{
    nav->active = (nav->route != NULL && nav->route->count >= 2);
}

void bike_nav_stop(bike_nav_t *nav)
{
    nav->active = false;
}

static bike_turn_t classify_turn(double delta)
{
    double a = fabs(delta);
    if (a < 28.0) {
        return BIKE_TURN_NONE;
    }
    if (a > 150.0) {
        return BIKE_TURN_UTURN;
    }
    if (a >= 110.0) {
        return delta > 0 ? BIKE_TURN_SHARP_RIGHT : BIKE_TURN_SHARP_LEFT;
    }
    if (a < 55.0) {
        return delta > 0 ? BIKE_TURN_SLIGHT_RIGHT : BIKE_TURN_SLIGHT_LEFT;
    }
    return delta > 0 ? BIKE_TURN_RIGHT : BIKE_TURN_LEFT;
}

void bike_nav_update_speed(bike_nav_t *nav, double lat_deg, double lon_deg, float speed_kmh)
{
    bike_nav_update(nav, lat_deg, lon_deg);
    float spd = speed_kmh > 6.0f ? speed_kmh : 18.0f;
    nav->eta_s = (uint32_t)((nav->remaining_m / 1000.0) / (spd / 3600.0) + 0.5);
}

void bike_nav_update(bike_nav_t *nav, double lat_deg, double lon_deg)
{
    if (nav->route == NULL || nav->route->count < 2) {
        return;
    }
    const bike_gpx_track_t *r = nav->route;
    size_t best = 0;
    double best_d = 1e12;
    for (size_t i = 0; i < r->count; i++) {
        double d = bike_haversine_m(lat_deg, lon_deg, r->points[i].lat_deg, r->points[i].lon_deg);
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    nav->nearest_index = best;
    nav->off_route_m = best_d;
    nav->off_route = best_d > BIKE_OFF_ROUTE_M;

    double remain = 0;
    for (size_t i = best + 1; i < r->count; i++) {
        remain += bike_haversine_m(r->points[i - 1].lat_deg, r->points[i - 1].lon_deg,
                                   r->points[i].lat_deg, r->points[i].lon_deg);
    }
    nav->remaining_m = remain;

    nav->next_turn = BIKE_TURN_NONE;
    nav->next_turn_m = remain;
    nav->next_turn_lat = r->points[r->count - 1].lat_deg;
    nav->next_turn_lon = r->points[r->count - 1].lon_deg;
    nav->next_turn_index = r->count - 1;
    if (best + 2 >= r->count || remain < 25.0) {
        nav->next_turn = BIKE_TURN_ARRIVE;
        nav->next_turn_m = remain;
        return;
    }

    double acc = 0;
    for (size_t i = best + 1; i + 1 < r->count; i++) {
        acc += bike_haversine_m(r->points[i - 1].lat_deg, r->points[i - 1].lon_deg,
                                r->points[i].lat_deg, r->points[i].lon_deg);
        if (acc < 20.0) {
            continue;
        }
        double h1 = bike_bearing_deg(r->points[i - 1].lat_deg, r->points[i - 1].lon_deg,
                                     r->points[i].lat_deg, r->points[i].lon_deg);
        double h2 = bike_bearing_deg(r->points[i].lat_deg, r->points[i].lon_deg,
                                     r->points[i + 1].lat_deg, r->points[i + 1].lon_deg);
        bike_turn_t t = classify_turn(bike_heading_delta_deg(h1, h2));
        if (t != BIKE_TURN_NONE) {
            nav->next_turn = t;
            nav->next_turn_m = acc;
            nav->next_turn_lat = r->points[i].lat_deg;
            nav->next_turn_lon = r->points[i].lon_deg;
            nav->next_turn_index = i;
            return;
        }
        if (acc > 8000.0) {
            break;
        }
    }
}

const char *bike_turn_label(bike_turn_t turn)
{
    switch (turn) {
    case BIKE_TURN_LEFT:
        return bike_tr(STR_TURN_LEFT);
    case BIKE_TURN_RIGHT:
        return bike_tr(STR_TURN_RIGHT);
    case BIKE_TURN_SLIGHT_LEFT:
        return bike_tr(STR_TURN_SLIGHT_LEFT);
    case BIKE_TURN_SLIGHT_RIGHT:
        return bike_tr(STR_TURN_SLIGHT_RIGHT);
    case BIKE_TURN_SHARP_LEFT:
        return bike_tr(STR_TURN_SHARP_LEFT);
    case BIKE_TURN_SHARP_RIGHT:
        return bike_tr(STR_TURN_SHARP_RIGHT);
    case BIKE_TURN_UTURN:
        return bike_tr(STR_TURN_UTURN);
    case BIKE_TURN_ROUNDABOUT:
        return bike_tr(STR_TURN_ROUNDABOUT);
    case BIKE_TURN_ARRIVE:
        return bike_tr(STR_TURN_ARRIVE);
    default:
        return bike_tr(STR_TURN_STRAIGHT);
    }
}
