#include "bike_ble_proto.h"
#include "bike_ble_session.h"
#include "bike_fields.h"
#include "bike_geo.h"
#include "bike_gps.h"
#include "bike_gpx.h"
#include "bike_nav.h"
#include "bike_nmea.h"
#include "bike_ride.h"
#include "bike_sensors.h"
#include "bike_tiles.h"
#include "bike_vmap.h"
#include "power_model.h"
#include "bike_i18n.h"
#include "bike_nav.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fails;

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) {                                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                   \
            g_fails++;                                                                       \
        }                                                                                    \
    } while (0)

static void test_nmea(void)
{
    bike_nmea_parser_t p;
    bike_nmea_parser_init(&p);

    const char *rmc = "$GNRMC,100000.00,A,5609.4320,N,01012.6420,E,10.5,180.0,150626,,,A";
    char line[128];
    snprintf(line, sizeof(line), "%s*%02X", rmc, bike_nmea_checksum(rmc));
    CHECK(bike_nmea_feed_line(&p, line));
    CHECK(p.fix.has_fix);
    CHECK(fabs(p.fix.lat_deg - 56.1572) < 0.0002);
    CHECK(fabs(p.fix.lon_deg - 10.2107) < 0.0002);
    CHECK(fabs(p.fix.speed_kmh - 10.5 * 1.852) < 0.05);
    CHECK(p.fix.hour == 10);

    const char *bad = "$GNRMC,100000.00,A,5609.4320,N,01012.6420,E,10.5,180.0,150626,,,A*00";
    CHECK(!bike_nmea_feed_line(&p, bad));

    const char *gga = "$GNGGA,100000.00,5609.4320,N,01012.6420,E,1,08,0.9,42.0,M,0.0,M,,";
    snprintf(line, sizeof(line), "%s*%02X", gga, bike_nmea_checksum(gga));
    CHECK(bike_nmea_feed_line(&p, line));
    CHECK(p.fix.satellites == 8);
    CHECK(fabs(p.fix.altitude_m - 42.0f) < 0.1f);

    const char *nofix = "$GNGGA,100001.00,,,,,0,00,99.9,,,,,,";
    snprintf(line, sizeof(line), "%s*%02X", nofix, bike_nmea_checksum(nofix));
    CHECK(bike_nmea_feed_line(&p, line));
    CHECK(!p.fix.has_fix);
}

static void test_geo(void)
{
    /* One degree of latitude is about 111.2 km. */
    double d = bike_haversine_m(56.0, 10.0, 57.0, 10.0);
    CHECK(d > 110000 && d < 112500);

    double Aarhus_dom = bike_haversine_m(56.1572, 10.2107, 56.1567, 10.2108);
    CHECK(Aarhus_dom < 80);

    double br = bike_bearing_deg(56.0, 10.0, 57.0, 10.0);
    CHECK(br < 5.0 || br > 355.0);

    CHECK(fabs(bike_heading_delta_deg(350, 10) - 20) < 0.01);
    CHECK(fabs(bike_knots_to_kmh(10) - 18.52) < 0.001);

    double lat = 0;
    CHECK(bike_nmea_coord_to_deg("5609.4320", 'N', &lat));
    CHECK(fabs(lat - 56.1572) < 0.0001);
}

static void test_gpx(const char *path)
{
    static bike_gpx_point_t pts[BIKE_GPX_MAX_POINTS];
    bike_gpx_track_t track;
    bike_gpx_track_init(&track, pts, BIKE_GPX_MAX_POINTS);
    static char buf[512 * 1024];
    CHECK(bike_gpx_load_file(path, &track, buf, sizeof(buf)));
    CHECK(track.count > 50);
    CHECK(fabs(track.points[0].lat_deg - 56.1572) < 0.01);
    CHECK(track.points[0].has_ele);
    CHECK(track.points[0].unix_s > 0);
    double len = bike_gpx_length_m(&track);
    CHECK(len > 4000 && len < 9000);

    uint8_t compact[4096];
    /* Compact encoder needs a short track; reuse first 10 points. */
    bike_gpx_track_t small = track;
    small.count = 10;
    size_t n = bike_gpx_write_compact(&small, compact, sizeof(compact));
    CHECK(n == 2 + 10 * 10);
    bike_gpx_track_t back;
    bike_gpx_point_t back_pts[16];
    bike_gpx_track_init(&back, back_pts, 16);
    CHECK(bike_gpx_parse_compact(compact, n, &back));
    CHECK(back.count == 10);
    CHECK(fabs(back.points[0].lat_deg - track.points[0].lat_deg) < 0.00001);
}

