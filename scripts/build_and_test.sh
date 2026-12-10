#!/usr/bin/env bash
# Build + run all tests + regenerate example images. Uses CMake if present, otherwise
# compiles directly with c++ (so a bare Xcode Command Line Tools install is enough).
# FOV_NO_CMAKE=1 forces the direct-compile path.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=build
CXX_FLAGS=(-std=c++17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion -Isrc)
mkdir -p "$OUT"
if [ -z "${FOV_NO_CMAKE:-}" ] && command -v cmake >/dev/null; then
  echo "== CMake build"
  cmake -S . -B "$OUT" -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build "$OUT" -j
  (cd "$OUT" && ctest --output-on-failure)
  VIZ="$OUT/foveation_viz"
else
  echo "== cmake not found: direct compile"
  CORE=(src/core/*.cpp src/viz/*.cpp)
  c++ "${CXX_FLAGS[@]}" tools/foveation_viz.cpp "${CORE[@]}" -o "$OUT/foveation_viz"
  rc=0
  for t in FoveationMapTests RateSelectionTests MapImageTests; do
    c++ "${CXX_FLAGS[@]}" -Itests tests/$t.cpp "${CORE[@]}" -o "$OUT/$t"
    "$OUT/$t" || rc=1
  done
  [ $rc = 0 ] || { echo "TESTS FAILED"; exit 1; }
  VIZ="$OUT/foveation_viz"
fi
echo "== Example visualisation"
"$VIZ" --out docs/images/01_default_1080p.png --ascii 100
