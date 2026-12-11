# find_package(SDL2) for the Android build. The engine, the renderer and every game module ask for
# SDL2; on Android there is no pkg-config and no installed SDL2, so this file answers from the build
# that platform/android/cmake/android-deps.cmake made for this ABI.
set(SDL2_FOUND TRUE)
set(SDL2_INCLUDE_DIRS "${ANDROID_SDL2_PREFIX}/include/SDL2")
set(SDL2_LIBRARIES "${ANDROID_SDL2_PREFIX}/lib/libSDL2.so")
set(SDL2_VERSION_STRING "2.32.10")
set(SDL2_SDL2_INCLUDE_DIR "${SDL2_INCLUDE_DIRS}")
set(SDL2_SDL2_LIBRARY "${SDL2_LIBRARIES}")
