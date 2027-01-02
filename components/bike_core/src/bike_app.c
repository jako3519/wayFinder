#include "bike_app.h"

#include "bike_board.h"
#include "bike_fields.h"
#include "bike_i18n.h"
#include "bike_roads.h"
#include "power_model.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void wr_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void send_frame(bike_ble_frame_t *frame)
{
    uint8_t raw[BIKE_BLE_MAX_FRAME];
    size_t n = bike_ble_encode(frame, raw, sizeof(raw));
    if (n > 0) {
        bike_board_link_send(raw, n);
    }
}

void bike_app_sync_last_ride(bike_app_t *app)
{
    const char *name = bike_board_last_ride_name();
    size_t size = 0;
    if (name == NULL || name[0] == '\0' || !bike_board_ride_size(name, &size) || size == 0) {
        bike_ble_frame_t ack;
        bike_ble_frame_init(&ack, BIKE_MSG_CTRL_ACK, 0, 0);
        ack.payload[0] = BIKE_CTRL_SYNC_RIDE;
        ack.payload[1] = BIKE_ACK_PARSE;
        ack.length = 2;
        send_frame(&ack);
        return;
    }

    uint32_t crc = 0xFFFFFFFFu;
    uint8_t chunk[400];
    size_t off = 0;
    while (off < size) {
        size_t got = 0;
        size_t want = size - off;
        if (want > sizeof(chunk)) {
            want = sizeof(chunk);
        }
        if (!bike_board_ride_read_at(name, off, chunk, want, &got) || got == 0) {
            break;
        }
        for (size_t i = 0; i < got; i++) {
            crc ^= chunk[i];
            for (int b = 0; b < 8; b++) {
                uint32_t mask = -(crc & 1u);
                crc = (crc >> 1) ^ (0xEDB88320u & mask);
            }
        }
        off += got;
    }
    crc = ~crc;

    size_t name_len = strlen(name);
    if (name_len > 40) {
        name_len = 40;
    }
    bike_ble_frame_t begin;
    bike_ble_frame_init(&begin, BIKE_MSG_RIDE_BEGIN, app->ble.tx_seq++, 0);
    wr_u32(begin.payload, (uint32_t)size);
    wr_u32(begin.payload + 4, crc);
    begin.payload[8] = (uint8_t)name_len;
    memcpy(begin.payload + 9, name, name_len);
    begin.length = (uint16_t)(9 + name_len);
    send_frame(&begin);

    off = 0;
    while (off < size) {
        size_t got = 0;
        size_t want = size - off;
        if (want > sizeof(chunk)) {
            want = sizeof(chunk);
        }
        if (!bike_board_ride_read_at(name, off, chunk, want, &got) || got == 0) {
            break;
        }
        bike_ble_frame_t part;
        bike_ble_frame_init(&part, BIKE_MSG_RIDE_CHUNK, app->ble.tx_seq++, off + got >= size ? BIKE_BLE_FLAG_LAST : 0);
        wr_u32(part.payload, (uint32_t)off);
        memcpy(part.payload + 4, chunk, got);
        part.length = (uint16_t)(4 + got);
        send_frame(&part);
        off += got;
    }

    bike_ble_frame_t end;
    bike_ble_frame_init(&end, BIKE_MSG_RIDE_END, app->ble.tx_seq++, BIKE_BLE_FLAG_LAST);
    end.length = 0;
    send_frame(&end);
}

void bike_app_init(bike_app_t *app)
{
    memset(app, 0, sizeof(*app));
    bike_gpx_track_init(&app->route, app->route_pts, BIKE_GPX_MAX_POINTS);
    bike_nav_init(&app->nav);
    bike_ble_session_init(&app->ble);
    bike_record_init(&app->rec);
    bike_sensors_init(&app->sensors);
    bike_power_init(&app->power);
    bike_ride_start(&app->ride, bike_board_millis());
    app->screen = BIKE_SCREEN_RIDE;
    app->battery_pct = bike_board_battery_percent();
    app->date_y = 2026;
    app->date_mo = 6;
    app->date_d = 15;
    bike_power_activity(&app->power, bike_board_millis());
    {
        uint8_t cfg_buf[BIKE_UI_CONFIG_BYTES];
        size_t cfg_got = 0;
        bike_ui_config_defaults(&app->ui);
        if (bike_board_config_load(cfg_buf, sizeof(cfg_buf), &cfg_got)) {
            bike_ui_config_unpack(&app->ui, cfg_buf, cfg_got);
        }
        app->ui.heading_up = app->ui.heading_up ? 1 : 0;
        bike_i18n_set(app->ui.language);
    }

    if (bike_board_load_route(&app->route)) {
        bike_nav_set_route(&app->nav, &app->route);
        bike_nav_start(&app->nav);
    }

    uint8_t *roads = malloc(128 * 1024);
    if (roads != NULL) {
        size_t got = 0;
        if (bike_board_roads_read(roads, 128 * 1024, &got) && got > 0) {
            bike_roads_load((const char *)roads, got);
        }
        free(roads);
    }
}

