# Pinned third-party files for the Android build, and the libraries built from them.
#
# The NDK toolchain file sets ANDROID_ABI and the compiler; this file adds what the engine expects:
#
#  - Direct3D 9 headers from dxvk-native native-1.9.2b (zlib licence). Android uses the headers only:
#    the D3D9 device is the in-tree GL ES 3 shim of platform/gles, on the EGL context of the SDL window.
#  - SDL2 2.32.10 (zlib licence), built from source for the ABI, as a shared library. SDLActivity.java
#    of the Java side loads it.
#  - OpenAL Soft 1.24.1 (LGPL 2.1 or later) and mpg123 1.33.7 (LGPL 2.1 or later): the audio backend
#    and the music player of the engine, statically linked into libmain.so.
#
# Everything lands in ${ANDROID_DEPS_DIR} (default: the build tree), per ABI, and is built once:
# the stamp file of each library holds its version and the ABI.
#
# This file is included before any target is defined, and it is the only place that knows the
# download URLs and the build options of the libraries.

set(ANDROID_DEPS_DIR "${CMAKE_BINARY_DIR}/_deps" CACHE PATH "Download and build folder for the Android dependencies")

if(NOT ANDROID_ABI)
  message(FATAL_ERROR "ANDROID_ABI is not set: configure with the NDK toolchain file (-DCMAKE_TOOLCHAIN_FILE=${ANDROID_NDK}/build/cmake/android.toolchain.cmake)")
endif()

function(lt_android_fetch url file sha256)
  if(NOT EXISTS "${file}")
    message(STATUS "Downloading ${url}")
    file(DOWNLOAD "${url}" "${file}.part" EXPECTED_HASH SHA256=${sha256} STATUS st TLS_VERIFY ON)
    list(GET st 0 code)
    if(NOT code EQUAL 0)
      file(REMOVE "${file}.part")
      message(FATAL_ERROR "Download failed: ${url}: ${st}")
    endif()
    file(RENAME "${file}.part" "${file}")
  endif()
endfunction()

# Runs a build in a sub folder with the NDK toolchain of this configure, and logs it to a file.
# The Android toolchain needs the same arguments for a nested build as for the main one.
# A compiler launcher of the outer build (ccache, in CI) reaches the nested projects as a variable of
# the environment, and an environment variable beats a -D of the same name: it has to be unset, not
# overridden. It is also meaningless there, because the nested project compiles with the NDK's clang.
# -E env --unset needs CMake 3.17; gradle installs the 3.22 of app/build.gradle.
if(CMAKE_VERSION VERSION_LESS 3.17)
  message(FATAL_ERROR "The Android build needs CMake 3.17 or later for 'cmake -E env --unset' (the version that app/build.gradle asks for is 3.22.1)")
endif()
set(_lt_no_launcher "${CMAKE_COMMAND}" -E env
  "--unset=CMAKE_C_COMPILER_LAUNCHER" "--unset=CMAKE_CXX_COMPILER_LAUNCHER")

