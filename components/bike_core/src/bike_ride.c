#include "bike_ride.h"

#include "bike_geo.h"

#include <string.h>

#define ELE_HYST_M 3.0f
#define MOVE_KMH 1.5f
#define MAX_STEP_M 80.0

void bike_ride_reset(bike_ride_t *ride)
{
    memset(ride, 0, sizeof(*ride));
}

void bike_ride_start(bike_ride_t *ride, uint32_t now_ms)
{
    bike_ride_reset(ride);
    ride->active = true;
    ride->start_ms = now_ms;
    ride->last_ms = now_ms;
}

void bike_ride_pause(bike_ride_t *ride)
{
    ride->paused = true;
}

void bike_ride_resume(bike_ride_t *ride, uint32_t now_ms)
{
    ride->paused = false;
    ride->last_ms = now_ms;
}

void bike_ride_stop(bike_ride_t *ride)
{
    ride->active = false;
    ride->paused = false;
}

void bike_ride_update(bike_ride_t *ride, const bike_gps_fix_t *fix, uint32_t now_ms)
{
    if (!ride->active || ride->paused || fix == NULL || !fix->has_fix) {
        ride->last_ms = now_ms;
        return;
    }

    uint32_t dt_ms = now_ms - ride->last_ms;
    ride->last_ms = now_ms;

    if (ride->has_prev) {
        double step = bike_haversine_m(ride->prev_lat, ride->prev_lon, fix->lat_deg, fix->lon_deg);
        if (step < MAX_STEP_M) {
            ride->distance_m += step;
        }
        if (dt_ms > 0 && dt_ms < 5000) {
            float derived = (float)bike_mps_to_kmh(step / (dt_ms / 1000.0));
            if (fix->speed_kmh > 0.3f) {
                ride->speed_kmh = fix->speed_kmh;
            } else {
                ride->speed_kmh = derived;
            }
        } else if (fix->speed_kmh > 0.0f) {
            ride->speed_kmh = fix->speed_kmh;
        }
    } else if (fix->speed_kmh > 0.0f) {
        ride->speed_kmh = fix->speed_kmh;
    }

    if (ride->speed_kmh >= MOVE_KMH) {
        ride->moving_ms += dt_ms;
    }

    if (fix->altitude_m != 0.0f || ride->has_ele) {
        if (!ride->has_ele) {
            ride->ele_anchor = fix->altitude_m;
            ride->has_ele = true;
        } else if (fix->altitude_m >= ride->ele_anchor + ELE_HYST_M) {
            ride->elev_gain_m += (fix->altitude_m - ride->ele_anchor);
            ride->ele_anchor = fix->altitude_m;
        } else if (fix->altitude_m <= ride->ele_anchor - ELE_HYST_M) {
            ride->ele_anchor = fix->altitude_m;
        }
    }

    ride->prev_lat = fix->lat_deg;
    ride->prev_lon = fix->lon_deg;
    ride->prev_ele = fix->altitude_m;
    ride->has_prev = true;
}

uint32_t bike_ride_elapsed_s(const bike_ride_t *ride, uint32_t now_ms)
{
    if (!ride->active) {
        return 0;
    }
    return (now_ms - ride->start_ms) / 1000;
}