static void test_ride_and_nav(const char *path)
{
    static bike_gpx_point_t pts[BIKE_GPX_MAX_POINTS];
    bike_gpx_track_t track;
    bike_gpx_track_init(&track, pts, BIKE_GPX_MAX_POINTS);
    static char buf[512 * 1024];
    CHECK(bike_gpx_load_file(path, &track, buf, sizeof(buf)));

    bike_gps_gpx_src_t src;
    bike_gps_gpx_init(&src, &track, 20.0);
    bike_gps_gpx_start(&src, 0);

    bike_ride_t ride;
    bike_ride_start(&ride, 0);
    bike_nav_t nav;
    bike_nav_init(&nav);
    bike_nav_set_route(&nav, &track);
    bike_nav_start(&nav);

    bike_gps_fix_t fix;
    for (uint32_t t = 0; t < 20000; t += 500) {
        CHECK(bike_gps_gpx_poll(&src, t, &fix));
        bike_ride_update(&ride, &fix, t);
        bike_nav_update_speed(&nav, fix.lat_deg, fix.lon_deg, ride.speed_kmh);
    }
    CHECK(fix.has_date);
    CHECK(fix.year == 2026);
    CHECK(fix.month == 6);
    CHECK(fix.day == 15);
    CHECK(ride.distance_m > 200);
    CHECK(ride.speed_kmh > 5);
    CHECK(nav.remaining_m < bike_gpx_length_m(&track));
    CHECK(!nav.off_route);

    bike_nav_update(&nav, 55.0, 12.0);
    CHECK(nav.off_route);
}

