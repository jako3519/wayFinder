#include "bike_fields.h"

#include "bike_app.h"
#include "bike_i18n.h"
#include "bike_ride.h"
#include "power_model.h"

#include <stdio.h>
#include <string.h>

static const uint8_t k_default_slots[BIKE_FIELD_SLOTS] = {
    BIKE_FIELD_SPEED, BIKE_FIELD_HR, BIKE_FIELD_POWER, BIKE_FIELD_CADENCE, BIKE_FIELD_DISTANCE, BIKE_FIELD_TIME,
};

void bike_ui_config_defaults(bike_ui_config_t *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->layout = BIKE_LAYOUT_MAP;
    memcpy(cfg->slot, k_default_slots, sizeof(k_default_slots));
    cfg->heading_up = 1;
    cfg->road_names = BIKE_ROAD_NAMES_FEW;
    cfg->language = BIKE_LANG_DA;
    bike_power_apply_preset(cfg, BIKE_POWER_NORMAL);
}

bool bike_ui_config_valid(const bike_ui_config_t *cfg)
{
    if (cfg == NULL) {
        return false;
    }
    if (cfg->layout != BIKE_LAYOUT_MAP && cfg->layout != BIKE_LAYOUT_MAP_SPEED && cfg->layout != 1 &&
        cfg->layout != 2 && cfg->layout != 4 && cfg->layout != 6) {
        return false;
    }
    for (int i = 0; i < BIKE_FIELD_SLOTS; i++) {
        if (cfg->slot[i] >= BIKE_FIELD_COUNT) {
            return false;
        }
    }
    if (cfg->road_names > BIKE_ROAD_NAMES_NONE) {
        return false;
    }
    if (cfg->power_preset > BIKE_POWER_CUSTOM) {
        return false;
    }
    if (cfg->backlight_pct != 30 && cfg->backlight_pct != 45 && cfg->backlight_pct != 60 && cfg->backlight_pct != 100) {
        return false;
    }
    if (cfg->static_heading_deg != 30 && cfg->static_heading_deg != 60 && cfg->static_heading_deg != 90) {
        return false;
    }
    if (cfg->auto_dim_s != 8 && cfg->auto_dim_s != 15 && cfg->auto_dim_s != 30) {
        return false;
    }
    if (cfg->language > BIKE_LANG_EN) {
        return false;
    }
    return true;
}

void bike_ui_config_set_layout(bike_ui_config_t *cfg, uint8_t layout)
{
    bike_ui_config_t probe = *cfg;
    probe.layout = layout;
    if (!bike_ui_config_valid(&probe)) {
        return;
    }
    cfg->layout = layout;
}

const char *bike_field_caption(uint8_t id)
{
    switch (id) {
    case BIKE_FIELD_SPEED:
        return bike_tr(STR_CAP_SPEED);
    case BIKE_FIELD_HR:
        return bike_tr(STR_CAP_HR);
    case BIKE_FIELD_POWER:
        return bike_tr(STR_CAP_POWER);
    case BIKE_FIELD_CADENCE:
        return bike_tr(STR_CAP_CADENCE);
    case BIKE_FIELD_DISTANCE:
        return bike_tr(STR_CAP_DISTANCE);
    case BIKE_FIELD_TIME:
        return bike_tr(STR_CAP_TIME);
    case BIKE_FIELD_AVG_SPEED:
        return bike_tr(STR_CAP_AVG);
    case BIKE_FIELD_ELEV:
        return bike_tr(STR_CAP_ELEV);
    case BIKE_FIELD_CLOCK:
        return bike_tr(STR_CAP_CLOCK);
    case BIKE_FIELD_LAP_TIME:
        return bike_tr(STR_CAP_LAP);
    case BIKE_FIELD_TURN_DIST:
        return bike_tr(STR_CAP_TURN);
    case BIKE_FIELD_REMAINING:
        return bike_tr(STR_CAP_REMAIN);
    default:
        return "";
    }
}

static void fmt_hms(char *buf, size_t n, uint32_t s)
{
    snprintf(buf, n, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)((s / 60) % 60),
             (unsigned long)(s % 60));
}

