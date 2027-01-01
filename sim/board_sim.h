#pragma once

#include <stdbool.h>

#include "bike_app.h"

void bike_sim_configure(const char *gpx_path, const char *tiles_dir, const char *rides_dir,
                        double speed_factor, int tcp_port);
void bike_sim_set_autoplay(bool autoplay);
void bike_sim_poll_keys(void);
bool bike_sim_should_quit(void);
void bike_sim_request_quit(void);
void bike_sim_seek_seconds(double seconds);
bool bike_sim_demo_playing(void);
void bike_sim_demo_toggle(bike_app_t *app);
bool bike_sim_cpu_save(void);
bool bike_sim_wifi_off(void);
uint16_t bike_sim_gps_interval_ms(void);
