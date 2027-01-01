#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc 2>/dev/null || echo 4)"
./build/bike_tests data/aarhus.gpx
echo "Simulator: ./build/bike_sim --gpx data/aarhus.gpx --tiles tiles"