static void test_ble(void)
{
    bike_ble_frame_t in, out;
    bike_ble_frame_init(&in, BIKE_MSG_CTRL, 7, BIKE_BLE_FLAG_ACK_REQ);
    in.payload[0] = BIKE_CTRL_START_NAV;
    in.length = 1;
    uint8_t raw[BIKE_BLE_MAX_FRAME];
    size_t n = bike_ble_encode(&in, raw, sizeof(raw));
    CHECK(n == BIKE_BLE_HEADER_LEN + 1 + BIKE_BLE_CRC_LEN);
    CHECK(bike_ble_decode(raw, n, &out));
    CHECK(out.type == BIKE_MSG_CTRL);
    CHECK(out.seq == 7);
    CHECK(out.payload[0] == BIKE_CTRL_START_NAV);

    raw[n - 1] ^= 0xff;
    CHECK(!bike_ble_decode(raw, n, &out));

    bike_ble_reasm_t r;
    bike_ble_reasm_init(&r);
    n = bike_ble_encode(&in, raw, sizeof(raw));
    CHECK(!bike_ble_reasm_push(&r, raw, 3, &out));
    CHECK(bike_ble_reasm_push(&r, raw + 3, n - 3, &out));
    CHECK(out.seq == 7);

    static bike_gpx_point_t pts[64];
    bike_gpx_track_t route;
    bike_gpx_track_init(&route, pts, 64);
    bike_ble_session_t s;
    bike_ble_session_init(&s);
    bike_ble_session_wake(&s, 0);

    const char *gpx = "<gpx><trk><trkseg>"
                      "<trkpt lat=\"56.15\" lon=\"10.21\"><ele>10</ele></trkpt>"
                      "<trkpt lat=\"56.16\" lon=\"10.22\"><ele>12</ele></trkpt>"
                      "</trkseg></trk></gpx>";
    uint32_t size = (uint32_t)strlen(gpx);
    uint32_t crc = bike_crc32((const uint8_t *)gpx, size);

    bike_ble_frame_t begin;
    bike_ble_frame_init(&begin, BIKE_MSG_ROUTE_BEGIN, 1, 0);
    begin.payload[0] = 1;
    begin.payload[4] = (uint8_t)size;
    begin.payload[5] = (uint8_t)(size >> 8);
    begin.payload[8] = (uint8_t)crc;
    begin.payload[9] = (uint8_t)(crc >> 8);
    begin.payload[10] = (uint8_t)(crc >> 16);
    begin.payload[11] = (uint8_t)(crc >> 24);
    begin.payload[12] = BIKE_ROUTE_FMT_GPX;
    begin.length = 13;
    n = bike_ble_encode(&begin, raw, sizeof(raw));
    bike_ble_session_rx(&s, raw, n, 10, &route);
    uint8_t tx[BIKE_BLE_MAX_FRAME];
    size_t tx_len = 0;
    CHECK(bike_ble_session_pop_tx(&s, tx, sizeof(tx), &tx_len));
    CHECK(bike_ble_decode(tx, tx_len, &out));
    CHECK(out.type == BIKE_MSG_ROUTE_ACK);
    CHECK(out.payload[0] == BIKE_ACK_OK);

    bike_ble_frame_t chunk;
    bike_ble_frame_init(&chunk, BIKE_MSG_ROUTE_CHUNK, 2, 0);
    chunk.payload[0] = 0;
    memcpy(chunk.payload + 4, gpx, size);
    chunk.length = (uint16_t)(4 + size);
    n = bike_ble_encode(&chunk, raw, sizeof(raw));
    bike_ble_session_rx(&s, raw, n, 20, &route);
    CHECK(bike_ble_session_pop_tx(&s, tx, sizeof(tx), &tx_len));

    bike_ble_frame_t end;
    bike_ble_frame_init(&end, BIKE_MSG_ROUTE_END, 3, BIKE_BLE_FLAG_LAST);
    n = bike_ble_encode(&end, raw, sizeof(raw));
    bike_ble_session_rx(&s, raw, n, 30, &route);
    CHECK(s.route_ready);
    CHECK(route.count == 2);
    CHECK(bike_ble_session_pop_tx(&s, tx, sizeof(tx), &tx_len));
    CHECK(bike_ble_decode(tx, tx_len, &out));
    CHECK(out.payload[0] == BIKE_ACK_OK);

    bike_ble_frame_t sync;
    bike_ble_frame_init(&sync, BIKE_MSG_CTRL, 4, 0);
    sync.payload[0] = BIKE_CTRL_SYNC_RIDE;
    sync.length = 1;
    n = bike_ble_encode(&sync, raw, sizeof(raw));
    bike_ble_session_rx(&s, raw, n, 40, &route);
    CHECK(s.request_sync_ride);

    bike_ble_frame_t fields;
    bike_ble_frame_init(&fields, BIKE_MSG_FIELDS, 5, 0);
    fields.payload[0] = 4;
    fields.payload[1] = BIKE_FIELD_SPEED;
    fields.payload[2] = BIKE_FIELD_DISTANCE;
    fields.payload[3] = BIKE_FIELD_TIME;
    fields.payload[4] = BIKE_FIELD_HR;
    fields.payload[5] = BIKE_FIELD_POWER;
    fields.payload[6] = BIKE_FIELD_CADENCE;
    fields.length = 7;
    n = bike_ble_encode(&fields, raw, sizeof(raw));
    bike_ble_session_rx(&s, raw, n, 50, &route);
    CHECK(s.request_fields);
    CHECK(s.fields_layout == 4);
    CHECK(s.fields_slot[1] == BIKE_FIELD_DISTANCE);

    bike_ble_frame_t lang;
    bike_ble_frame_init(&lang, BIKE_MSG_SETTINGS, 6, 0);
    lang.payload[0] = BIKE_SET_LANGUAGE;
    lang.payload[1] = 1;
    lang.length = 2;
    n = bike_ble_encode(&lang, raw, sizeof(raw));
    bike_ble_session_rx(&s, raw, n, 60, &route);
    CHECK(s.settings.language_set);
    CHECK(s.settings.language == 1);
}

