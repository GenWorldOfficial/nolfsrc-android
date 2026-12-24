#!/bin/bash
# ffmpeg.sh -- FFmpeg with its Bink decoders, those of WebM (VP9 and Vorbis, for
# this project's own logo) and nothing else, as static libraries: what the
# movies need (native/plat/nolfplat_bink.cpp).
#
#   native/tools/ffmpeg.sh <FFmpeg's source> <where to install> [aarch64|x86_64]
#
# With an architecture it is for Android, with ANDROID_NDK's compiler; without,
# for this system. LGPL 2.1 or later as configured here (docs/LICENSE-NOTES.md).
set -e
SRC=$(realpath "$1"); OUT=$(realpath -m "$2"); ARCH=$3
[ -f "$OUT/lib/libavformat.a" ] && exit 0
B=$OUT/build; rm -rf "$B"; mkdir -p "$B"; cd "$B"
CROSS=()
command -v nasm > /dev/null || CROSS=(--disable-x86asm)
if [ -n "$ARCH" ]; then
    N=$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin
    CROSS=(--enable-cross-compile --target-os=android --arch=$ARCH --cc=$N/$ARCH-linux-android30-clang
           --ar=$N/llvm-ar --ranlib=$N/llvm-ranlib --nm=$N/llvm-nm --strip=$N/llvm-strip)
    [ "$ARCH" = x86_64 ] && CROSS+=(--disable-x86asm)
fi
"$SRC/configure" --prefix="$OUT" "${CROSS[@]}" --enable-pic --enable-static --disable-shared --disable-debug \
    --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-network \
    --disable-avdevice --disable-avfilter --disable-swresample --disable-swscale \
    --enable-decoder=bink,binkaudio_rdft,binkaudio_dct,vp9,vorbis --enable-demuxer=bink,matroska --enable-protocol=file \
    > configure.log 2>&1 || { tail -20 configure.log; exit 1; }
make -j"$(nproc)" > make.log 2>&1 || { tail -30 make.log; exit 1; }
make install > install.log 2>&1
cd "$OUT"; rm -rf "$B"
