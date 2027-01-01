#pragma once

#include "bike_app.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

void bike_map_draw(lv_obj_t *canvas, int mw, int mh, bike_app_t *app, int zoom, bool heading_up);
void bike_map_invalidate(void);

#ifdef __cplusplus
}
#endif
