#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bike_fields.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Calibratable current draws, in milliamps. Midpoints of the measured ranges. */
#define BIKE_PWR_BACKLIGHT_100_MA 70.0f
#define BIKE_PWR_BACKLIGHT_60_MA 42.0f
#define BIKE_PWR_BACKLIGHT_45_MA 32.0f
#define BIKE_PWR_BACKLIGHT_30_MA 22.0f
#define BIKE_PWR_CPU_240_MA 50.0f
#define BIKE_PWR_CPU_80_SLEEP_MA 15.0f
#define BIKE_PWR_CPU_LONG_SLEEP_MA 12.0f
#define BIKE_PWR_BOARD_BASE_MA 12.0f
#define BIKE_PWR_MAP_LIVE_MA 8.0f
#define BIKE_PWR_MAP_STATIC_90_MA 2.0f
#define BIKE_PWR_MAP_STATIC_60_MA 3.5f
#define BIKE_PWR_MAP_STATIC_30_MA 7.0f
#define BIKE_PWR_ANIM_MA 4.0f
#define BIKE_PWR_FIELDS_LIVE_MA 3.0f
#define BIKE_PWR_ROAD_ALL_MA 2.0f
#define BIKE_PWR_ROAD_NONE_SAVE_MA 1.0f
#define BIKE_PWR_GNSS_CONT_MA 25.0f
#define BIKE_PWR_GNSS_SAVE_MA 12.0f
#define BIKE_PWR_GNSS_LONG_MA 8.0f
#define BIKE_PWR_BLE_MA 4.0f
#define BIKE_PWR_BLE_LONG_MA 3.0f
#define BIKE_PWR_WIFI_IDLE_MA 4.0f
#define BIKE_PWR_WIFI_SYNC_MA 100.0f
#define BIKE_PWR_AUTODIM_DUTY 0.30f
#define BIKE_PWR_AUTODIM_LONG_DUTY 0.95f

#define BIKE_BATT_INTERNAL_MAH 1500.0f
#define BIKE_BATT_MODULE_MAH 3000.0f

#define BIKE_POWER_NORMAL 0
#define BIKE_POWER_SPARE 1
#define BIKE_POWER_LONG 2
#define BIKE_POWER_CUSTOM 3

typedef struct {
    float screen_ma;
    float cpu_ma;
    float gps_ma;
    float ble_ma;
    float wifi_ma;
    float total_ma;
    float capacity_mah;
    int remain_min;
} bike_power_estimate_t;

void bike_power_apply_preset(bike_ui_config_t *cfg, uint8_t preset);
uint8_t bike_power_detect_preset(const bike_ui_config_t *cfg);
void bike_power_mark_custom(bike_ui_config_t *cfg);
bool bike_power_muted_theme(const bike_ui_config_t *cfg);

float bike_power_backlight_ma(uint8_t percent);
void bike_power_estimate(const bike_ui_config_t *cfg, float battery_pct, bool module_attached, bool wifi_syncing,
                         bike_power_estimate_t *out);
/* Saving of the current choice versus the Normal choice for the same feature. Positive means less current. */
float bike_power_feature_save_ma(const bike_ui_config_t *cfg, int feature);
int bike_power_feature_save_min(const bike_ui_config_t *cfg, float battery_pct, bool module_attached, int feature);
/* Saving if this feature is switched to its power-saving choice from the current settings. */
float bike_power_feature_offer_ma(const bike_ui_config_t *cfg, int feature);
int bike_power_feature_offer_min(const bike_ui_config_t *cfg, float battery_pct, bool module_attached, int feature);
void bike_power_format_remain(int remain_min, char *buf, size_t buf_n);
void bike_power_format_hours(int remain_min, char *buf, size_t buf_n);
int bike_power_preset_hours(uint8_t preset, bool module_attached);

enum {
    BIKE_PWR_FEAT_BACKLIGHT = 0,
    BIKE_PWR_FEAT_AUTODIM,
    BIKE_PWR_FEAT_STATIC,
    BIKE_PWR_FEAT_ANIM,
    BIKE_PWR_FEAT_CPU,
    BIKE_PWR_FEAT_GPS,
    BIKE_PWR_FEAT_FIELDS,
    BIKE_PWR_FEAT_WIFI,
    BIKE_PWR_FEAT_ROADS,
    BIKE_PWR_FEAT_COUNT
};

#ifdef __cplusplus
}
#endif
