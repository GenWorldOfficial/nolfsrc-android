#!/bin/bash
# build.sh -- the 64-bit Linux build as it is given out: with its own SDL2 and
# FFmpeg, the C++ library inside, and nothing asked of the system but what
# every desktop has (OpenGL ES, the C library 2.35 or newer).
#
#   native/linux/build.sh              -> out/linux/nolf/
#
# Needs what ../README.md does, SDL 2's build needs (libx11-dev, libwayland-dev,
# libpulse-dev, libasound2-dev, ...), patchelf, and
#   SDL2_SOURCE, FFMPEG_SOURCE         their sources
set -e
cd "$(dirname "$0")/../.."
ROOT=$PWD; N=$ROOT/native; O=$ROOT/out/linux
mkdir -p "$O/nolf"
clang -O2 -fPIC -c "$N/linux/compat.c" -o "$O/compat.o"
if [ ! -f "$O/sdl/lib/libSDL2-2.0.so.0" ]; then
    cmake -S "$SDL2_SOURCE" -B "$O/sdl-build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=ON -DSDL_STATIC=OFF \
        -DSDL_TEST=OFF -DCMAKE_INSTALL_PREFIX="$O/sdl" -DCMAKE_INSTALL_LIBDIR=lib -DHAVE_STRLCPY=0 -DHAVE_STRLCAT=0 \
        -DHAVE_WCSLCPY=0 -DHAVE_WCSLCAT=0 -DCMAKE_SHARED_LINKER_FLAGS="$O/compat.o" > "$O/sdl.log"
    ninja -C "$O/sdl-build" install >> "$O/sdl.log"
fi
"$N/tools/ffmpeg.sh" "$FFMPEG_SOURCE" "$O/ffmpeg"
export PKG_CONFIG_PATH=$O/sdl/lib/pkgconfig
[ -f "$O/build/build.ninja" ] || cmake -S "$N" -B "$O/build" -G Ninja -DNOLF_ARCH=x86_64 -DCMAKE_C_COMPILER=clang \
    -DCMAKE_CXX_COMPILER=clang++ -DNOLF_FFMPEG="$O/ffmpeg" -DCMAKE_SKIP_RPATH=ON \
    -DCMAKE_EXE_LINKER_FLAGS="$O/compat.o -lm -static-libstdc++ -static-libgcc -Wl,-rpath,'\$ORIGIN' -Wl,--disable-new-dtags" > "$O/cmake.log"
ninja -C "$O/build"
"$N/tools/check_links.sh" "$O/build"
strip -o "$O/nolf/nolf" "$O/build/nolf"
patchelf --force-rpath --set-rpath '$ORIGIN' "$O/nolf/nolf"
cp "$O"/build/libnolf_*.so "$O/nolf/"
strip -o "$O/nolf/libSDL2-2.0.so.0" "$O/sdl/lib/libSDL2-2.0.so.0"
cp "$N/windows/nolf.png" "$O/nolf/nolf.png"
ls -la "$O/nolf"
objdump -T "$O"/nolf/nolf "$O"/nolf/libSDL2* | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1
