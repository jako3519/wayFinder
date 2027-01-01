#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct bike_app bike_app_t;

#define BIKE_FIELD_SLOTS 6
#define BIKE_UI_CONFIG_BYTES 16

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

typedef struct {
    uint8_t layout; /* 2, 4 or 6 visible slots */
    uint8_t slot[BIKE_FIELD_SLOTS];
    uint8_t heading_up;
} bike_ui_config_t;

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
