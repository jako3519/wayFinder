#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bike_ble_session.h"
#include "bike_gps.h"
#include "bike_gpx.h"
#include "bike_sensors.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Thin hardware layer. Simulator and ESP32 each implement this. */

uint32_t bike_board_millis(void);
void bike_board_delay_ms(uint32_t ms);

bool bike_board_gps_poll(bike_gps_fix_t *fix);
float bike_board_battery_percent(void);
bool bike_board_battery_charging(void);
/* Pack voltage in millivolts from the ADC when the board can read it. 0 if unavailable. */
int bike_board_battery_mv(void);
bool bike_board_battery_module_attached(void);

bool bike_board_button_prev(void);
bool bike_board_button_next(void);
bool bike_board_button_wake_link(void);

void bike_board_clock(int *hour, int *minute, int *second);

bool bike_board_load_route(bike_gpx_track_t *track);

/* Map tiles live in tiles/{z}/{x}/{y}.png on microSD or the simulator folder. */
bool bike_board_tile_read(int z, int x, int y, uint8_t *buf, size_t buf_len, size_t *got);
/* Named-road index used for the street on the turn banner. Missing file is fine. */
bool bike_board_roads_read(uint8_t *buf, size_t buf_len, size_t *got);
/* Compact vector map drawn on the device. Missing file falls back to raster tiles. */
bool bike_board_map_read(uint8_t *buf, size_t buf_len, size_t *got);

bool bike_board_ride_open(const char *filename);
bool bike_board_ride_write(const char *data, size_t len);
void bike_board_ride_close(void);
/* Read a finished ride file for BLE sync. Returns false if missing. */
bool bike_board_ride_read(const char *filename, uint8_t *buf, size_t buf_len, size_t *got);
bool bike_board_ride_size(const char *filename, size_t *size);
bool bike_board_ride_read_at(const char *filename, size_t offset, uint8_t *buf, size_t len, size_t *got);
const char *bike_board_last_ride_name(void);
uint32_t bike_board_unix_time(void);
bool bike_board_link_has_client(void);

void bike_board_set_backlight(uint8_t percent);
/* Sparetilstand: 80 MHz, GPS power-save, longer BLE intervals, Wi-Fi off. */
void bike_board_set_power_save(bool enable);
bool bike_board_power_save(void);
void bike_board_set_cpu_save(bool enable);
void bike_board_set_gps_save(bool enable, uint16_t interval_ms);
void bike_board_set_wifi_policy(bool wifi_off, bool syncing);
void bike_board_sensors_poll(bike_sensor_sample_t *out);
void bike_board_sensors_scan(bool start);

/* BLE / framed-message transport. Same session code on both targets. */
void bike_board_link_set_awake(bool awake);
bool bike_board_link_is_awake(void);
bool bike_board_link_poll_rx(uint8_t *buf, size_t buf_len, size_t *got);
bool bike_board_link_send(const uint8_t *data, size_t len);

/* Small UI/config blob. Simulator writes wayfinder.cfg. Device uses NVS. */
bool bike_board_config_load(uint8_t *buf, size_t buf_len, size_t *got);
bool bike_board_config_save(const uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif
