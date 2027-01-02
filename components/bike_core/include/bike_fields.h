#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct bike_app bike_app_t;

#define BIKE_FIELD_SLOTS 6
#define BIKE_UI_CONFIG_BYTES 32

typedef enum {
    BIKE_FIELD_SPEED = 0,
    BIKE_FIELD_HR,
    BIKE_FIELD_POWER,
    BIKE_FIELD_CADENCE,
    BIKE_FIELD_DISTANCE,
    BIKE_FIELD_TIME,
    BIKE_FIELD_AVG_SPEED,
    BIKE_FIELD_ELEV,
    BIKE_FIELD_CLOCK,
    BIKE_FIELD_LAP_TIME,
    BIKE_FIELD_TURN_DIST,
    BIKE_FIELD_REMAINING,
    BIKE_FIELD_COUNT
} bike_field_id_t;

/* layout: 0 = Kort, 10 = Kort + fart, or 1/2/4/6 data fields. */
#define BIKE_LAYOUT_MAP 0
#define BIKE_LAYOUT_MAP_SPEED 10

typedef struct {
    uint8_t layout;
    uint8_t slot[BIKE_FIELD_SLOTS];
    uint8_t heading_up;
    uint8_t spare;
    uint8_t spare_auto_off;
    uint8_t road_names; /* 0 Alle, 1 Få, 2 Ingen */
    uint8_t power_preset; /* 0 Normal, 1 Spar, 2 Lang tur, 3 Brugerdefineret */
    uint8_t backlight_pct; /* 30, 45, 60, 100 */
    uint8_t auto_dim;
    uint8_t auto_dim_s;
    uint8_t static_map;
    uint8_t static_heading_deg; /* 30, 60, 90 */
    uint8_t no_anim;
    uint8_t low_cpu;
    uint8_t gps_save;
    uint8_t fields_1hz;
    uint8_t wifi_off;
    uint8_t language; /* 0 Danish, 1 English */
} bike_ui_config_t;

#define BIKE_ROAD_NAMES_ALL 0
#define BIKE_ROAD_NAMES_FEW 1
#define BIKE_ROAD_NAMES_NONE 2

static inline int bike_layout_slot_count(uint8_t layout)
{
    if (layout == BIKE_LAYOUT_MAP) {
        return 2;
    }
    if (layout == BIKE_LAYOUT_MAP_SPEED) {
        return 1;
    }
    if (layout == 1 || layout == 2 || layout == 4 || layout == 6) {
        return layout;
    }
    return 6;
}

static inline bool bike_layout_shows_map(uint8_t layout)
{
    return layout == BIKE_LAYOUT_MAP || layout == BIKE_LAYOUT_MAP_SPEED;
}

void bike_ui_config_defaults(bike_ui_config_t *cfg);
bool bike_ui_config_valid(const bike_ui_config_t *cfg);
void bike_ui_config_set_layout(bike_ui_config_t *cfg, uint8_t layout);
const char *bike_field_caption(uint8_t id);
void bike_field_format(uint8_t id, const bike_app_t *app, uint32_t now_ms, char *value, size_t value_n,
                       char *unit, size_t unit_n);

size_t bike_ui_config_pack(const bike_ui_config_t *cfg, uint8_t *out, size_t out_n);
bool bike_ui_config_unpack(bike_ui_config_t *cfg, const uint8_t *in, size_t in_n);

#ifdef __cplusplus
}
#endif