void bike_app_next_screen(bike_app_t *app)
{
    app->screen = (bike_screen_t)((app->screen + 1) % BIKE_SCREEN_COUNT);
}

void bike_app_prev_screen(bike_app_t *app)
{
    app->screen = (bike_screen_t)((app->screen + BIKE_SCREEN_COUNT - 1) % BIKE_SCREEN_COUNT);
}

void bike_app_toggle_record(bike_app_t *app)
{
    uint32_t now = bike_board_millis();
    bike_power_activity(&app->power, now);
    if (app->rec.state == BIKE_REC_IDLE) {
        uint32_t unix_s = bike_board_unix_time();
        if (unix_s == 0) {
            unix_s = now / 1000u + 1u;
        }
        if (bike_record_start(&app->rec, unix_s)) {
            bike_ride_start(&app->ride, now);
        }
    } else {
        bike_record_stop(&app->rec);
        /* Keep ride distance and time running after a recording is saved. */
        if (!app->ride.active) {
            bike_ride_start(&app->ride, now);
        }
    }
}

void bike_app_toggle_pause(bike_app_t *app)
{
    bike_power_activity(&app->power, bike_board_millis());
    if (app->rec.state == BIKE_REC_RECORDING) {
        bike_record_pause(&app->rec);
        bike_ride_pause(&app->ride);
    } else if (app->rec.state == BIKE_REC_PAUSED) {
        bike_record_resume(&app->rec);
        bike_ride_resume(&app->ride, bike_board_millis());
    }
}

void bike_app_lap(bike_app_t *app)
{
    bike_power_activity(&app->power, bike_board_millis());
    bike_record_lap(&app->rec);
    bike_ride_lap(&app->ride, bike_board_millis());
}

