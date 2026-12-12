#!/usr/bin/env bash
# Cross-compile the same minimal Bink demuxer/decoders as the web port, as replaceable LGPL libraries.
set -euo pipefail
src=$1 prefix=$2 ndk=$3 abi=$4 api=$5
case "$(uname -s)" in Linux) host=linux-x86_64;; Darwin) host=darwin-x86_64;; *) echo "unsupported NDK host" >&2; exit 1;; esac
case "$abi" in arm64-v8a) arch=aarch64; target=aarch64-linux-android;; armeabi-v7a) arch=arm; target=armv7a-linux-androideabi;; x86_64) arch=x86_64; target=x86_64-linux-android;; x86) arch=x86; target=i686-linux-android;; *) echo "unsupported ABI $abi" >&2; exit 1;; esac
api=${api#android-}; [ -n "$api" ] || api=21
tools="$ndk/toolchains/llvm/prebuilt/$host/bin"
export PATH="$tools:$PATH"
cd "$src"
./configure --prefix=/ffmpeg-bink --target-os=android --arch="$arch" --enable-cross-compile \
  --cc="${target}${api}-clang" --cxx="${target}${api}-clang++" \
  --ar=llvm-ar --ranlib=llvm-ranlib --nm=llvm-nm --strip=llvm-strip \
  --enable-shared --disable-static --disable-asm --disable-everything --disable-autodetect \
  --disable-programs --disable-doc --disable-network --disable-debug --disable-avdevice --disable-avfilter \
  --disable-swscale --disable-swresample --enable-demuxer=bink --enable-decoder=bink,binkaudio_rdft,binkaudio_dct
make -j2
make install DESTDIR="$prefix/stage"
cp -R "$prefix/stage/ffmpeg-bink/." "$prefix/"
rm -rf "$prefix/stage"
