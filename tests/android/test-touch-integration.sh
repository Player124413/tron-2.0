#!/usr/bin/env bash
# Use the actual Android event translator with a fake SDL queue and window.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
cd "$root"
sdl=${SDL2_INCLUDE_DIR:-platform/android/app/.deps/sdl2-src/SDL-release-2.32.10/include}
[ -f "$sdl/SDL.h" ] || { echo "SDL2 headers not found: $sdl" >&2; exit 1; }
out=$(mktemp)
trap 'rm -f "$out"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -I"$sdl" -Itests/android/stubs -I. \
  tests/android/touch_integration.cpp platform/android/engine/android_touch.cpp -o "$out"
"$out"