static void test_fields(void)
{
    bike_ui_config_t cfg, back;
    bike_ui_config_defaults(&cfg);
    CHECK(bike_ui_config_valid(&cfg));
    CHECK(cfg.layout == BIKE_LAYOUT_MAP);
    CHECK(cfg.slot[0] == BIKE_FIELD_SPEED);
    CHECK(cfg.slot[1] == BIKE_FIELD_HR);
    uint8_t packed[BIKE_UI_CONFIG_BYTES];
    CHECK(bike_ui_config_pack(&cfg, packed, sizeof(packed)) == BIKE_UI_CONFIG_BYTES);
    CHECK(bike_ui_config_unpack(&back, packed, sizeof(packed)));
    CHECK(back.layout == BIKE_LAYOUT_MAP);
    CHECK(back.slot[5] == BIKE_FIELD_TIME);
    cfg.layout = 1;
    cfg.spare = 1;
    CHECK(bike_ui_config_pack(&cfg, packed, sizeof(packed)) == BIKE_UI_CONFIG_BYTES);
    CHECK(bike_ui_config_unpack(&back, packed, sizeof(packed)));
    CHECK(back.layout == 1);
    CHECK(back.spare == 1);
    CHECK(cfg.road_names == BIKE_ROAD_NAMES_FEW);
    CHECK(back.road_names == BIKE_ROAD_NAMES_FEW);
    cfg.road_names = BIKE_ROAD_NAMES_NONE;
    CHECK(bike_ui_config_pack(&cfg, packed, sizeof(packed)) == BIKE_UI_CONFIG_BYTES);
    CHECK(bike_ui_config_unpack(&back, packed, sizeof(packed)));
    CHECK(back.road_names == BIKE_ROAD_NAMES_NONE);
    packed[3] = 3;
    CHECK(!bike_ui_config_unpack(&back, packed, sizeof(packed)));
    bike_power_apply_preset(&cfg, BIKE_POWER_SPARE);
    CHECK(cfg.backlight_pct == 60);
    CHECK(cfg.auto_dim == 0);
    CHECK(cfg.static_map == 1);
    CHECK(cfg.static_heading_deg == 30);
    CHECK(cfg.road_names == BIKE_ROAD_NAMES_FEW);
    CHECK(cfg.spare == 1);
    CHECK(bike_power_detect_preset(&cfg) == BIKE_POWER_SPARE);
    CHECK(bike_ui_config_pack(&cfg, packed, sizeof(packed)) == BIKE_UI_CONFIG_BYTES);
    CHECK(bike_ui_config_unpack(&back, packed, sizeof(packed)));
    CHECK(back.backlight_pct == 60);
    CHECK(back.static_heading_deg == 30);
    CHECK(back.power_preset == BIKE_POWER_SPARE);
    bike_power_estimate_t normal_est, spare_est;
    bike_ui_config_t normal;
    bike_ui_config_defaults(&normal);
    bike_power_estimate(&normal, 100.0f, false, false, &normal_est);
    bike_power_estimate(&cfg, 100.0f, false, false, &spare_est);
    CHECK(normal.backlight_pct == 60);
    CHECK(normal.static_map == 0);
    CHECK(spare_est.total_ma < normal_est.total_ma);
    CHECK(spare_est.remain_min > normal_est.remain_min);
    CHECK(spare_est.screen_ma > 40.0f && spare_est.screen_ma < 44.0f);
    CHECK(cfg.auto_dim == 0);
    CHECK(bike_power_preset_hours(BIKE_POWER_NORMAL, false) == 10);
    CHECK(bike_power_preset_hours(BIKE_POWER_SPARE, false) == 16);
    CHECK(bike_power_preset_hours(BIKE_POWER_LONG, false) == 25);
    CHECK(bike_power_preset_hours(BIKE_POWER_NORMAL, true) > 10);
    bike_ui_config_t lng;
    bike_ui_config_defaults(&lng);
    bike_power_apply_preset(&lng, BIKE_POWER_LONG);
    CHECK(lng.backlight_pct == 45);
    CHECK(lng.auto_dim == 1);
    CHECK(lng.static_map == 1);
    CHECK(lng.gps_save == 1);
    CHECK(lng.no_anim == 1);
    CHECK(bike_power_detect_preset(&lng) == BIKE_POWER_LONG);
    bike_ui_config_t tight = cfg;
    tight.static_heading_deg = 90;
    bike_power_estimate_t tight_est;
    bike_power_estimate(&tight, 100.0f, false, false, &tight_est);
    CHECK(tight_est.cpu_ma < spare_est.cpu_ma);
    CHECK(spare_est.capacity_mah == BIKE_BATT_INTERNAL_MAH);
    bike_power_estimate(&cfg, 100.0f, true, false, &spare_est);
    CHECK(spare_est.capacity_mah == BIKE_BATT_INTERNAL_MAH + BIKE_BATT_MODULE_MAH);
    cfg.backlight_pct = 30;
    cfg.auto_dim = 1;
    cfg.road_names = BIKE_ROAD_NAMES_NONE;
    bike_power_mark_custom(&cfg);
    CHECK(cfg.power_preset == BIKE_POWER_CUSTOM);
    CHECK(cfg.spare == 0);
    CHECK(cfg.language == BIKE_LANG_DA);
    bike_i18n_set(BIKE_LANG_DA);
    CHECK(strcmp(bike_field_caption(BIKE_FIELD_SPEED), "FART") == 0);
    CHECK(strcmp(bike_turn_label(BIKE_TURN_SLIGHT_LEFT), "Hold venstre") == 0);
    CHECK(strcmp(bike_turn_label(BIKE_TURN_RIGHT), "Drej til højre") == 0);
    cfg.language = BIKE_LANG_EN;
    CHECK(bike_ui_config_pack(&cfg, packed, sizeof(packed)) == BIKE_UI_CONFIG_BYTES);
    CHECK(bike_ui_config_unpack(&back, packed, sizeof(packed)));
    CHECK(back.language == BIKE_LANG_EN);
    bike_i18n_set(BIKE_LANG_EN);
    CHECK(strcmp(bike_field_caption(BIKE_FIELD_SPEED), "SPEED") == 0);
    CHECK(strcmp(bike_field_caption(BIKE_FIELD_HR), "HEART RATE") == 0);
    CHECK(strcmp(bike_turn_label(BIKE_TURN_RIGHT), "Turn right") == 0);
    CHECK(strcmp(bike_tr(STR_PRESET_SAVER), "Saver") == 0);
    CHECK(strcmp(bike_tr(STR_OSM_ATTR), "Map data © OpenStreetMap contributors") == 0);
    bike_i18n_set(BIKE_LANG_DA);
    bike_ui_config_defaults(&normal);
    CHECK(bike_power_feature_save_ma(&normal, BIKE_PWR_FEAT_CPU) < 0.4f);
    CHECK(bike_power_feature_offer_ma(&normal, BIKE_PWR_FEAT_CPU) > 20.0f);
    CHECK(bike_power_feature_offer_min(&normal, 100.0f, false, BIKE_PWR_FEAT_GPS) > 0);
    bike_power_apply_preset(&normal, BIKE_POWER_SPARE);
    CHECK(bike_power_feature_save_ma(&normal, BIKE_PWR_FEAT_CPU) > 20.0f);
}

