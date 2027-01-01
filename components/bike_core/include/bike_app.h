#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "bike_ble_session.h"
#include "bike_fields.h"
#include "bike_gps.h"
#include "bike_gpx.h"
#include "bike_nav.h"
#include "bike_power.h"
#include "bike_record.h"
#include "bike_ride.h"
#include "bike_sensors.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BIKE_SCREEN_RIDE = 0,
    BIKE_SCREEN_NAV = 1,
    BIKE_SCREEN_SENSORS = 2,
    BIKE_SCREEN_SETTINGS = 3,
    BIKE_SCREEN_COUNT
} bike_screen_t;

typedef struct bike_app {
    bike_gps_fix_t fix;
    bike_ride_t ride;
    bike_nav_t nav;
    bike_gpx_track_t route;
    bike_gpx_point_t route_pts[BIKE_GPX_MAX_POINTS];
    bike_ble_session_t ble;
    bike_record_t rec;
    bike_sensor_sample_t sensors;
    bike_power_t power;
    bike_screen_t screen;
    float battery_pct;
    bool charging;
    int clock_h;
    int clock_m;
    int clock_s;
    int date_y;
    int date_mo;
    int date_d;
    bool prev_btn_prev;
    bool prev_btn_next;
    bool prev_btn_wake;
    uint32_t last_ui_ms;
    uint32_t last_ride_notify_ms;
    uint32_t last_rec_ms;
    bike_ui_config_t ui;
} bike_app_t;

/* bike_app_t is declared above; bike_fields.h only forward-declares it. */

void bike_app_init(bike_app_t *app);
void bike_app_tick(bike_app_t *app);
void bike_app_next_screen(bike_app_t *app);
void bike_app_prev_screen(bike_app_t *app);
void bike_app_toggle_record(bike_app_t *app);
void bike_app_toggle_pause(bike_app_t *app);
void bike_app_lap(bike_app_t *app);
void bike_app_sync_last_ride(bike_app_t *app);

#ifdef __cplusplus
}
#endif
