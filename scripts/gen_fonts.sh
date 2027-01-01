#!/usr/bin/env bash
# Regenerate Inter fonts with Danish letters for the 240x320 UI.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/components/bike_ui/fonts"
RANGE='0x20-0x7E,0xC6,0xD8,0xC5,0xE6,0xF8,0xE5,0xC4,0xD6,0xE4,0xF6'
FONT_DIR="${FONT_DIR:-/usr/share/fonts/truetype/macos}"
mkdir -p "$OUT"
gen() {
  npx --yes lv_font_conv --bpp 4 --size "$1" --font "$FONT_DIR/$2" -r "$RANGE" \
    --format lvgl --lv-include lvgl.h --lv-font-name "$3" --no-compress -o "$OUT/$3.c"
}
gen 12 Inter-Medium.ttf font_ui_12
gen 14 Inter-Medium.ttf font_ui_14
gen 16 Inter-SemiBold.ttf font_ui_16
gen 22 Inter-SemiBold.ttf font_ui_22
gen 28 Inter-Bold.ttf font_num_28
gen 56 Inter-Bold.ttf font_num_56
gen 64 Inter-Bold.ttf font_num_64
