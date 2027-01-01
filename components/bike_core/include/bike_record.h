#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "bike_gps.h"
#include "bike_sensors.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BIKE_REC_IDLE = 0,
    BIKE_REC_RECORDING,
    BIKE_REC_PAUSED,
} bike_rec_state_t;

typedef struct {
    bike_rec_state_t state;
    uint32_t points;
    uint32_t laps;
    uint32_t started_unix;
    char path[64];
} bike_record_t;

void bike_record_init(bike_record_t *rec);
bool bike_record_start(bike_record_t *rec, uint32_t unix_s);
void bike_record_pause(bike_record_t *rec);
void bike_record_resume(bike_record_t *rec);
bool bike_record_lap(bike_record_t *rec);
bool bike_record_stop(bike_record_t *rec);
void bike_record_point(bike_record_t *rec, const bike_gps_fix_t *fix, const bike_sensor_sample_t *sens,
                       int year, int month, int day);

#ifdef __cplusplus
}
#endif
