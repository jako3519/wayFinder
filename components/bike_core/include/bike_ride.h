#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "bike_gps.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool active;
    bool paused;
    bool has_prev;
    double prev_lat;
    double prev_lon;
    float prev_ele;
    bool has_ele;
    float ele_anchor;
    double distance_m;
    float elev_gain_m;
    float speed_kmh;
    uint32_t moving_ms;
    uint32_t last_ms;
    uint32_t start_ms;
    uint32_t lap_start_ms;
} bike_ride_t;

void bike_ride_reset(bike_ride_t *ride);
void bike_ride_start(bike_ride_t *ride, uint32_t now_ms);
void bike_ride_pause(bike_ride_t *ride);
void bike_ride_resume(bike_ride_t *ride, uint32_t now_ms);
void bike_ride_stop(bike_ride_t *ride);
void bike_ride_lap(bike_ride_t *ride, uint32_t now_ms);
void bike_ride_update(bike_ride_t *ride, const bike_gps_fix_t *fix, uint32_t now_ms);

uint32_t bike_ride_elapsed_s(const bike_ride_t *ride, uint32_t now_ms);
uint32_t bike_ride_lap_s(const bike_ride_t *ride, uint32_t now_ms);
float bike_ride_avg_kmh(const bike_ride_t *ride, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