# execute_process has no append: OUTPUT_APPEND and ERROR_APPEND are not arguments of it, and a second
# OUTPUT_FILE truncates the log of the configure. The text goes to a variable instead, and a file(APPEND)
# puts it at the end of the log of the library, which is what a person reads when the build fails.
# The result of the command is saved separately, so a caller keeps the exit code and the text.
function(lt_android_run log_file out_var result_var)
  execute_process(COMMAND ${ARGN}
    RESULT_VARIABLE _r OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
  file(APPEND "${log_file}" "${_out}${_err}")
  set(${out_var} "${_out}${_err}" PARENT_SCOPE)
  set(${result_var} "${_r}" PARENT_SCOPE)
endfunction()

function(lt_android_build name source_dir build_dir log_file)
  file(MAKE_DIRECTORY "${build_dir}")
  file(WRITE "${log_file}" "")
  lt_android_run("${log_file}" _out _r
    ${_lt_no_launcher} "${CMAKE_COMMAND}"
      -S "${source_dir}" -B "${build_dir}"
      "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
      "-DANDROID_ABI=${ANDROID_ABI}"
      "-DANDROID_PLATFORM=${ANDROID_PLATFORM}"
      "-DCMAKE_BUILD_TYPE=Release"
      ${ARGN})
  if(NOT _r EQUAL 0)
    message(FATAL_ERROR "Configure of ${name} failed, see ${log_file}")
  endif()
  lt_android_run("${log_file}" _out _r
    ${_lt_no_launcher} "${CMAKE_COMMAND}" --build "${build_dir}" --parallel)
  if(NOT _r EQUAL 0)
    message(FATAL_ERROR "Build of ${name} failed, see ${log_file}")
  endif()
endfunction()

set(_abi_dir "${ANDROID_DEPS_DIR}/${ANDROID_ABI}")
file(MAKE_DIRECTORY "${_abi_dir}")

# dxvk-native headers: the D3D9 types and the Direct3D 9 interface, shared by the renderer and the client.
set(_dxvk_version "native-1.9.2b")
set(_dxvk_tgz "${ANDROID_DEPS_DIR}/dxvk-native-1.9.2b.tar.gz")
lt_android_fetch("https://github.com/Joshua-Ashton/dxvk-native/archive/refs/tags/${_dxvk_version}.tar.gz"
  "${_dxvk_tgz}" cc8779310632793f8ef3e9111584bcf3260d82f447ebed83dee91acf5af7ae71)
set(_dxvk_dir "${ANDROID_DEPS_DIR}/dxvk-native")
if(NOT EXISTS "${_dxvk_dir}/include/native/directx/d3d9.h")
  file(ARCHIVE_EXTRACT INPUT "${_dxvk_tgz}" DESTINATION "${ANDROID_DEPS_DIR}/dxvk-extract"
    PATTERNS "dxvk-native-${_dxvk_version}/include/native")
  file(RENAME "${ANDROID_DEPS_DIR}/dxvk-extract/dxvk-native-${_dxvk_version}" "${_dxvk_dir}")
  file(REMOVE_RECURSE "${ANDROID_DEPS_DIR}/dxvk-extract")
endif()
set(DXVK_INCLUDE_DIRS
  "${_dxvk_dir}/include/native/directx"
  "${_dxvk_dir}/include/native/windows"
  "${_dxvk_dir}/include/native/wsi"
  "${_dxvk_dir}/include/native")
set(D3D9_HEADER "${_dxvk_dir}/include/native/directx/d3d9.h")

# SDL2, as a shared library. The Java side loads libSDL2.so, and SDLActivity needs the shared one:
# it loads libmain.so and calls the SDL_main() in it.
set(_sdl2_version "2.32.10")
set(_sdl2_prefix "${_abi_dir}/sdl2")
set(_sdl2_stamp "${_sdl2_prefix}/.stamp")
if(NOT EXISTS "${_sdl2_stamp}")
  set(_sdl2_tgz "${ANDROID_DEPS_DIR}/SDL2-${_sdl2_version}.tar.gz")
  lt_android_fetch("https://github.com/libsdl-org/SDL/archive/refs/tags/release-${_sdl2_version}.tar.gz"
    "${_sdl2_tgz}" 03f9d7c191a837525c9cda6406af2f2e48be02b5e7eb03d949cc9f1e9ca41c8b)
  file(ARCHIVE_EXTRACT INPUT "${_sdl2_tgz}" DESTINATION "${ANDROID_DEPS_DIR}/sdl2-src"
    PATTERNS "SDL-release-${_sdl2_version}/*")
  # The audio and the joystick of SDL stay on: the OpenAL backend reads the audio device itself, but
  # SDL's timer, event and video subsystems run the app, and the gamepad path of the engine is SDL's.
  # SDL_HIDAPI stays on as well, and not for the controllers: SDLActivity creates a HIDDeviceManager in
  # its onCreate and that class calls five native methods that src/hidapi/android/hid.cpp defines. With
  # SDL_HIDAPI=OFF the file is not compiled, the class throws UnsatisfiedLinkError before the engine
  # runs, and the app closes on the launcher screen.
  lt_android_build(SDL2 "${ANDROID_DEPS_DIR}/sdl2-src/SDL-release-${_sdl2_version}"
    "${_abi_dir}/sdl2-build" "${ANDROID_DEPS_DIR}/sdl2-${ANDROID_ABI}.log"
    "-DCMAKE_INSTALL_PREFIX=${_sdl2_prefix}"
    "-DSDL_SHARED=ON" "-DSDL_STATIC=OFF" "-DSDL_TEST=OFF"
    "-DSDL_LIBUDEV=OFF" "-DSDL_WAYLAND=OFF" "-DSDL_KMSDRM=OFF")
  lt_android_run("${ANDROID_DEPS_DIR}/sdl2-${ANDROID_ABI}.log" _out _r
    "${CMAKE_COMMAND}" --install "${_abi_dir}/sdl2-build" --prefix "${_sdl2_prefix}")
  if(NOT _r EQUAL 0)
    message(FATAL_ERROR "Install of SDL2 failed, see ${ANDROID_DEPS_DIR}/sdl2-${ANDROID_ABI}.log")
  endif()
  file(WRITE "${_sdl2_stamp}" "${_sdl2_version} ${ANDROID_ABI}\n")
endif()
# The 12 find_package(SDL2) sites of the tree ask for the config file of platform/android/cmake/sdl2,
# which answers from this prefix. The prefix is also a normal variable of the engine, which includes
# this file before the targets that use SDL2.
set(ANDROID_SDL2_PREFIX "${_sdl2_prefix}" CACHE PATH "The SDL2 build of this ABI")
set(SDL2_INCLUDE_DIRS "${_sdl2_prefix}/include/SDL2")
set(SDL2_LIBRARIES "${_sdl2_prefix}/lib/libSDL2.so")
# find_package reads the cache, and every sub directory asks again: FORCE keeps the shim in place.
set(SDL2_DIR "${CMAKE_SOURCE_DIR}/platform/android/cmake/sdl2" CACHE PATH "The SDL2 of the Android build" FORCE)

# OpenAL Soft, static, through CMake's FindOpenAL variables (OPENAL_INCLUDEDIR, OPENAL_LINK_LIBRARIES).
# 1.24.1 and not 1.25.x: 1.25 links the fmt object library of the static build through
# $<BUILD_LOCAL_INTERFACE:alsoft::fmt>, a generator expression of CMake 3.26, and gradle gives this tree
# CMake 3.22.1. On 3.22 the configure of that version dies with "did not evaluate to a known generator
# expression" before it builds anything (kcat/openal-soft#1088). 1.24.1 wants 3.13 and C++17 and builds
# clean with the same flags; moving it up again means moving the CMake of the Android SDK up as well.
set(_openal_version "1.24.1")
set(_openal_prefix "${_abi_dir}/openal")
set(_openal_stamp "${_openal_prefix}/.stamp")
if(NOT EXISTS "${_openal_stamp}")
  set(_openal_tgz "${ANDROID_DEPS_DIR}/openal-soft-${_openal_version}.tar.gz")
  lt_android_fetch("https://github.com/kcat/openal-soft/archive/refs/tags/${_openal_version}.tar.gz"
    "${_openal_tgz}" e1b6ec960e00bfed3d480330274b0f102dc10e4ae0dbb70fd9db80d6978165b1)
  file(ARCHIVE_EXTRACT INPUT "${_openal_tgz}" DESTINATION "${ANDROID_DEPS_DIR}/openal-src"
    PATTERNS "openal-soft-${_openal_version}/*")
  # The engine opens the device itself and decodes with mpg123; examples, utilities and the tests of
  # the library are dead weight in the APK.
  lt_android_build(OpenAL "${ANDROID_DEPS_DIR}/openal-src/openal-soft-${_openal_version}"
    "${_abi_dir}/openal-build" "${ANDROID_DEPS_DIR}/openal-${ANDROID_ABI}.log"
    "-DCMAKE_INSTALL_PREFIX=${_openal_prefix}"
    "-DLIBTYPE=STATIC" "-DALSOFT_EXAMPLES=OFF" "-DALSOFT_UTILS=OFF" "-DALSOFT_TESTS=OFF"
    "-DALSOFT_BACKEND_OPENSL=ON" "-DALSOFT_BACKEND_WAVE=ON" "-DALSOFT_NO_CONFIG_UTIL=ON"
    "-DALSOFT_INSTALL_HRTF_DATA=OFF" "-DALSOFT_INSTALL_AMBDEC_PRESETS=OFF"
    "-DALSOFT_UPDATE_BUILD_VERSION=OFF")
  lt_android_run("${ANDROID_DEPS_DIR}/openal-${ANDROID_ABI}.log" _out _r
    "${CMAKE_COMMAND}" --install "${_abi_dir}/openal-build" --prefix "${_openal_prefix}")
  if(NOT _r EQUAL 0)
    message(FATAL_ERROR "Install of OpenAL Soft failed, see ${ANDROID_DEPS_DIR}/openal-${ANDROID_ABI}.log")
  endif()
  file(WRITE "${_openal_stamp}" "${_openal_version} ${ANDROID_ABI}\n")
endif()
set(OPENAL_INCLUDEDIR "${_openal_prefix}/include")
find_library(OPENAL_LIBRARY NAMES openal libopenal.a PATHS "${_openal_prefix}/lib" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
if(NOT OPENAL_LIBRARY)
  message(FATAL_ERROR "OpenAL Soft built into ${_openal_prefix} but has no library in its lib folder")
endif()
set(OPENAL_LINK_LIBRARIES "${OPENAL_LIBRARY}" OpenSLES log)

# mpg123, static: the engine decodes the music files with it.
set(_mpg123_version "1.33.7")
set(_mpg123_prefix "${_abi_dir}/mpg123")
set(_mpg123_stamp "${_mpg123_prefix}/.stamp")
if(NOT EXISTS "${_mpg123_stamp}")
  set(_mpg123_tgz "${ANDROID_DEPS_DIR}/mpg123-${_mpg123_version}.tar.bz2")
  # The hash was checked by a real run: the download passes and configure starts, which it does only
  # after the EXPECTED_HASH of lt_android_fetch accepts the file.
  lt_android_fetch("https://www.mpg123.de/download/mpg123-${_mpg123_version}.tar.bz2"
    "${_mpg123_tgz}" 31d0e35a4ca567ec9b5ebda6c3062bb4435d6d3eacd6ef0d95cadd7854dc03ee)
  file(ARCHIVE_EXTRACT INPUT "${_mpg123_tgz}" DESTINATION "${ANDROID_DEPS_DIR}/mpg123-src"
    PATTERNS "mpg123-${_mpg123_version}/*")
  # mpg123 has an autotools build. Its CMake build is unofficial, so run configure with the NDK
  # compilers, as platform/web/scripts/container-build.sh does for the browser build.
  # The target triplet of configure, by ABI: a CMake string knows nothing about $(uname -m), that text
  # reaches configure as it is, configure runs it as shell and passes three words to config.sub, which
  # answers "too many arguments" and stops the configure. The NDK spells the same triplets for clang.
  # --with-cpu names a decoder set of the library, not a machine of the NDK: 'arm64' and 'arm' are not
  # in that list, the configure stops with "Unknown CPU type". AArch64 answers to 'aarch64', which packs
  # the NEON64 decoder with the generic dithered one; ARMv7 answers to 'arm_fpu', the same pack with the
  # NEON and the integer decoder, chosen at run time.
  set(_mpg123_arch "aarch64")
  set(_mpg123_host "aarch64-linux-android")
  set(_mpg123_build "x86_64-pc-linux-gnu")
  if(ANDROID_ABI STREQUAL "armeabi-v7a")
    set(_mpg123_arch "arm_fpu")
    set(_mpg123_host "armv7a-linux-androideabi")
  elseif(ANDROID_ABI STREQUAL "x86_64")
    set(_mpg123_arch "x86-64")
    set(_mpg123_host "x86_64-linux-android")
  elseif(ANDROID_ABI STREQUAL "x86")
    set(_mpg123_arch "x86")
    set(_mpg123_host "i686-linux-android")
  endif()
  # The clang of the NDK compiles for the host of the runner unless a --target or a wrapper of the
  # triplet names the device. The toolchain gives a plain path of clang, so the wrapper is worked out
  # here the way the NDK names it: <host><api>-clang, a script next to clang that adds the target,
  # the sysroot and the api level. The wrapper is a script, so it also satisfies the test of configure
  # for an executable compiler, which a bare clang of the NDK does not pass in a cross build.
  get_filename_component(_ndk_bin "${CMAKE_C_COMPILER}" DIRECTORY)
  string(REGEX MATCH "[0-9]+$" _ndk_api "${ANDROID_PLATFORM}")
  set(_mpg123_cc "${_ndk_bin}/${_mpg123_host}${_ndk_api}-clang")
  if(NOT EXISTS "${_mpg123_cc}")
    message(FATAL_ERROR "The NDK has no ${_mpg123_host}${_ndk_api}-clang next to ${CMAKE_C_COMPILER}")
  endif()
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env
      "CC=${_mpg123_cc}" "AR=${CMAKE_AR}" "RANLIB=${CMAKE_RANLIB}" "STRIP=${CMAKE_STRIP}"
      "CFLAGS=-O2 -fPIC --sysroot=${CMAKE_SYSROOT}"
      "LDFLAGS=--sysroot=${CMAKE_SYSROOT}"
      "${ANDROID_DEPS_DIR}/mpg123-src/mpg123-${_mpg123_version}/configure"
      "--host=${_mpg123_host}" "--build=${_mpg123_build}" "--with-cpu=${_mpg123_arch}"
      --disable-shared --enable-static --disable-components --enable-libmpg123
      "--prefix=${_mpg123_prefix}"
    WORKING_DIRECTORY "${ANDROID_DEPS_DIR}/mpg123-src/mpg123-${_mpg123_version}"
    RESULT_VARIABLE _r OUTPUT_FILE "${ANDROID_DEPS_DIR}/mpg123-${ANDROID_ABI}.log" ERROR_FILE "${ANDROID_DEPS_DIR}/mpg123-${ANDROID_ABI}.log")
  if(NOT _r EQUAL 0)
    message(FATAL_ERROR "Configure of mpg123 failed, see ${ANDROID_DEPS_DIR}/mpg123-${ANDROID_ABI}.log")
  endif()
  # mpg123 is an autotools project, so its Makefile wants make. CMAKE_MAKE_PROGRAM is the generator of
  # this configure, and gradle uses ninja, which has no -j without a number and no install target in a
  # Makefile. The make of the runner builds the generated Makefile; the install target follows it.
  find_program(MPG123_MAKE_PROGRAM NAMES gmake make)
  if(NOT MPG123_MAKE_PROGRAM)
    message(FATAL_ERROR "mpg123 needs make to build its Makefile, and none is in the PATH")
  endif()
  set(_mpg123_dir "${ANDROID_DEPS_DIR}/mpg123-src/mpg123-${_mpg123_version}")
  lt_android_run("${ANDROID_DEPS_DIR}/mpg123-${ANDROID_ABI}.log" _out _r
    "${CMAKE_COMMAND}" -E chdir "${_mpg123_dir}" "${MPG123_MAKE_PROGRAM}" -j4)
  if(NOT _r EQUAL 0)
    message(FATAL_ERROR "Build of mpg123 failed, see ${ANDROID_DEPS_DIR}/mpg123-${ANDROID_ABI}.log")
  endif()
  lt_android_run("${ANDROID_DEPS_DIR}/mpg123-${ANDROID_ABI}.log" _out _r
    "${CMAKE_COMMAND}" -E chdir "${_mpg123_dir}" "${MPG123_MAKE_PROGRAM}" install)
  if(NOT _r EQUAL 0)
    message(FATAL_ERROR "Install of mpg123 failed, see ${ANDROID_DEPS_DIR}/mpg123-${ANDROID_ABI}.log")
  endif()
  file(WRITE "${_mpg123_stamp}" "${_mpg123_version} ${ANDROID_ABI}\n")
endif()
set(MPG123_INCLUDEDIR "${_mpg123_prefix}/include")
find_library(MPG123_LIBRARY NAMES mpg123 libmpg123.a PATHS "${_mpg123_prefix}/lib" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
if(NOT MPG123_LIBRARY)
  message(FATAL_ERROR "mpg123 built into ${_mpg123_prefix} but has no library in its lib folder")
endif()
set(MPG123_LINK_LIBRARIES "${MPG123_LIBRARY}")

# The GL headers come with the NDK sysroot; platform/gles includes EGL/egl.h and GLES3/gl3.h.
set(GLES3_INCLUDE_DIR "${CMAKE_SYSROOT}/usr/include")

# FFmpeg Bink playback, shared so the LGPL components remain replaceable in the APK.
set(_ffmpeg_version "7.1.1")
set(_ffmpeg_prefix "${_abi_dir}/ffmpeg-bink")
if(NOT EXISTS "${_ffmpeg_prefix}/.stamp")
  set(_ffmpeg_tgz "${ANDROID_DEPS_DIR}/ffmpeg-${_ffmpeg_version}.tar.gz")
  lt_android_fetch("https://codeload.github.com/FFmpeg/FFmpeg/tar.gz/refs/tags/n${_ffmpeg_version}"
    "${_ffmpeg_tgz}" f117507dc501f2a6c11f9241d8d0c3213846cfad91764361af37befd6b6c523d)
  set(_ffmpeg_src "${_abi_dir}/ffmpeg-src")
  file(REMOVE_RECURSE "${_ffmpeg_src}")
  file(MAKE_DIRECTORY "${_ffmpeg_src}")
  file(ARCHIVE_EXTRACT INPUT "${_ffmpeg_tgz}" DESTINATION "${_ffmpeg_src}")
  set(_ffmpeg_log "${ANDROID_DEPS_DIR}/ffmpeg-${ANDROID_ABI}.log")
  if(NOT CMAKE_ANDROID_NDK)
    set(CMAKE_ANDROID_NDK "${ANDROID_NDK}")
  endif()
  execute_process(COMMAND bash "${CMAKE_SOURCE_DIR}/platform/android/build-ffmpeg.sh"
      "${_ffmpeg_src}/FFmpeg-n${_ffmpeg_version}" "${_ffmpeg_prefix}" "${CMAKE_ANDROID_NDK}" "${ANDROID_ABI}" "${ANDROID_PLATFORM}"
      RESULT_VARIABLE _ffmpeg_result OUTPUT_FILE "${_ffmpeg_log}" ERROR_FILE "${_ffmpeg_log}")
  if(NOT _ffmpeg_result EQUAL 0)
    file(READ "${_ffmpeg_log}" _ffmpeg_error)
    message(FATAL_ERROR "FFmpeg build failed: ${_ffmpeg_error}")
  endif()
  file(WRITE "${_ffmpeg_prefix}/.stamp" "${_ffmpeg_version} ${ANDROID_ABI}\n")
endif()
set(FFMPEG_BINK_PREFIX "${_ffmpeg_prefix}" CACHE PATH "FFmpeg Bink Android build" FORCE)
