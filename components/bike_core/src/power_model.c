#include "power_model.h"

#include "bike_i18n.h"

#include <stdio.h>
#include <string.h>

static float clampf(float v, float lo, float hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static bool preset_matches(const bike_ui_config_t *cfg, const bike_ui_config_t *want)
{
    return cfg->spare == want->spare && cfg->backlight_pct == want->backlight_pct && cfg->auto_dim == want->auto_dim &&
           cfg->static_map == want->static_map && cfg->static_heading_deg == want->static_heading_deg &&
           cfg->no_anim == want->no_anim && cfg->low_cpu == want->low_cpu && cfg->gps_save == want->gps_save &&
           cfg->fields_1hz == want->fields_1hz && cfg->wifi_off == want->wifi_off && cfg->road_names == want->road_names;
}

void bike_power_apply_preset(bike_ui_config_t *cfg, uint8_t preset)
{
    if (cfg == NULL) {
        return;
    }
    if (preset == BIKE_POWER_SPARE) {
        /* Moderate spare: still comfortable to ride. Aggressive values stay on Avanceret. */
        cfg->power_preset = BIKE_POWER_SPARE;
        cfg->spare = 1;
        cfg->backlight_pct = 60;
        cfg->auto_dim = 0;
        cfg->auto_dim_s = 15;
        cfg->static_map = 1;
        cfg->static_heading_deg = 30;
        cfg->no_anim = 1;
        cfg->low_cpu = 1;
        cfg->gps_save = 1;
        cfg->fields_1hz = 1;
        cfg->wifi_off = 1;
        cfg->road_names = BIKE_ROAD_NAMES_FEW;
        return;
    }
    if (preset == BIKE_POWER_LONG) {
        cfg->power_preset = BIKE_POWER_LONG;
        cfg->spare = 0;
        cfg->backlight_pct = 45;
        cfg->auto_dim = 1;
        cfg->auto_dim_s = 8;
        cfg->static_map = 1;
        cfg->static_heading_deg = 60;
        cfg->no_anim = 1;
        cfg->low_cpu = 1;
        cfg->gps_save = 1;
        cfg->fields_1hz = 1;
        cfg->wifi_off = 1;
        cfg->road_names = BIKE_ROAD_NAMES_FEW;
        return;
    }
    cfg->power_preset = BIKE_POWER_NORMAL;
    cfg->spare = 0;
    cfg->backlight_pct = 60;
    cfg->auto_dim = 0;
    cfg->auto_dim_s = 15;
    cfg->static_map = 0;
    cfg->static_heading_deg = 30;
    cfg->no_anim = 0;
    cfg->low_cpu = 0;
    cfg->gps_save = 0;
    cfg->fields_1hz = 0;
    cfg->wifi_off = 0;
    cfg->road_names = BIKE_ROAD_NAMES_FEW;
}

uint8_t bike_power_detect_preset(const bike_ui_config_t *cfg)
{
    bike_ui_config_t spare;
    bike_ui_config_t normal;
    bike_ui_config_t lng;
    if (cfg == NULL) {
        return BIKE_POWER_NORMAL;
    }
    normal = *cfg;
    spare = *cfg;
    lng = *cfg;
    bike_power_apply_preset(&normal, BIKE_POWER_NORMAL);
    bike_power_apply_preset(&spare, BIKE_POWER_SPARE);
    bike_power_apply_preset(&lng, BIKE_POWER_LONG);
    if (preset_matches(cfg, &spare)) {
        return BIKE_POWER_SPARE;
    }
    if (preset_matches(cfg, &lng)) {
        return BIKE_POWER_LONG;
    }
    if (preset_matches(cfg, &normal)) {
        return BIKE_POWER_NORMAL;
    }
    return BIKE_POWER_CUSTOM;
}

void bike_power_mark_custom(bike_ui_config_t *cfg)
{
    if (cfg == NULL) {
        return;
    }
    cfg->power_preset = bike_power_detect_preset(cfg);
    cfg->spare = cfg->power_preset == BIKE_POWER_SPARE ? 1 : 0;
}

bool bike_power_muted_theme(const bike_ui_config_t *cfg)
{
    return cfg != NULL && cfg->power_preset == BIKE_POWER_SPARE;
}

float bike_power_backlight_ma(uint8_t percent)
{
    if (percent <= 30) {
        return BIKE_PWR_BACKLIGHT_30_MA;
    }
    if (percent <= 45) {
        float t = ((float)percent - 30.0f) / 15.0f;
        return BIKE_PWR_BACKLIGHT_30_MA + t * (BIKE_PWR_BACKLIGHT_45_MA - BIKE_PWR_BACKLIGHT_30_MA);
    }
    if (percent <= 60) {
        float t = ((float)percent - 45.0f) / 15.0f;
        return BIKE_PWR_BACKLIGHT_45_MA + t * (BIKE_PWR_BACKLIGHT_60_MA - BIKE_PWR_BACKLIGHT_45_MA);
    }
    float t = ((float)percent - 60.0f) / 40.0f;
    return BIKE_PWR_BACKLIGHT_60_MA + t * (BIKE_PWR_BACKLIGHT_100_MA - BIKE_PWR_BACKLIGHT_60_MA);
}

void bike_power_estimate(const bike_ui_config_t *cfg, float battery_pct, bool module_attached, bool wifi_syncing,
                         bike_power_estimate_t *out)
{
    bike_ui_config_t local;
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    if (cfg == NULL) {
        bike_ui_config_defaults(&local);
        cfg = &local;
    }
    uint8_t preset = bike_power_detect_preset(cfg);
    float screen = bike_power_backlight_ma(cfg->backlight_pct ? cfg->backlight_pct : 60);
    if (cfg->auto_dim && cfg->backlight_pct > 30) {
        float dimmed = bike_power_backlight_ma(30);
        float duty = preset == BIKE_POWER_LONG ? BIKE_PWR_AUTODIM_LONG_DUTY : BIKE_PWR_AUTODIM_DUTY;
        screen = screen * (1.0f - duty) + dimmed * duty;
    }
    float cpu = BIKE_PWR_BOARD_BASE_MA;
    if (cfg->low_cpu) {
        cpu += preset == BIKE_POWER_LONG ? BIKE_PWR_CPU_LONG_SLEEP_MA : BIKE_PWR_CPU_80_SLEEP_MA;
    } else {
        cpu += BIKE_PWR_CPU_240_MA;
    }
    if (!cfg->static_map) {
        cpu += BIKE_PWR_MAP_LIVE_MA;
    } else if (cfg->static_heading_deg >= 90) {
        cpu += BIKE_PWR_MAP_STATIC_90_MA;
    } else if (cfg->static_heading_deg >= 60) {
        cpu += BIKE_PWR_MAP_STATIC_60_MA;
    } else {
        /* 30° redraws more often, so the spare preset saves less than the aggressive threshold. */
        cpu += BIKE_PWR_MAP_STATIC_30_MA;
    }
    if (!cfg->no_anim) {
        cpu += BIKE_PWR_ANIM_MA;
    }
    if (!cfg->fields_1hz) {
        cpu += BIKE_PWR_FIELDS_LIVE_MA;
    }
    if (cfg->road_names == BIKE_ROAD_NAMES_ALL) {
        cpu += BIKE_PWR_ROAD_ALL_MA;
    } else if (cfg->road_names == BIKE_ROAD_NAMES_NONE) {
        cpu -= BIKE_PWR_ROAD_NONE_SAVE_MA;
    }
    float gps = cfg->gps_save ? BIKE_PWR_GNSS_SAVE_MA : BIKE_PWR_GNSS_CONT_MA;
    float ble = BIKE_PWR_BLE_MA;
    if (preset == BIKE_POWER_LONG) {
        gps = BIKE_PWR_GNSS_LONG_MA;
        ble = BIKE_PWR_BLE_LONG_MA;
    }
    float wifi = 0.0f;
    if (!cfg->wifi_off) {
        wifi = wifi_syncing ? BIKE_PWR_WIFI_SYNC_MA : BIKE_PWR_WIFI_IDLE_MA;
    } else if (wifi_syncing) {
        wifi = BIKE_PWR_WIFI_SYNC_MA;
    }
    out->screen_ma = screen;
    out->cpu_ma = cpu;
    out->gps_ma = gps;
    out->ble_ma = ble;
    out->wifi_ma = wifi;
    out->total_ma = screen + cpu + gps + ble + wifi;
    out->capacity_mah = BIKE_BATT_INTERNAL_MAH + (module_attached ? BIKE_BATT_MODULE_MAH : 0.0f);
    float pct = clampf(battery_pct, 0.0f, 100.0f);
    float remain_mah = out->capacity_mah * pct / 100.0f;
    if (out->total_ma < 1.0f) {
        out->remain_min = 0;
    } else {
        out->remain_min = (int)(remain_mah / out->total_ma * 60.0f + 0.5f);
    }
}

static void feature_baseline(const bike_ui_config_t *cfg, int feature, bike_ui_config_t *normal_choice)
{
    *normal_choice = *cfg;
    switch (feature) {
    case BIKE_PWR_FEAT_BACKLIGHT:
        normal_choice->backlight_pct = 60;
        break;
    case BIKE_PWR_FEAT_AUTODIM:
        normal_choice->auto_dim = 0;
        break;
    case BIKE_PWR_FEAT_STATIC:
        normal_choice->static_map = 0;
        break;
    case BIKE_PWR_FEAT_ANIM:
        normal_choice->no_anim = 0;
        break;
    case BIKE_PWR_FEAT_CPU:
        normal_choice->low_cpu = 0;
        break;
    case BIKE_PWR_FEAT_GPS:
        normal_choice->gps_save = 0;
        break;
    case BIKE_PWR_FEAT_FIELDS:
        normal_choice->fields_1hz = 0;
        break;
    case BIKE_PWR_FEAT_WIFI:
        normal_choice->wifi_off = 0;
        break;
    case BIKE_PWR_FEAT_ROADS:
        normal_choice->road_names = BIKE_ROAD_NAMES_FEW;
        break;
    default:
        break;
    }
}

float bike_power_feature_save_ma(const bike_ui_config_t *cfg, int feature)
{
    bike_power_estimate_t now;
    bike_power_estimate_t base;
    bike_ui_config_t choice;
    if (cfg == NULL) {
        return 0.0f;
    }
    feature_baseline(cfg, feature, &choice);
    bike_power_estimate(cfg, 100.0f, false, false, &now);
    bike_power_estimate(&choice, 100.0f, false, false, &base);
    return base.total_ma - now.total_ma;
}

int bike_power_feature_save_min(const bike_ui_config_t *cfg, float battery_pct, bool module_attached, int feature)
{
    bike_power_estimate_t now;
    bike_power_estimate_t base;
    bike_ui_config_t choice;
    if (cfg == NULL) {
        return 0;
    }
    feature_baseline(cfg, feature, &choice);
    bike_power_estimate(cfg, battery_pct, module_attached, false, &now);
    bike_power_estimate(&choice, battery_pct, module_attached, false, &base);
    return now.remain_min - base.remain_min;
}

static void feature_saving_choice(const bike_ui_config_t *cfg, int feature, bike_ui_config_t *saving)
{
    *saving = *cfg;
    switch (feature) {
    case BIKE_PWR_FEAT_BACKLIGHT:
        saving->backlight_pct = 30;
        break;
    case BIKE_PWR_FEAT_AUTODIM:
        saving->auto_dim = 1;
        break;
    case BIKE_PWR_FEAT_STATIC:
        saving->static_map = 1;
        saving->static_heading_deg = 30;
        break;
    case BIKE_PWR_FEAT_ANIM:
        saving->no_anim = 1;
        break;
    case BIKE_PWR_FEAT_CPU:
        saving->low_cpu = 1;
        break;
    case BIKE_PWR_FEAT_GPS:
        saving->gps_save = 1;
        break;
    case BIKE_PWR_FEAT_FIELDS:
        saving->fields_1hz = 1;
        break;
    case BIKE_PWR_FEAT_WIFI:
        saving->wifi_off = 1;
        break;
    case BIKE_PWR_FEAT_ROADS:
        saving->road_names = BIKE_ROAD_NAMES_NONE;
        break;
    default:
        break;
    }
}

float bike_power_feature_offer_ma(const bike_ui_config_t *cfg, int feature)
{
    bike_power_estimate_t now;
    bike_power_estimate_t offer;
    bike_ui_config_t choice;
    if (cfg == NULL) {
        return 0.0f;
    }
    feature_saving_choice(cfg, feature, &choice);
    bike_power_estimate(cfg, 100.0f, false, false, &now);
    bike_power_estimate(&choice, 100.0f, false, false, &offer);
    return now.total_ma - offer.total_ma;
}

int bike_power_feature_offer_min(const bike_ui_config_t *cfg, float battery_pct, bool module_attached, int feature)
{
    bike_power_estimate_t now;
    bike_power_estimate_t offer;
    bike_ui_config_t choice;
    if (cfg == NULL) {
        return 0;
    }
    feature_saving_choice(cfg, feature, &choice);
    bike_power_estimate(cfg, battery_pct, module_attached, false, &now);
    bike_power_estimate(&choice, battery_pct, module_attached, false, &offer);
    return offer.remain_min - now.remain_min;
}

void bike_power_format_remain(int remain_min, char *buf, size_t buf_n)
{
    if (buf == NULL || buf_n == 0) {
        return;
    }
    if (remain_min < 0) {
        remain_min = 0;
    }
    int hours = remain_min / 60;
    int mins = remain_min % 60;
    if (hours > 0) {
        snprintf(buf, buf_n, bike_tr(STR_REMAIN_HM), hours, mins);
    } else {
        snprintf(buf, buf_n, bike_tr(STR_REMAIN_M), mins);
    }
}

void bike_power_format_hours(int remain_min, char *buf, size_t buf_n)
{
    int hours;
    if (buf == NULL || buf_n == 0) {
        return;
    }
    if (remain_min < 0) {
        remain_min = 0;
    }
    hours = (remain_min + 30) / 60;
    if (hours < 1) {
        snprintf(buf, buf_n, bike_tr(STR_MIN_SHORT), remain_min);
    } else {
        snprintf(buf, buf_n, bike_tr(STR_HOURS_SHORT), hours);
    }
}

int bike_power_preset_hours(uint8_t preset, bool module_attached)
{
    bike_ui_config_t cfg;
    bike_power_estimate_t est;
    bike_ui_config_defaults(&cfg);
    bike_power_apply_preset(&cfg, preset);
    bike_power_estimate(&cfg, 100.0f, module_attached, false, &est);
    return (est.remain_min + 30) / 60;
}
