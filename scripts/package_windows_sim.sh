#!/usr/bin/env bash
# Build a ready-to-run Windows simulator folder. Run from the repo root in MSYS2 MinGW64.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build-win"
OUT="$ROOT/dist/wayfinder-simulator-windows"
EXE="$BUILD/bike_sim.exe"

cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" -j

test -f "$EXE"

rm -rf "$OUT"
mkdir -p "$OUT/data" "$OUT/rides"
cp "$EXE" "$OUT/bike_sim.exe"
cp "$ROOT/packaging/windows/start-simulator.bat" "$OUT/start-simulator.bat"
cp "$ROOT/data/aarhus.gpx" "$OUT/data/aarhus.gpx"
cp "$ROOT/data/roads.txt" "$OUT/data/roads.txt"
cp "$ROOT/data/aarhus.vmap" "$OUT/data/aarhus.vmap"
cp -R "$ROOT/tiles" "$OUT/tiles"

# SDL2 stays a DLL. The MinGW runtime is linked statically.
SDL_DLL="$(dirname "$(command -v gcc)")/SDL2.dll"
if [ ! -f "$SDL_DLL" ]; then
  SDL_DLL="/mingw64/bin/SDL2.dll"
fi
test -f "$SDL_DLL"
cp "$SDL_DLL" "$OUT/SDL2.dll"

# MSYS2's SDL2.dll is sdl2-compat and loads SDL3.dll at runtime.
SDL3_DLL="$(dirname "$SDL_DLL")/SDL3.dll"
if [ ! -f "$SDL3_DLL" ]; then
  SDL3_DLL="/mingw64/bin/SDL3.dll"
fi
test -f "$SDL3_DLL"
cp "$SDL3_DLL" "$OUT/SDL3.dll"

echo "Runtime DLLs required by bike_sim.exe:"
objdump -p "$OUT/bike_sim.exe" | awk '/DLL Name:/ { print $3 }'
if objdump -p "$OUT/bike_sim.exe" | grep -Eiq 'libgcc_s|libstdc\+\+'; then
  echo "bike_sim.exe still depends on a MinGW runtime DLL" >&2
  exit 1
fi
# Prefer a static winpthread link. If the exe still imports the DLL, ship it beside SDL2.dll.
if objdump -p "$OUT/bike_sim.exe" | grep -Eiq 'libwinpthread'; then
  PTHREAD_DLL="$(dirname "$(command -v gcc)")/libwinpthread-1.dll"
  if [ ! -f "$PTHREAD_DLL" ]; then
    PTHREAD_DLL="/mingw64/bin/libwinpthread-1.dll"
  fi
  test -f "$PTHREAD_DLL"
  cp "$PTHREAD_DLL" "$OUT/libwinpthread-1.dll"
  echo "Bundled libwinpthread-1.dll"
fi

# Smoke-test the packaged layout without a desktop window.
(
  cd "$OUT"
  ./bike_sim.exe --headless --gpx data/aarhus.gpx --speed 12 --tiles tiles --rides rides --frames 40
)
test -f "$OUT/bike_sim.exe"
test -f "$OUT/SDL2.dll"
test -f "$OUT/SDL3.dll"
test -f "$OUT/start-simulator.bat"
test -f "$OUT/data/aarhus.gpx"
test -f "$OUT/data/aarhus.vmap"
test -f "$OUT/data/roads.txt"
test -d "$OUT/tiles"
if objdump -p "$OUT/bike_sim.exe" | grep -Eiq 'libwinpthread'; then
  test -f "$OUT/libwinpthread-1.dll"
fi

rm -f "$ROOT/dist/wayfinder-simulator-windows.zip"
(
  cd "$ROOT/dist"
  zip -qr wayfinder-simulator-windows.zip wayfinder-simulator-windows
)
echo "Wrote $ROOT/dist/wayfinder-simulator-windows.zip"
