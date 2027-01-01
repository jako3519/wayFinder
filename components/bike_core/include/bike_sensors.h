#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BIKE_SENSOR_HR = 0,
    BIKE_SENSOR_CSC,
    BIKE_SENSOR_POWER,
    BIKE_SENSOR_COUNT
} bike_sensor_kind_t;

typedef struct {
    bool hr_present;
    bool csc_present;
    bool power_present;
    uint8_t heart_rate;
    uint16_t cadence_rpm;
    float wheel_kmh;
    uint16_t power_w;
    char hr_name[20];
    char csc_name[20];
    char power_name[20];
    bool scanning;
} bike_sensor_sample_t;

void bike_sensors_init(bike_sensor_sample_t *s);

/* Standard Bluetooth SIG parsers. Return true if a value was updated. */
bool bike_sensors_parse_hr(bike_sensor_sample_t *s, const uint8_t *data, uint8_t len);
bool bike_sensors_parse_csc(bike_sensor_sample_t *s, const uint8_t *data, uint8_t len,
                            uint16_t wheel_circ_mm, uint32_t now_ms);
bool bike_sensors_parse_power(bike_sensor_sample_t *s, const uint8_t *data, uint8_t len);

#ifdef __cplusplus
}
#endif
