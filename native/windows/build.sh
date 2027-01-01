#!/bin/bash
# build.sh -- the game for 64-bit Windows, made on Linux: nolf.exe (the
# platform layer, SDL2, FFmpeg's Bink decoders) and the game's own four images,
# which are the 64-bit Linux build's (they are the same code: ../CMakeLists.txt
# made them in out/native64).
#
#   native/windows/build.sh            -> out/windows/nolf/
#
# Needs clang, g++-mingw-w64-x86-64-posix, cmake, ninja, and
#   SDL2_SOURCE     SDL 2's source
#   FFMPEG_SOURCE   FFmpeg's
#   IMAGES          where libnolf_*.so are (default out/native64)
set -e
cd "$(dirname "$0")/../.."
ROOT=$PWD; N=$ROOT/native; W=$N/windows; O=$ROOT/out/windows; C=x86_64-w64-mingw32
IMAGES=${IMAGES:-$ROOT/out/native64}
# clang, not GCC, which has a bug with functions of Linux's calling convention
# (sysv_abi); its C++ library's headers are GCC's, of the kind with POSIX threads
V=$(ls -d /usr/lib/gcc/$C/*-posix | tail -1)
G="-nostdinc++ -isystem $V/include/c++ -isystem $V/include/c++/$C"
mkdir -p "$O/obj" "$O/gen" "$O/nolf"

if [ ! -f "$O/sdl/lib/libSDL2.a" ]; then
    printf '%s\n' "set(CMAKE_SYSTEM_NAME Windows)" "set(CMAKE_SYSTEM_PROCESSOR x86_64)" \
        "set(CMAKE_C_COMPILER $C-gcc)" "set(CMAKE_CXX_COMPILER $C-g++)" "set(CMAKE_RC_COMPILER $C-windres)" \
        "set(CMAKE_FIND_ROOT_PATH /usr/$C)" "set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)" \
        "set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)" "set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)" > "$O/mingw.cmake"
    cmake -S "$SDL2_SOURCE" -B "$O/sdl-build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$O/mingw.cmake" -DCMAKE_BUILD_TYPE=Release \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DCMAKE_INSTALL_PREFIX="$O/sdl" > "$O/sdl.log"
    ninja -C "$O/sdl-build" install >> "$O/sdl.log"
fi
if [ ! -f "$O/ffmpeg/lib/libavformat.a" ]; then
    mkdir -p "$O/ffmpeg-build"
    (cd "$O/ffmpeg-build"
     "$FFMPEG_SOURCE/configure" --prefix="$O/ffmpeg" --enable-cross-compile --target-os=mingw32 --arch=x86_64 \
        --cross-prefix=$C- $(command -v nasm > /dev/null || echo --disable-x86asm) --enable-static --disable-shared --disable-debug --disable-everything \
        --disable-autodetect --disable-programs --disable-doc --disable-network --disable-avdevice --disable-avfilter \
        --disable-swresample --disable-swscale --enable-decoder=bink,binkaudio_rdft,binkaudio_dct,vp9,vorbis \
        --enable-demuxer=bink,matroska --enable-protocol=file > "$O/ffmpeg.log"
     make -j"$(nproc)" install >> "$O/ffmpeg.log" 2>&1)
fi
# Khronos' headers alone, not the rest of this system's
mkdir -p "$O/khr"; cp -r /usr/include/GLES3 /usr/include/KHR "$O/khr/"
python3 "$N/tools/mkstrings.py" "$ROOT/src/modern/cres" "$O/gen/modstrings.inc"

MR=$ROOT/src/modern/render
FLAGS=(-O2 -g1 -fno-strict-aliasing -fwrapv -fsigned-char -fno-omit-frame-pointer -w -D_FILE_OFFSET_BITS=64
    -DNOLF_NATIVE -DNDEBUG -DNO_PRAGMA_LIBS -DNOLFSRC_MODERN -DNOLF_SDL -DNOLF_REALPATHS -DNOLF_BINK -Dexport=nolf_export
    -D__stdcall= -D__cdecl= -D__fastcall= -D__thiscall=
    -I"$N/include" -I"$N/plat" -I"$N/third_party" -I"$MR" -I"$O/gen" -I"$O/khr" -I"$O/sdl/include/SDL2" -I"$O/ffmpeg/include"
    -include "$N/include/nolfcrt.h")
# the version, one for every system
V=$(cat "$ROOT/VERSION")
printf '#define NOLF_VER "%s"\n#define NOLF_VER4 %s,0\n' "$V" "${V//./,}" > "$O/version.h"
cat > "$O/build.ninja" <<EOF
rule cc
  command = clang++ --target=x86_64-w64-windows-gnu -femulated-tls $G -MD -MF \$out.d \$flags -c \$in -o \$out
  depfile = \$out.d
  deps = gcc
rule rc
  command = $C-windres -I $W -I $O \$in \$out
rule link
  command = $C-g++ -static -mwindows -Wl,--high-entropy-va,--dynamicbase,--nxcompat -o \$out \$in $O/sdl/lib/libSDL2.a $O/ffmpeg/lib/libavformat.a $O/ffmpeg/lib/libavcodec.a $O/ffmpeg/lib/libavutil.a -lws2_32 -lwinhttp -lbcrypt -lsetupapi -lwinmm -limm32 -lversion -lole32 -loleaut32 -lgdi32 -luser32 -lshell32 -ladvapi32 -luuid -lcfgmgr32
EOF
# this project's own logo, where there is one (nolfplat_bink.cpp)
[ -f "$N/media/intro.webm" ] && FLAGS+=("-DNOLF_INTRO=\"$N/media/intro.webm\"")
# M-P8-21: the weapons' own shapes (nolfplat_system.cpp)
FLAGS+=("-DNOLF_ARMS=\"$N/arms\"")
# and its own figure for players (nolfplat_system.cpp)
[ -f "$N/media/runner.fig" ] && FLAGS+=("-DNOLF_FIGURE=\"$N/media/runner.fig\"")
[ -f "$N/media/growl.wav" ] && FLAGS+=("-DNOLF_GROWL=\"$N/media/growl.wav\"")
OBJS=()
for f in "$N/main.cpp" "$N"/host/*.cpp "$N"/plat/*.cpp "$N/plat/nolfplat_wchar16.c" "$MR/gles/gles_device.cpp" "$MR/gles/sdl_platform.cpp"; do
    o=$O/obj/$(basename "$f").o; OBJS+=("$o")
    x=-std=gnu++17; [[ $f == *.c ]] && x="-x c"
    # (the compiler does not say that it read the logo)
    dep=; [[ $f == */nolfplat_bink.cpp && -f $N/media/intro.webm ]] && dep=" | $N/media/intro.webm"
    if [[ $f == */nolfplat_system.cpp ]]; then for m in runner.fig growl.wav; do [ -f "$N/media/$m" ] && dep="${dep:- |} $N/media/$m"; done; fi
    [[ $f == */nolfplat_system.cpp ]] && dep="${dep:- |} $(echo "$N"/arms/*.gun)"
    [[ $f == */main.cpp ]] && x+=" -DNOLF_VERSION='\"$V\"'"
    printf 'build %s: cc %s%s\n  flags = %s %s\n' "$o" "$f" "$dep" "$x" "$(printf '%q ' "${FLAGS[@]}")" >> "$O/build.ninja"
done
printf 'build %s: cc %s\n  flags = -std=gnu++17 -O2 -g1\n' "$O/obj/winsys.o" "$W/winsys.cpp" >> "$O/build.ninja"
printf 'build %s: rc %s | %s\n' "$O/obj/nolf_rc.o" "$W/nolf.rc" "$O/version.h" >> "$O/build.ninja"
printf 'build %s: link %s\ndefault %s\n' "$O/nolf.exe" "${OBJS[*]} $O/obj/winsys.o $O/obj/nolf_rc.o" "$O/nolf.exe" >> "$O/build.ninja"
ninja -C "$O" -k 0 "$@"
$C-strip -o "$O/nolf/nolf.exe" "$O/nolf.exe"
for m in engine cshell object render; do cp "$IMAGES/libnolf_$m.so" "$O/nolf/"; done
ls -la "$O/nolf"
