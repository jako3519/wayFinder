#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t backlight;
    uint8_t dim_backlight;
    uint32_t dim_after_ms;
    uint32_t sleep_after_ms;
    uint32_t last_activity_ms;
    bool dimmed;
    bool sleeping;
} bike_power_t;

void bike_power_init(bike_power_t *p);
void bike_power_activity(bike_power_t *p, uint32_t now_ms);
void bike_power_tick(bike_power_t *p, uint32_t now_ms);
uint8_t bike_power_backlight(const bike_power_t *p);

#ifdef __cplusplus
}
#endif
