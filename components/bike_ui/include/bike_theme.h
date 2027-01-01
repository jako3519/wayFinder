#pragma once

#include "bike_fonts.h"
#include "lvgl.h"

/*
 * Current 240x320 look. Change these tokens after the Figma design is approved;
 * bike_ui.c and bike_map.c read colors, type, and layout from here.
 */

#define BIKE_SCREEN_W 240
#define BIKE_SCREEN_H 320

#define BIKE_HEX_BG 0x07090D
#define BIKE_HEX_BG2 0x10151C
#define BIKE_HEX_CARD 0x161C26
#define BIKE_HEX_CARD2 0x1C2430
#define BIKE_HEX_FG 0xF5F7FA
#define BIKE_HEX_MUTED 0x8B95A3
#define BIKE_HEX_OK 0x7DDC97
#define BIKE_HEX_BAD 0xFF6B6B
#define BIKE_HEX_HR 0xFF8B8E
#define BIKE_HEX_ACCENT 0x8FCBFF
#define BIKE_HEX_REC 0xFF4D57
#define BIKE_HEX_GHOST 0x6E7886
#define BIKE_HEX_WIFI 0x9BB0C2
#define BIKE_HEX_BANNER 0x16344C
#define BIKE_HEX_BANNER_STREET 0xD5E8F5
#define BIKE_HEX_MENU 0x141A24
#define BIKE_HEX_MAP_BG 0x1C2C3C
#define BIKE_HEX_LABEL 0xF4F7FB
#define BIKE_HEX_LABEL_HALO 0x101820

#define COL_BG lv_color_hex(BIKE_HEX_BG)
#define COL_BG2 lv_color_hex(BIKE_HEX_BG2)
#define COL_CARD lv_color_hex(BIKE_HEX_CARD)
#define COL_CARD2 lv_color_hex(BIKE_HEX_CARD2)
#define COL_FG lv_color_hex(BIKE_HEX_FG)
#define COL_MUTED lv_color_hex(BIKE_HEX_MUTED)
#define COL_OK lv_color_hex(BIKE_HEX_OK)
#define COL_BAD lv_color_hex(BIKE_HEX_BAD)
#define COL_HR lv_color_hex(BIKE_HEX_HR)
#define COL_ACCENT lv_color_hex(BIKE_HEX_ACCENT)
#define COL_REC lv_color_hex(BIKE_HEX_REC)
#define COL_GHOST lv_color_hex(BIKE_HEX_GHOST)

#define BIKE_FONT_CAPTION (&font_ui_12)
#define BIKE_FONT_BODY (&font_ui_14)
#define BIKE_FONT_TITLE (&font_ui_16)
#define BIKE_FONT_BANNER (&font_ui_18)
#define BIKE_FONT_TIME (&font_ui_22)
#define BIKE_FONT_NUM (&font_num_28)
#define BIKE_FONT_NUM_LG (&font_num_42)
#define BIKE_FONT_NUM_XL (&font_num_56)

#define BIKE_MAP_RIDE_W 224
#define BIKE_MAP_NAV_W 224
#define BIKE_MAP_NAV_H 214
#define BIKE_STATUS_H 24
#define BIKE_GPS_PX 16
#define BIKE_BANNER_ICON 30
#define BIKE_BANNER_H 54
#define BIKE_BANNER_W 216
#define BIKE_MAP_RADIUS 18
#define BIKE_CARD_RADIUS 14
#define BIKE_BANNER_RADIUS 18
#define BIKE_BTN_RADIUS 16
#define BIKE_MENU_RADIUS 22

#define BIKE_MAP_LAND_R 28
#define BIKE_MAP_LAND_G 42
#define BIKE_MAP_LAND_B 58
#define BIKE_MAP_GRASS_R 32
#define BIKE_MAP_GRASS_G 86
#define BIKE_MAP_GRASS_B 52
#define BIKE_MAP_FOREST_R 24
#define BIKE_MAP_FOREST_G 72
#define BIKE_MAP_FOREST_B 44
#define BIKE_MAP_PARK_R 36
#define BIKE_MAP_PARK_G 98
#define BIKE_MAP_PARK_B 58
#define BIKE_MAP_WATER_R 32
#define BIKE_MAP_WATER_G 108
#define BIKE_MAP_WATER_B 168
#define BIKE_MAP_CASING_R 10
#define BIKE_MAP_CASING_G 16
#define BIKE_MAP_CASING_B 26
#define BIKE_ROAD6_R 232
#define BIKE_ROAD6_G 238
#define BIKE_ROAD6_B 244
#define BIKE_ROAD5_R 198
#define BIKE_ROAD5_G 212
#define BIKE_ROAD5_B 226
#define BIKE_ROAD4_R 156
#define BIKE_ROAD4_G 176
#define BIKE_ROAD4_B 196
#define BIKE_ROAD3_R 112
#define BIKE_ROAD3_G 132
#define BIKE_ROAD3_B 154
#define BIKE_ROAD2_R 62
#define BIKE_ROAD2_G 128
#define BIKE_ROAD2_B 92
#define BIKE_ROAD1_R 84
#define BIKE_ROAD1_G 102
#define BIKE_ROAD1_B 122

#define BIKE_ROUTE_R 168
#define BIKE_ROUTE_G 224
#define BIKE_ROUTE_B 255
#define BIKE_ROUTE_EDGE_R 244
#define BIKE_ROUTE_EDGE_G 250
#define BIKE_ROUTE_EDGE_B 255
#define BIKE_ROUTE_GLOW_R 48
#define BIKE_ROUTE_GLOW_G 128
#define BIKE_ROUTE_GLOW_B 188

#define BIKE_RIDER_R 245
#define BIKE_RIDER_G 196
#define BIKE_RIDER_B 66
#define BIKE_RIDER_OUTLINE_R 255
#define BIKE_RIDER_OUTLINE_G 255
#define BIKE_RIDER_OUTLINE_B 255

#define BIKE_COMPASS_BG_R 10
#define BIKE_COMPASS_BG_G 16
#define BIKE_COMPASS_BG_B 28
#define BIKE_COMPASS_NEEDLE_R 244
#define BIKE_COMPASS_NEEDLE_G 247
#define BIKE_COMPASS_NEEDLE_B 251
#define BIKE_COMPASS_NORTH_R 232
#define BIKE_COMPASS_NORTH_G 92
#define BIKE_COMPASS_NORTH_B 92
