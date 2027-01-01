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
cp "$ROOT/packaging/windows/bike_sim.exe.manifest" "$OUT/bike_sim.exe.manifest"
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
# The MSYS2 SDL3.dll imports libiconv-2.dll, which is not a Windows system DLL.
# Bundle the official SDL3 build instead.
SDL3_URL="https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22-win32-x64.zip"
SDL3_TMP="$(mktemp -d)"
curl -fsSL -o "$SDL3_TMP/SDL3.zip" "$SDL3_URL"
unzip -p "$SDL3_TMP/SDL3.zip" SDL3.dll > "$OUT/SDL3.dll"
test -s "$OUT/SDL3.dll"
rm -rf "$SDL3_TMP"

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
test -f "$OUT/bike_sim.exe.manifest"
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

bundled_dll() {
  local want="$1"
  local found
  found="$(find "$OUT" -maxdepth 1 -type f -iname "$want" -print -quit)"
  if [ -n "$found" ]; then
    printf '%s\n' "$found"
    return 0
  fi
  return 1
}

is_system_dll() {
  local name="$1"
  local lower
  lower="$(printf '%s' "$name" | tr '[:upper:]' '[:lower:]')"
  case "$lower" in
    api-ms-win-*|ext-ms-win-*) return 0 ;;
  esac
  local dir
  for dir in /c/Windows/System32 /c/Windows/SysWOW64; do
    if [ -f "$dir/$name" ]; then
      return 0
    fi
    if find "$dir" -maxdepth 1 -type f -iname "$name" -print -quit | grep -q .; then
      return 0
    fi
  done
  return 1
}

echo "Checking bundled DLL dependencies:"
missing=0
while IFS= read -r binary; do
  echo "  $binary"
  while IFS= read -r dep; do
    [ -n "$dep" ] || continue
    if bundled_dll "$dep" >/dev/null; then
      echo "    $dep (bundled)"
    elif is_system_dll "$dep"; then
      echo "    $dep (system)"
    else
      echo "    $dep MISSING" >&2
      missing=1
    fi
  done < <(objdump -p "$binary" | awk '/DLL Name:/ { print $3 }')
done < <(find "$OUT" -maxdepth 1 -type f \( -iname '*.exe' -o -iname '*.dll' \) | sort)

if [ "$missing" -ne 0 ]; then
  echo "A bundled binary depends on a DLL that is neither in the package nor a Windows system DLL" >&2
  exit 1
fi

rm -f "$ROOT/dist/wayfinder-simulator-windows.zip"
(
  cd "$ROOT/dist"
  zip -qr wayfinder-simulator-windows.zip wayfinder-simulator-windows
)
echo "Wrote $ROOT/dist/wayfinder-simulator-windows.zip"
