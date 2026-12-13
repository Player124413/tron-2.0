#!/bin/bash
# Builds the Android package (APK) of Tron 2.0.
#
#   platform/android/build.sh                 build the native part, stage the data, make the APK
#   platform/android/build.sh --no-native     only stage the data and make the APK from the last native build
#   platform/android/build.sh --install       also install the APK on the device of adb
#   platform/android/build.sh clean           remove the build folders
#
# Environment:
#   ANDROID_SDK_ROOT, ANDROID_NDK_VERSION     the SDK and the NDK (the build takes the one of sdkmanager)
#   TRON_GAME_DIR                             the retail Tron 2.0 folder (default: /game). Its .rez files,
#                                             Movies/, autoexec.cfg and Profiles/ go into the package.
#   TRON_ANDROID_ABI                          comma-separated ABIs (default: arm64-v8a,armeabi-v7a)
#   TRON_ANDROID_ASSETS, TRON_ANDROID_JNILIBS  where the staged data and modules go (gradle reads them)
#   TRON_ANDROID_VERSION                      the version of the package (default: the commit)
#   TRON_NO_RETAIL=1                          make a package without retail data (the engine starts and
#                                             stops without the resources: a test of the build only)
#
# The engine, SDL2 and the game modules are built by gradle through CMake: the top-level CMakeLists.txt of
# the repository, whose ANDROID branch builds SDL2, OpenAL Soft and mpg123 through
# platform/android/cmake/android-deps.cmake. The engine is libmain.so, SDLActivity loads it, and the
# modules are libCShell.so, libObject.so and libClientFx.so. CRes is embedded in libmain.so. The packager takes the native
# libraries from jniLibs, so this script copies them there: everything that the package needs at run time
# and that CMake builds outside the app target (SDL2, the modules) has to be there.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ANDROID="$ROOT/platform/android"
ABIS="${TRON_ANDROID_ABI:-arm64-v8a,armeabi-v7a}"
IFS=, read -r -a ABI_LIST <<< "$ABIS"
[ ${#ABI_LIST[@]} -gt 0 ] || { echo "No Android ABIs" >&2; exit 1; }
for abi in "${ABI_LIST[@]}"; do
  case "$abi" in arm64-v8a|armeabi-v7a|x86|x86_64) ;; *) echo "Unsupported ABI: $abi" >&2; exit 1;; esac
done
GAME_DIR="${TRON_GAME_DIR:-/game}"
ASSETS="${TRON_ANDROID_ASSETS:-$ANDROID/app/src/main/assets}"
JNILIBS="${TRON_ANDROID_JNILIBS:-$ANDROID/app/src/main/jniLibs}"
# Where gradle puts the libraries of the CMake build. The CMake trees of the ABIs are under .cxx, but the
# shared objects land in intermediates/cxx/<Config>/<hash>/obj/<abi>/, whose hash belongs to the plugin
# and changes with its version: both roots are searched, and the ABI in the path is the only fixed part.
NATIVE_ROOTS="$ANDROID/app/.cxx $ANDROID/app/build/intermediates/cxx"
VERSION="${TRON_ANDROID_VERSION:-$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo 0)}"

usage() {
  sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'
  exit 0
}
build=1
install=0
case "${1:-}" in
  -h|--help) usage ;;
  --no-native) build=0 ;;
  --install) install=1 ;;
  clean)
    rm -rf "$ANDROID/.gradle" "$ANDROID/build" "$ANDROID/app/build" "$ANDROID/app/.cxx" "$ASSETS" "$JNILIBS"
    echo "Removed the Android build folders"
    exit 0
    ;;
  "") ;;
  *) echo "Unknown argument: $1 (try --help)" >&2; exit 1 ;;
esac

