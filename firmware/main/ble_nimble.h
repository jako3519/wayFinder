#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bike_sensors.h"

void ble_nimble_init(void);
void ble_nimble_set_awake(bool awake);
bool ble_nimble_is_awake(void);
bool ble_nimble_poll_rx(uint8_t *buf, size_t buf_len, size_t *got);
bool ble_nimble_send(const uint8_t *data, size_t len);
void ble_nimble_sensors_scan(bool start);
void ble_nimble_sensors_poll(bike_sensor_sample_t *out);
void ble_nimble_set_power_save(bool enable);
