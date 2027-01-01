#include "bike_power.h"

void bike_power_init(bike_power_t *p)
{
    p->backlight = 85;
    p->dim_backlight = 25;
    p->dim_after_ms = 20000;
    p->sleep_after_ms = 120000;
    p->last_activity_ms = 0;
    p->dimmed = false;
    p->sleeping = false;
}

void bike_power_activity(bike_power_t *p, uint32_t now_ms)
{
    p->last_activity_ms = now_ms;
    p->dimmed = false;
    p->sleeping = false;
}

void bike_power_tick(bike_power_t *p, uint32_t now_ms)
{
    uint32_t idle = now_ms - p->last_activity_ms;
    p->sleeping = idle >= p->sleep_after_ms;
    p->dimmed = !p->sleeping && idle >= p->dim_after_ms;
}

uint8_t bike_power_backlight(const bike_power_t *p)
{
    if (p->sleeping) {
        return 0;
    }
    if (p->dimmed) {
        return p->dim_backlight;
    }
    return p->backlight;
}
