#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bike_ble_proto.h"
#include "bike_gpx.h"
#include "bike_ride.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BIKE_BLE_ROUTE_BUF (96 * 1024)
#define BIKE_BLE_IDLE_SLEEP_MS 45000

typedef struct {
    uint8_t backlight;
    uint8_t autopause;
    uint8_t language;
    uint8_t language_set;
} bike_settings_t;

typedef struct {
    bike_ble_reasm_t reasm;
    uint16_t tx_seq;
    bool link_awake;
    bool transferring;
    uint32_t last_activity_ms;

    uint8_t route_buf[BIKE_BLE_ROUTE_BUF + 1];
    uint32_t route_id;
    uint32_t route_size;
    uint32_t route_crc;
    uint8_t route_fmt;
    uint32_t route_got;
    bool route_ready;

    uint8_t txq[6][BIKE_BLE_MAX_FRAME];
    size_t txq_len[6];
    uint8_t txq_head;
    uint8_t txq_tail;
    uint8_t txq_count;

    bike_settings_t settings;
    bool request_start_nav;
    bool request_stop_nav;
    bool request_start_ride;
    bool request_stop_ride;
    bool request_pause_ride;
    bool request_lap;
    bool request_sync_ride;
    bool request_sleep;
    bool request_fields;
    uint8_t fields_layout;
    uint8_t fields_slot[6];
} bike_ble_session_t;

void bike_ble_session_init(bike_ble_session_t *s);
void bike_ble_session_wake(bike_ble_session_t *s, uint32_t now_ms);
void bike_ble_session_sleep(bike_ble_session_t *s);

/* Feed raw transport bytes (may be a partial frame or several frames). */
void bike_ble_session_rx(bike_ble_session_t *s, const uint8_t *data, size_t len, uint32_t now_ms,
                         bike_gpx_track_t *route_out);

/* Queue a ride-data notify if the link is awake. */
void bike_ble_session_notify_ride(bike_ble_session_t *s, const bike_ride_t *ride, uint8_t battery_pct,
                                  uint8_t gps_status, double lat_deg, double lon_deg, uint32_t now_ms);

void bike_ble_session_tick(bike_ble_session_t *s, uint32_t now_ms);

bool bike_ble_session_pop_tx(bike_ble_session_t *s, uint8_t *out, size_t out_len, size_t *written);

#ifdef __cplusplus
}
#endif