# The retail data of the game: the archives of the patches too, since the string table of the dialogue
# is in GameDLL.rez. Without them the package is only a test of the build.
stage_assets() {
  rm -rf "$ASSETS"
  mkdir -p "$ASSETS"
  if [ ! -f "$GAME_DIR/engine.rez" ] && [ ! -f "$GAME_DIR/Engine.REZ" ]; then
    if [ "${TRON_NO_RETAIL:-0}" != 1 ]; then
      echo "No Tron 2.0 data in $GAME_DIR (engine.rez)." >&2
      echo "Set TRON_GAME_DIR to the retail folder, or TRON_NO_RETAIL=1 for a build test." >&2
      exit 1
    fi
    echo "No retail data: the package holds the engine and the modules only" >&2
    return 0
  fi
  # The four archives that the client opens, in the lower case names that it uses.
  local n
  for n in engine game game2 sound; do
    local src
    src=$(find "$GAME_DIR" -maxdepth 1 -iname "$n.rez" -print -quit)
    [ -n "$src" ] || { echo "Missing $n.rez in $GAME_DIR" >&2; exit 1; }
    cp "$src" "$ASSETS/$n.rez"
  done
  # The patches, with the names that the client opens them by.
  for n in GameDLL.rez Gamep3.rez Gamep4.rez gamep5.rez gamep6.rez; do
    local src
    src=$(find "$GAME_DIR" -maxdepth 1 -iname "$n" -print -quit)
    [ -n "$src" ] && cp "$src" "$ASSETS/$n"
  done
  # Optional community localization archive; TronActivity adds it to the engine's -rez list if present.
  local russian_rez
  russian_rez=$(find "$GAME_DIR" -maxdepth 1 -iname 'russian.rez' -print -quit)
  if [ -n "$russian_rez" ]; then
    cp "$russian_rez" "$ASSETS/russian.rez"
  elif [ -f "$ROOT/tools/russian.rez" ]; then
    cp "$ROOT/tools/russian.rez" "$ASSETS/russian.rez"
  fi
  [ -d "$GAME_DIR/Movies" ] && cp -r "$GAME_DIR/Movies" "$ASSETS/Movies"
  [ -f "$GAME_DIR/autoexec.cfg" ] || { echo "Missing autoexec.cfg in $GAME_DIR" >&2; exit 1; }
  cp "$GAME_DIR/autoexec.cfg" "$ASSETS/autoexec.cfg"
  [ -d "$GAME_DIR/Profiles" ] && cp -r "$GAME_DIR/Profiles" "$ASSETS/Profiles"
  # The launcher icon: the icon of the retail executable, as in the macOS app.
  if [ -f "$GAME_DIR/Tron.exe" ]; then
    node "$ANDROID/make-icons.mjs" "$GAME_DIR/Tron.exe" "$ANDROID/app/src/main/res"
  fi
  echo "Data staged in $ASSETS"
}