void bike_field_format(uint8_t id, const bike_app_t *app, uint32_t now_ms, char *value, size_t value_n, char *unit,
                       size_t unit_n)
{
    if (value_n) {
        value[0] = '\0';
    }
    if (unit_n) {
        unit[0] = '\0';
    }
    if (app == NULL || value_n == 0) {
        return;
    }

    switch (id) {
    case BIKE_FIELD_SPEED: {
        float spd = app->ride.speed_kmh;
        if (spd < 0.3f && app->fix.has_fix) {
            spd = app->fix.speed_kmh;
        }
        snprintf(value, value_n, "%.1f", spd);
        snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_KMH));
        break;
    }
    case BIKE_FIELD_HR:
        if (app->sensors.hr_present) {
            snprintf(value, value_n, "%u", app->sensors.heart_rate);
        } else {
            snprintf(value, value_n, "--");
        }
        snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_BPM));
        break;
    case BIKE_FIELD_POWER:
        if (app->sensors.power_present) {
            snprintf(value, value_n, "%u", app->sensors.power_w);
        } else {
            snprintf(value, value_n, "--");
        }
        snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_W));
        break;
    case BIKE_FIELD_CADENCE:
        if (app->sensors.csc_present) {
            snprintf(value, value_n, "%u", app->sensors.cadence_rpm);
        } else {
            snprintf(value, value_n, "--");
        }
        snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_RPM));
        break;
    case BIKE_FIELD_DISTANCE:
        snprintf(value, value_n, "%.2f", app->ride.distance_m / 1000.0);
        snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_KM));
        break;
    case BIKE_FIELD_TIME:
        fmt_hms(value, value_n, bike_ride_elapsed_s(&app->ride, now_ms));
        break;
    case BIKE_FIELD_AVG_SPEED: {
        float avg = bike_ride_avg_kmh(&app->ride, now_ms);
        snprintf(value, value_n, "%.1f", avg);
        snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_KMH));
        break;
    }
    case BIKE_FIELD_ELEV:
        snprintf(value, value_n, "%.0f", app->ride.elev_gain_m);
        snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_M));
        break;
    case BIKE_FIELD_CLOCK:
        snprintf(value, value_n, "%02d:%02d", app->clock_h, app->clock_m);
        break;
    case BIKE_FIELD_LAP_TIME:
        fmt_hms(value, value_n, bike_ride_lap_s(&app->ride, now_ms));
        break;
    case BIKE_FIELD_TURN_DIST:
        if (app->route.count < 2) {
            snprintf(value, value_n, "--");
        } else if (app->nav.next_turn_m >= 1000.0) {
            snprintf(value, value_n, "%.1f", app->nav.next_turn_m / 1000.0);
            snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_KM));
        } else {
            snprintf(value, value_n, "%.0f", app->nav.next_turn_m);
            snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_M));
        }
        break;
    case BIKE_FIELD_REMAINING:
        snprintf(value, value_n, "%.2f", app->nav.remaining_m / 1000.0);
        snprintf(unit, unit_n, "%s", bike_tr(STR_UNIT_KM));
        break;
    default:
        snprintf(value, value_n, "--");
        break;
    }
}

size_t bike_ui_config_pack(const bike_ui_config_t *cfg, uint8_t *out, size_t out_n)
{
    if (cfg == NULL || out == NULL || out_n < BIKE_UI_CONFIG_BYTES) {
        return 0;
    }
    memset(out, 0, BIKE_UI_CONFIG_BYTES);
    out[0] = 'W';
    out[1] = 'F';
    out[2] = 5;
    out[3] = cfg->layout;
    memcpy(out + 4, cfg->slot, BIKE_FIELD_SLOTS);
    out[10] = cfg->heading_up ? 1 : 0;
    out[11] = cfg->spare ? 1 : 0;
    out[12] = cfg->spare_auto_off ? 1 : 0;
    out[13] = cfg->road_names;
    out[14] = cfg->power_preset;
    out[15] = cfg->backlight_pct;
    out[16] = cfg->auto_dim ? 1 : 0;
    out[17] = cfg->auto_dim_s;
    out[18] = cfg->static_map ? 1 : 0;
    out[19] = cfg->static_heading_deg;
    out[20] = cfg->no_anim ? 1 : 0;
    out[21] = cfg->low_cpu ? 1 : 0;
    out[22] = cfg->gps_save ? 1 : 0;
    out[23] = cfg->fields_1hz ? 1 : 0;
    out[24] = cfg->wifi_off ? 1 : 0;
    out[25] = cfg->language == BIKE_LANG_EN ? BIKE_LANG_EN : BIKE_LANG_DA;
    return BIKE_UI_CONFIG_BYTES;
}

bool bike_ui_config_unpack(bike_ui_config_t *cfg, const uint8_t *in, size_t in_n)
{
    bike_ui_config_t tmp;
    if (cfg == NULL || in == NULL || in_n < 11) {
        return false;
    }
    bike_ui_config_defaults(&tmp);
    if (in[0] != 'W' || in[1] != 'F' || in[2] < 1 || in[2] > 5) {
        return false;
    }
    tmp.layout = in[3];
    memcpy(tmp.slot, in + 4, BIKE_FIELD_SLOTS);
    tmp.heading_up = in[10] ? 1 : 0;
    if (in[2] >= 2 && in_n >= 13) {
        tmp.spare = in[11] ? 1 : 0;
        tmp.spare_auto_off = in[12] ? 1 : 0;
    }
    if (in[2] >= 3 && in_n >= 14 && in[13] <= BIKE_ROAD_NAMES_NONE) {
        tmp.road_names = in[13];
    }
    if (in[2] >= 4 && in_n >= 25) {
        tmp.power_preset = in[14];
        tmp.backlight_pct = in[15];
        tmp.auto_dim = in[16] ? 1 : 0;
        tmp.auto_dim_s = in[17];
        tmp.static_map = in[18] ? 1 : 0;
        tmp.static_heading_deg = in[19];
        tmp.no_anim = in[20] ? 1 : 0;
        tmp.low_cpu = in[21] ? 1 : 0;
        tmp.gps_save = in[22] ? 1 : 0;
        tmp.fields_1hz = in[23] ? 1 : 0;
        tmp.wifi_off = in[24] ? 1 : 0;
        if (in[2] >= 5 && in_n >= 26 && in[25] <= BIKE_LANG_EN) {
            tmp.language = in[25];
        }
    } else if (tmp.spare) {
        uint8_t roads = tmp.road_names;
        bike_power_apply_preset(&tmp, BIKE_POWER_SPARE);
        tmp.road_names = roads;
        bike_power_mark_custom(&tmp);
    }
    if (!bike_ui_config_valid(&tmp)) {
        return false;
    }
    *cfg = tmp;
    return true;
}
