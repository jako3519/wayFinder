#pragma once

#include <stdbool.h>

void bike_sim_configure(const char *gpx_path, const char *tiles_dir, const char *rides_dir,
                        double speed_factor, int tcp_port);
void bike_sim_poll_keys(void);
bool bike_sim_should_quit(void);
void bike_sim_request_quit(void);
void bike_sim_seek_seconds(double seconds);
