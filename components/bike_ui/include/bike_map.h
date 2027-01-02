#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "bike_app.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

void bike_map_draw(lv_obj_t *canvas, int mw, int mh, bike_app_t *app, int zoom, bool heading_up);
/* Restore the frozen map and move only the rider arrow. Returns false if a full redraw is required. */
bool bike_map_draw_rider(lv_obj_t *canvas, int mw, int mh, bike_app_t *app, bool heading_up);
bool bike_map_static_needs_redraw(bike_app_t *app, bool heading_up, int heading_deg);
void bike_map_draw_junction(lv_obj_t *canvas, int mw, int mh, bike_app_t *app, bool heading_up);
void bike_map_invalidate(void);
uint32_t bike_map_last_draw_us(void);
bool bike_map_heading_settling(void);
float bike_map_mpp(void);
float bike_map_north_deg(bool heading_up, float course_deg);

#ifdef __cplusplus
}
#endif
