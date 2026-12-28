#!/bin/bash
# setup.sh -- everything the builds need, on Ubuntu 24.04 (WSL 2 too). Once.
#
#   dev/setup.sh             for Linux and Windows
#   dev/setup.sh android     and for Android (3 GB more)
set -e
. "$(dirname "$0")/env.sh"
cd "$ROOT"

sudo apt-get update
sudo apt-get install -y git curl unzip zip p7zip-full python3 clang llvm cmake ninja-build make flex bison pkg-config nasm patchelf \
    g++ g++-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64 nsis \
    libgles-dev libegl-dev libgl1-mesa-dri libegl-mesa0 libx11-dev libxext-dev libxcursor-dev libxi-dev libxrandr-dev \
    libxss-dev libxfixes-dev libxkbcommon-dev libwayland-dev libdecor-0-dev wayland-protocols libpulse-dev libasound2-dev \
    libudev-dev libdbus-1-dev libdrm-dev libgbm-dev \
    xvfb xdotool imagemagick ffmpeg gdb

# (.gitmodules has SSH addresses; this needs no key)
git -c url."https://github.com/".insteadOf="git@github.com:" submodule update --init tools

mkdir -p "$NOLF_WORK/src"
if [ ! -d "$SDL2_SOURCE" ]; then
    curl -fL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz | tar -xz -C "$NOLF_WORK/src"
fi
[ -d "$OPENXR_SOURCE/src/loader" ] || git clone -q --depth 1 --branch release-1.1.49 https://github.com/KhronosGroup/OpenXR-SDK "$OPENXR_SOURCE"
if [ ! -f "$FFMPEG_SOURCE/configure" ]; then
    git init -q "$FFMPEG_SOURCE"
    git -C "$FFMPEG_SOURCE" fetch -q --depth 1 https://github.com/FFmpeg/FFmpeg.git 1041abdc962f4cc4f394aa8de9dc5236c0c3b9e7
    git -C "$FFMPEG_SOURCE" checkout -q FETCH_HEAD
fi

if [ "$1" = android ]; then
    sudo apt-get install -y binutils-aarch64-linux-gnu default-jdk-headless adb
    mkdir -p "$NOLF_WORK/android"; cd "$NOLF_WORK/android"
    get() { [ -e "$1" ] || { curl -fL -o part.zip "https://dl.google.com/android/repository/$2" && unzip -q part.zip && rm part.zip; }; }
    get android-ndk-r27c android-ndk-r27c-linux.zip
    get android-15 build-tools_r35_linux.zip
    get android-35 platform-35_r02.zip
    cd "$ROOT"
fi

if [ ! -f dev/local.sh ]; then
    cat > dev/local.sh <<'L'
# This PC's own paths. Not in the repository.

# Your copy of the game: the folder with NOLF.REZ in it. It is only read.
# (A copy inside Linux starts much faster than one under /mnt/c.)
NOLF_GAME=$HOME/nolf-game

# Optional: a folder on Windows with a copy of the game, to try Windows
# builds in. dev/build.sh windows copies each one there. Not your own game!
#NOLF_WIN_TEST=/mnt/c/Games/NOLF-bots-test

# Optional: the release key, for APKs that install over a released one
#NOLF_KEYSTORE=
#NOLF_KEYSTORE_PASS=
#NOLF_KEY_LINEAGE=
L
    echo "Now set NOLF_GAME in dev/local.sh, then: dev/build.sh test"
fi