static void test_sensors_tiles(void)
{
    bike_sensor_sample_t s;
    bike_sensors_init(&s);
    uint8_t hr[] = {0x00, 142};
    CHECK(bike_sensors_parse_hr(&s, hr, 2));
    CHECK(s.heart_rate == 142);

    uint8_t pwr[] = {0x00, 0x00, 0xC8, 0x00};
    CHECK(bike_sensors_parse_power(&s, pwr, 4));
    CHECK(s.power_w == 200);

    bike_tile_pos_t pos;
    bike_lonlat_to_tile(10.2107, 56.1572, 14, &pos);
    CHECK(pos.z == 14);
    CHECK(pos.x > 8000 && pos.x < 9000);
    CHECK(pos.px >= 0 && pos.px < 256);
}

static void test_vmap(void)
{
    FILE *f = fopen("data/aarhus.vmap", "rb");
    CHECK(f != NULL);
    if (f == NULL) {
        return;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    CHECK(n > 12 && n < 768 * 1024);
    uint8_t *buf = malloc((size_t)n);
    CHECK(buf != NULL);
    if (buf == NULL) {
        fclose(f);
        return;
    }
    CHECK(fread(buf, 1, (size_t)n, f) == (size_t)n);
    fclose(f);
    CHECK(bike_vmap_load(buf, (size_t)n));
    CHECK(bike_vmap_count() > 1000);
    bike_vmap_feature_t first, last;
    CHECK(bike_vmap_feature(0, &first));
    CHECK(bike_vmap_feature(bike_vmap_count() - 1, &last));
    CHECK(first.count >= 2);
    CHECK(last.count >= 2);
    double lat, lon;
    bike_vmap_point(&last, 0, &lat, &lon);
    CHECK(lat > 56.0 && lat < 56.3);
    CHECK(lon > 10.0 && lon < 10.4);
    free(buf);
}

int main(int argc, char **argv)
{
    const char *gpx = (argc > 1) ? argv[1] : "data/aarhus.gpx";
    test_nmea();
    test_geo();
    test_gpx(gpx);
    test_ride_and_nav(gpx);
    test_ble();
    test_fields();
    test_sensors_tiles();
    test_vmap();
    if (g_fails) {
        fprintf(stderr, "%d checks failed\n", g_fails);
        return 1;
    }
    printf("All unit tests passed\n");
    return 0;
}