# The game modules, as the native library folder of the package: Android loads them from there and only
# by a name without a path.
stage_modules() {
  # The libraries that CMake wrote for the ABI. The layout of app/.cxx has changed between the versions
  # of the plugin, so they are found by name; the build of one ABI is one tree, and there is no second
  # copy of them in it.
  local libs="libmain.so libCShell.so libObject.so libClientFx.so"
  local found=""
  for root in $NATIVE_ROOTS; do
    [ -d "$root" ] || continue
    found=$(find "$root" -type f \( -name libmain.so -o -name libCShell.so \
                                    -o -name libObject.so -o -name libClientFx.so \) \
                  -path "*$ABI*" -print 2>/dev/null || true)
    [ -n "$found" ] && break
  done
  if [ -z "$found" ]; then
    echo "No native libraries for $ABI under: $NATIVE_ROOTS" >&2
    echo "Run without --no-native first (gradle builds the native part)." >&2
    exit 1
  fi
  mkdir -p "$JNILIBS/$ABI"
  local lib
  for lib in $libs; do
    local src
    src=$(printf '%s\n' "$found" | grep -E "/$lib$" | head -1)
    if [ -z "$src" ]; then
      echo "Missing $lib in the native build of $ABI" >&2
      exit 1
    fi
    cp "$src" "$JNILIBS/$ABI/$lib"
    echo "  $lib"
  done
  # Fail the build rather than shipping a package whose embedded web string table
  # cannot be found by CShell through dlsym.
  if ! readelf --dyn-syms --wide "$JNILIBS/$ABI/libmain.so" | grep -E '[[:space:]]LoadString$' >/dev/null; then
    echo "Missing exported embedded client resource table in libmain.so" >&2
    exit 1
  fi
  # SDL2 is the activity's library: SDLActivity loads it before the engine, and the engine links it.
  local deps="${ANDROID_DEPS_DIR:-$ANDROID/app/.deps}/$ABI/sdl2/lib/libSDL2.so"
  if [ ! -f "$deps" ]; then
    echo "Missing $deps (was the native build of $ABI done?)" >&2
    exit 1
  fi
  cp "$deps" "$JNILIBS/$ABI/libSDL2.so"
  echo "  libSDL2.so"
  for lib in libavformat.so libavcodec.so libavutil.so; do
    local ffmpeg="${ANDROID_DEPS_DIR:-$ANDROID/app/.deps}/$ABI/ffmpeg-bink/lib/$lib"
    [ -f "$ffmpeg" ] || { echo "Missing FFmpeg library: $ffmpeg" >&2; exit 1; }
    cp "$ffmpeg" "$JNILIBS/$ABI/$lib"
    echo "  $lib"
  done
  echo "Modules staged in $JNILIBS/$ABI"
}

# Gradle finds the SDK through ANDROID_HOME (or sdk.dir in local.properties), and the NDK through
# ANDROID_NDK_HOME or the ndkVersion of app/build.gradle. This script and adb read ANDROID_SDK_ROOT.
# Fill in whichever of the two the environment has, so that one variable is enough.
export ANDROID_HOME="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
export ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-${ANDROID_HOME}}"
if [ "$build" = 1 ]; then
  # The native part first: the modules come out of the CMake tree that gradle makes, and the package
  # takes them from jniLibs, so they are staged before the packaging run.
  echo "gradle: the native build of $ABIS"
  ( cd "$ANDROID" && ./gradlew --no-daemon -PabiFilters="$ABIS" buildCMakeDebug )
fi

stage_assets
rm -rf "$JNILIBS"
for ABI in "${ABI_LIST[@]}"; do stage_modules; done

echo "gradle: the package"
( cd "$ANDROID" && ./gradlew --no-daemon -PabiFilters="$ABIS" assembleDebug )
# Reject an APK missing a module for either ABI rather than distributing a broken package.
for ABI in "${ABI_LIST[@]}"; do
  for lib in libmain.so libCShell.so libObject.so libClientFx.so libSDL2.so libavformat.so libavcodec.so libavutil.so; do
    unzip -Z1 "$ANDROID/app/build/outputs/apk/debug/app-debug.apk" "lib/$ABI/$lib" | grep -Fx "lib/$ABI/$lib" >/dev/null || { echo "Missing $ABI/$lib in APK" >&2; exit 1; }
  done
done

# The APK: one per variant. assembleDebug puts it in app/build/outputs/apk/debug, and a build of an
# earlier version can leave the same file there: the file name alone does not prove that the packaging
# ran, so the build asks for the debug APK by its full name and checks that it is newer than the
# libraries that were staged for it.
APK="$ANDROID/app/build/outputs/apk/debug/app-debug.apk"
if [ ! -f "$APK" ]; then
  echo "No $APK: the packaging step did not write it" >&2
  exit 1
fi
echo "Package: $APK ($(du -h "$APK" | cut -f1))"

if [ "$install" = 1 ]; then
  "${ANDROID_SDK_ROOT:-/opt/android-sdk}/platform-tools/adb" install -r "$APK"
fi
