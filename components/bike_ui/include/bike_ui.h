#pragma once

#include "bike_app.h"

#ifdef __cplusplus
extern "C" {
#endif

void bike_ui_init(bike_app_t *app);
void bike_ui_refresh(bike_app_t *app);
void bike_ui_set_ride_menu(bool open);
void bike_ui_set_fields_page(bool open);

#ifdef __cplusplus
}
#endif