void bike_app_tick(bike_app_t *app)
{
    uint32_t now = bike_board_millis();

    bike_gps_fix_t fix;
    if (bike_board_gps_poll(&fix)) {
        static uint32_t last_gps_ms;
        uint32_t min_gap = 0;
        if (app->ui.gps_save) {
            bool near_turn = app->nav.active && app->nav.next_turn != BIKE_TURN_NONE && app->nav.next_turn_m <= 300.0;
            min_gap = (near_turn || app->nav.off_route || !app->nav.active) ? 1000 : 2500;
        }
        if (min_gap > 0 && last_gps_ms != 0 && (now - last_gps_ms) < min_gap) {
            /* Hold the previous fix so adaptive GPS power-save is visible in the ride. */
        } else {
        last_gps_ms = now;
        app->fix = fix;
        bike_ride_update(&app->ride, &app->fix, now);
        if (app->nav.active && app->fix.has_fix) {
            bike_nav_update_speed(&app->nav, app->fix.lat_deg, app->fix.lon_deg, app->ride.speed_kmh);
        }
        if (app->fix.has_date) {
            app->date_y = app->fix.year;
            app->date_mo = app->fix.month;
            app->date_d = app->fix.day;
        }
        if (app->rec.state == BIKE_REC_RECORDING && (now - app->last_rec_ms) >= 1000) {
            bike_record_point(&app->rec, &app->fix, &app->sensors, app->date_y, app->date_mo, app->date_d);
            app->last_rec_ms = now;
        }
        }
    }

    bike_board_sensors_poll(&app->sensors);
    app->battery_pct = bike_board_battery_percent();
    app->charging = bike_board_battery_charging();
    if (app->fix.has_time) {
        app->clock_h = app->fix.hour;
        app->clock_m = app->fix.minute;
        app->clock_s = app->fix.second;
    } else {
        bike_board_clock(&app->clock_h, &app->clock_m, &app->clock_s);
    }

    bool bprev = bike_board_button_prev();
    bool bnext = bike_board_button_next();
    bool bwake = bike_board_button_wake_link();
    if (bprev && !app->prev_btn_prev) {
        bike_app_prev_screen(app);
        bike_power_activity(&app->power, now);
    }
    if (bnext && !app->prev_btn_next) {
        bike_app_next_screen(app);
        bike_power_activity(&app->power, now);
    }
    if (bwake && !app->prev_btn_wake) {
        bike_ble_session_wake(&app->ble, now);
        bike_board_link_set_awake(true);
        bike_power_activity(&app->power, now);
    }
    if (bike_board_link_has_client() && !app->ble.link_awake) {
        bike_ble_session_wake(&app->ble, now);
    }
    app->prev_btn_prev = bprev;
    app->prev_btn_next = bnext;
    app->prev_btn_wake = bwake;

    uint8_t rx[512];
    size_t got = 0;
    while (bike_board_link_poll_rx(rx, sizeof(rx), &got) && got > 0) {
        bike_ble_session_rx(&app->ble, rx, got, now, &app->route);
        if (app->ble.route_ready) {
            bike_nav_set_route(&app->nav, &app->route);
            bike_nav_start(&app->nav);
            app->screen = BIKE_SCREEN_RIDE;
            app->ble.route_ready = false;
            bike_power_activity(&app->power, now);
        }
    }

    if (app->ble.request_start_nav) {
        bike_nav_start(&app->nav);
        app->screen = BIKE_SCREEN_RIDE;
        app->ble.request_start_nav = false;
    }
    if (app->ble.request_stop_nav) {
        bike_nav_stop(&app->nav);
        app->ble.request_stop_nav = false;
    }
    if (app->ble.request_start_ride) {
        if (app->rec.state == BIKE_REC_IDLE) {
            bike_app_toggle_record(app);
        }
        app->ble.request_start_ride = false;
    }
    if (app->ble.request_stop_ride) {
        if (app->rec.state != BIKE_REC_IDLE) {
            bike_app_toggle_record(app);
        }
        app->ble.request_stop_ride = false;
    }
    if (app->ble.request_pause_ride) {
        bike_app_toggle_pause(app);
        app->ble.request_pause_ride = false;
    }
    if (app->ble.request_lap) {
        bike_app_lap(app);
        app->ble.request_lap = false;
    }
    if (app->ble.request_sync_ride) {
        bike_app_sync_last_ride(app);
        app->ble.request_sync_ride = false;
    }
    {
        static uint8_t last_ble_backlight;
        uint8_t ble_bl = app->ble.settings.backlight;
        if (ble_bl > 0 && last_ble_backlight != 0 && ble_bl != last_ble_backlight) {
            app->ui.backlight_pct = ble_bl <= 37 ? 30 : (ble_bl <= 52 ? 45 : (ble_bl <= 80 ? 60 : 100));
            app->power.backlight = app->ui.backlight_pct;
            bike_power_mark_custom(&app->ui);
        }
        if (ble_bl > 0) {
            last_ble_backlight = ble_bl;
        }
    }
    if (app->ble.settings.language_set) {
        app->ui.language = app->ble.settings.language ? BIKE_LANG_EN : BIKE_LANG_DA;
        bike_i18n_set(app->ui.language);
        uint8_t packed[BIKE_UI_CONFIG_BYTES];
        if (bike_ui_config_pack(&app->ui, packed, sizeof(packed)) == BIKE_UI_CONFIG_BYTES) {
            bike_board_config_save(packed, BIKE_UI_CONFIG_BYTES);
        }
        app->ble.settings.language_set = 0;
    }
    if (app->ble.request_fields) {
        bike_ui_config_t next = app->ui;
        next.layout = app->ble.fields_layout;
        memcpy(next.slot, app->ble.fields_slot, BIKE_FIELD_SLOTS);
        if (bike_ui_config_valid(&next)) {
            app->ui = next;
            uint8_t packed[BIKE_UI_CONFIG_BYTES];
            if (bike_ui_config_pack(&app->ui, packed, sizeof(packed)) == BIKE_UI_CONFIG_BYTES) {
                bike_board_config_save(packed, BIKE_UI_CONFIG_BYTES);
            }
        }
        app->ble.request_fields = false;
    }

    bike_ble_session_tick(&app->ble, now);
    bike_board_link_set_awake(app->ble.link_awake);

    app->ui.power_preset = bike_power_detect_preset(&app->ui);
    app->ui.spare = bike_power_muted_theme(&app->ui) ? 1 : 0;

    uint16_t gps_ms = 200;
    if (app->ui.gps_save) {
        bool near_turn = app->nav.active && app->nav.next_turn != BIKE_TURN_NONE && app->nav.next_turn_m <= 300.0;
        gps_ms = (near_turn || app->nav.off_route || !app->nav.active) ? 1000 : 2500;
    }
    bike_board_set_cpu_save(app->ui.low_cpu != 0);
    bike_board_set_gps_save(app->ui.gps_save != 0, gps_ms);
    bike_board_set_wifi_policy(app->ui.wifi_off != 0, app->ble.link_awake);
    bike_board_set_power_save(app->ui.low_cpu != 0);

    app->power.backlight = app->ui.backlight_pct ? app->ui.backlight_pct : 100;
    if (app->ui.auto_dim) {
        app->power.dim_backlight = 30;
        app->power.dim_after_ms = (uint32_t)app->ui.auto_dim_s * 1000u;
        app->power.sleep_after_ms = 600000;
    } else {
        app->power.dim_backlight = app->power.backlight;
        app->power.dim_after_ms = 600000;
        app->power.sleep_after_ms = 600000;
    }

    bike_power_tick(&app->power, now);
    bike_board_set_backlight(bike_power_backlight(&app->power));

    if (app->ble.link_awake && (now - app->last_ride_notify_ms) >= 1000) {
        bike_ble_session_notify_ride(&app->ble, &app->ride, (uint8_t)app->battery_pct,
                                     app->fix.has_fix ? 1 : 0, app->fix.lat_deg, app->fix.lon_deg, now);
        app->last_ride_notify_ms = now;
    }

    uint8_t tx[BIKE_BLE_MAX_FRAME];
    size_t tx_len = 0;
    while (bike_ble_session_pop_tx(&app->ble, tx, sizeof(tx), &tx_len)) {
        bike_board_link_send(tx, tx_len);
    }
}
