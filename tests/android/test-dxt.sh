#!/usr/bin/env bash
# Exercise the actual engine DXT1/DXT3/DXT5 software decoder without a device.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
cd "$root"
sdl=${SDL2_INCLUDE_DIR:-platform/android/app/.deps/sdl2-src/SDL-release-2.32.10/include}
[ -f "$sdl/SDL.h" ] || { echo "SDL2 headers not found: $sdl" >&2; exit 1; }
dirs=(engine/sdk/inc engine/sdk/inc/physics engine/libs/stdlith engine/libs/rezmgr engine/libs/lith
      engine/libs/RandomGen/src engine/runtime/shared/src engine/runtime/kernel/src
      engine/runtime/kernel/mem/src engine/runtime/kernel/io/src engine/runtime/kernel/net/src
      engine/runtime/client/src engine/runtime/shared/src/sys/linux engine/runtime/kernel/src/sys/linux "$sdl")
flags=()
for dir in "${dirs[@]}"; do flags+=("-I$dir"); done
out=$(mktemp)
trap 'rm -f "$out"' EXIT
c++ -std=c++17 ${TEST_CXXFLAGS:-} -D_LINUX -D__LINUX -DNDEBUG "${flags[@]}" \
  tests/android/dxt.cpp engine/runtime/shared/src/pixelformat.cpp -o "$out"
"$out"
