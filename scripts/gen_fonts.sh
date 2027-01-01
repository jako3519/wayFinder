#!/usr/bin/env bash
# Regenerate Inter fonts with Danish letters for the 240x320 UI.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/components/bike_ui/fonts"
RANGE='0x20-0x7E,0xA9,0xC0-0xFF'
FONT_DIR="${FONT_DIR:-/usr/share/fonts/truetype/macos}"
mkdir -p "$OUT"
gen() {
  npx --yes lv_font_conv --bpp 4 --size "$1" --font "$FONT_DIR/$2" -r "$RANGE" \
    --format lvgl --lv-include lvgl.h --lv-font-name "$3" --no-compress -o "$OUT/$3.c"
}
gen 12 Inter-Medium.ttf font_ui_12
gen 14 Inter-Medium.ttf font_ui_14
gen 16 Inter-SemiBold.ttf font_ui_16
gen 18 Inter-SemiBold.ttf font_ui_18
gen 22 Inter-SemiBold.ttf font_ui_22
# Numeric fonts stay digit-only. Medium weight keeps the large ride numbers readable.
npx --yes lv_font_conv --bpp 4 --size 28 --font "$FONT_DIR/Inter-Medium.ttf" --symbols 0123456789.:- --format lvgl --lv-include lvgl.h --lv-font-name font_num_28 --no-compress -o "$OUT/font_num_28.c"
npx --yes lv_font_conv --bpp 4 --size 42 --font "$FONT_DIR/Inter-Medium.ttf" --symbols 0123456789.:- --format lvgl --lv-include lvgl.h --lv-font-name font_num_42 --no-compress -o "$OUT/font_num_42.c"
npx --yes lv_font_conv --bpp 4 --size 56 --font "$FONT_DIR/Inter-Medium.ttf" --symbols 0123456789.:- --format lvgl --lv-include lvgl.h --lv-font-name font_num_56 --no-compress -o "$OUT/font_num_56.c"
npx --yes lv_font_conv --bpp 4 --size 64 --font "$FONT_DIR/Inter-Medium.ttf" --symbols 0123456789.:- --format lvgl --lv-include lvgl.h --lv-font-name font_num_64 --no-compress -o "$OUT/font_num_64.c"
