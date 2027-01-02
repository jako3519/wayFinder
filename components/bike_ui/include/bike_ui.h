#pragma once

#include "bike_app.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void bike_ui_init(bike_app_t *app);
void bike_ui_refresh(bike_app_t *app);
void bike_ui_set_ride_menu(bool open);
void bike_ui_set_fields_page(bool open);
void bike_ui_show_scene(const char *scene);
void bike_ui_set_language(uint8_t lang, bool persist);
void bike_ui_set_demo_visible(bool visible);
bool bike_ui_spare(void);
uint32_t bike_ui_refresh_ms(void);

#ifdef __cplusplus
}
#endif
