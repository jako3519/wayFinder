#include "bike_sensors.h"

#include <string.h>

static uint16_t rd_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void bike_sensors_init(bike_sensor_sample_t *s)
{
    memset(s, 0, sizeof(*s));
}

bool bike_sensors_parse_hr(bike_sensor_sample_t *s, const uint8_t *data, uint8_t len)
{
    if (data == NULL || len < 2) {
        return false;
    }
    uint8_t flags = data[0];
    if (flags & 0x01) {
        if (len < 3) {
            return false;
        }
        s->heart_rate = (uint8_t)rd_u16(data + 1);
    } else {
        s->heart_rate = data[1];
    }
    s->hr_present = true;
    return true;
}

bool bike_sensors_parse_csc(bike_sensor_sample_t *s, const uint8_t *data, uint8_t len,
                            uint16_t wheel_circ_mm, uint32_t now_ms)
{
    static uint32_t prev_wheel_revs;
    static uint16_t prev_wheel_evt;
    static uint16_t prev_crank_revs;
    static uint16_t prev_crank_evt;
    static bool have_wheel;
    static bool have_crank;
    (void)now_ms;

    if (data == NULL || len < 1) {
        return false;
    }
    uint8_t flags = data[0];
    uint8_t off = 1;
    bool updated = false;

    if (flags & 0x01) {
        if (len < off + 6) {
            return false;
        }
        uint32_t revs = rd_u32(data + off);
        uint16_t evt = rd_u16(data + off + 4);
        off = (uint8_t)(off + 6);
        if (have_wheel) {
            uint32_t drev = revs - prev_wheel_revs;
            uint16_t dt = (uint16_t)(evt - prev_wheel_evt); /* 1/1024 s, wraps */
            if (dt > 0 && drev < 100) {
                double seconds = dt / 1024.0;
                double metres = (drev * (double)wheel_circ_mm) / 1000.0;
                s->wheel_kmh = (float)((metres / seconds) * 3.6);
            }
        }
        prev_wheel_revs = revs;
        prev_wheel_evt = evt;
        have_wheel = true;
        updated = true;
    }
    if (flags & 0x02) {
        if (len < off + 4) {
            return updated;
        }
        uint16_t revs = rd_u16(data + off);
        uint16_t evt = rd_u16(data + off + 2);
        if (have_crank) {
            uint16_t drev = (uint16_t)(revs - prev_crank_revs);
            uint16_t dt = (uint16_t)(evt - prev_crank_evt);
            if (dt > 0 && drev < 50) {
                double seconds = dt / 1024.0;
                s->cadence_rpm = (uint16_t)((drev / seconds) * 60.0 + 0.5);
            }
        }
        prev_crank_revs = revs;
        prev_crank_evt = evt;
        have_crank = true;
        updated = true;
    }
    if (updated) {
        s->csc_present = true;
    }
    return updated;
}

bool bike_sensors_parse_power(bike_sensor_sample_t *s, const uint8_t *data, uint8_t len)
{
    if (data == NULL || len < 4) {
        return false;
    }
    int16_t watts = (int16_t)rd_u16(data + 2);
    if (watts < 0) {
        watts = 0;
    }
    s->power_w = (uint16_t)watts;
    s->power_present = true;
    return true;
}
