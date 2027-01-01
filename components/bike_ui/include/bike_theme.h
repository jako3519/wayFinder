#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "bike_fonts.h"
#include "lvgl.h"

/*
 * Approved 240x320 Wayfinder tokens.
 * Source of truth: docs/design/html/styles.css and docs/design/png/tokens.png.
 */

#define BIKE_SCREEN_W 240
#define BIKE_SCREEN_H 320

#define BIKE_HEX_BG 0x07090D
#define BIKE_HEX_CARD 0x141A23
#define BIKE_HEX_CARD_TOP 0x161D28
#define BIKE_HEX_CARD_BOT 0x11161E
#define BIKE_HEX_BORDER 0x232C3A
#define BIKE_HEX_FG 0xFFFFFF
#define BIKE_HEX_MUTED 0xA3AEBF
#define BIKE_HEX_UNIT 0x8E9AAD
#define BIKE_HEX_HR 0xFF4D5E
#define BIKE_HEX_OK 0x34D27B
#define BIKE_HEX_ROUTE 0xFF2D95
#define BIKE_HEX_ARROW 0x3050E0
#define BIKE_HEX_ACCENT 0x4C7DFF
#define BIKE_HEX_BANNER 0x1E4FD8
#define BIKE_HEX_STATUS 0xD5DCE7
#define BIKE_HEX_CLOCK 0xFFFFFF
#define BIKE_HEX_MAP_BG 0x1A2230
#define BIKE_HEX_LABEL 0xF0F3F8
#define BIKE_HEX_LABEL_HALO 0x101620
#define BIKE_HEX_WATER_LABEL 0xA5D5F7
#define BIKE_HEX_SHEET 0x10151D
#define BIKE_HEX_REC 0xF02D58
#define BIKE_HEX_SINGLE 0xFF4DA6

#define BIKE_HEX_SAVE_BG 0x000000
#define BIKE_HEX_SAVE_MAP 0x080808
#define BIKE_HEX_SAVE_CARD 0x0D0D0D
#define BIKE_HEX_SAVE_BORDER 0x242424
#define BIKE_HEX_SAVE_FG 0xBDBDBD
#define BIKE_HEX_SAVE_MUTED 0x888888
#define BIKE_HEX_SAVE_UNIT 0x777777
#define BIKE_HEX_SAVE_ROUTE 0xB85D8C
#define BIKE_HEX_SAVE_STATUS 0x929292

#define COL_BG lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_BG : BIKE_HEX_BG)
#define COL_CARD lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_CARD : BIKE_HEX_CARD)
#define COL_FG lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_FG : BIKE_HEX_FG)
#define COL_MUTED lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_MUTED : BIKE_HEX_MUTED)
#define COL_HR lv_color_hex(bike_theme_saving() ? BIKE_HEX_SAVE_FG : BIKE_HEX_HR)
#define COL_OK lv_color_hex(bike_theme_saving() ? 0x888888 : BIKE_HEX_OK)
#define COL_ACCENT lv_color_hex(BIKE_HEX_ACCENT)
#define COL_REC lv_color_hex(BIKE_HEX_REC)

#define BIKE_FONT_LABEL (&font_ui_9)
#define BIKE_FONT_CLOCK (&font_ui_11)
#define BIKE_FONT_CAPTION (&font_ui_12)
#define BIKE_FONT_BODY (&font_ui_13)
#define BIKE_FONT_ROW (&font_ui_14)
#define BIKE_FONT_TITLE (&font_ui_17)
#define BIKE_FONT_STREET (&font_ui_14)
#define BIKE_FONT_TURN (&font_ui_28)
#define BIKE_FONT_TURN_SM (&font_ui_26)
#define BIKE_FONT_MAP_NUM (&font_num_28)
#define BIKE_FONT_PILL (&font_num_32)
#define BIKE_FONT_G6 (&font_num_34)
#define BIKE_FONT_G4 (&font_num_42)
#define BIKE_FONT_G2 (&font_num_84)
#define BIKE_FONT_G1 (&font_num_108)

#define BIKE_CARD_RADIUS 12
#define BIKE_CARD_RADIUS_LG 14
#define BIKE_ROW_RADIUS 10
#define BIKE_BANNER_RADIUS 14
#define BIKE_POPUP_RADIUS 16
#define BIKE_SHEET_RADIUS 20
#define BIKE_BTN_RADIUS 16
#define BIKE_EDGE 6
#define BIKE_GAP 6
#define BIKE_STATUS_H 22
#define BIKE_FLOAT_BTN 28
#define BIKE_MAP_STRIP_H 250
#define BIKE_TURN_POPUP_M 300.0
#define BIKE_TURN_ZOOM_M 120.0

#define BIKE_MAP_LAND_R 0x1A
#define BIKE_MAP_LAND_G 0x22
#define BIKE_MAP_LAND_B 0x30
#define BIKE_MAP_PARK_R 0x1C
#define BIKE_MAP_PARK_G 0x3A
#define BIKE_MAP_PARK_B 0x2E
#define BIKE_MAP_FOREST_R 0x1E
#define BIKE_MAP_FOREST_G 0x3D
#define BIKE_MAP_FOREST_B 0x30
#define BIKE_MAP_GRASS_R 0x1C
#define BIKE_MAP_GRASS_G 0x3A
#define BIKE_MAP_GRASS_B 0x2E
#define BIKE_MAP_WATER_R 0x14
#define BIKE_MAP_WATER_G 0x3A
#define BIKE_MAP_WATER_B 0x5C
#define BIKE_MAP_CASING_R 0x12
#define BIKE_MAP_CASING_G 0x18
#define BIKE_MAP_CASING_B 0x21
#define BIKE_ROAD_PRIMARY_R 0xE0
#define BIKE_ROAD_PRIMARY_G 0xB9
#define BIKE_ROAD_PRIMARY_B 0x5A
#define BIKE_ROAD_SECOND_R 0x6B
#define BIKE_ROAD_SECOND_G 0x7A
#define BIKE_ROAD_SECOND_B 0x91
#define BIKE_ROAD_MINOR_R 0x3B
#define BIKE_ROAD_MINOR_G 0x47
#define BIKE_ROAD_MINOR_B 0x59

#define BIKE_ROUTE_R 0xFF
#define BIKE_ROUTE_G 0x2D
#define BIKE_ROUTE_B 0x95
#define BIKE_ROUTE_CASE_R 0x3A
#define BIKE_ROUTE_CASE_G 0x0A
#define BIKE_ROUTE_CASE_B 0x24

#ifdef __cplusplus
extern "C" {
#endif

void bike_theme_set_saving(bool saving);
bool bike_theme_saving(void);

#ifdef __cplusplus
}
#endif
