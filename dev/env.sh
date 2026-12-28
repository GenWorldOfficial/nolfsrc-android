# env.sh -- sourced by the other scripts here: where things are.
# What differs from one PC to another goes into dev/local.sh (not in the
# repository); dev/setup.sh writes the first one.
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
[ -f "$ROOT/dev/local.sh" ] && . "$ROOT/dev/local.sh"
: "${NOLF_WORK:=$HOME/nolf-dev}"                    # sources, test folders, recordings
: "${SDL2_SOURCE:=$NOLF_WORK/src/SDL2-2.30.9}"
: "${FFMPEG_SOURCE:=$NOLF_WORK/src/ffmpeg}"
: "${OPENXR_SOURCE:=$NOLF_WORK/src/OpenXR-SDK}"          # for the Quest app
: "${ANDROID_NDK:=$NOLF_WORK/android/android-ndk-r27c}"
: "${ANDROID_PLATFORM_DIR:=$NOLF_WORK/android/android-35}"
: "${ANDROID_BUILD_TOOLS:=$NOLF_WORK/android/android-15}"
export NOLF_WORK SDL2_SOURCE FFMPEG_SOURCE OPENXR_SOURCE ANDROID_NDK ANDROID_PLATFORM_DIR ANDROID_BUILD_TOOLS
export NOLF_KEYSTORE NOLF_KEYSTORE_PASS NOLF_KEY_LINEAGE
mkdir -p "$NOLF_WORK"
BUILD=$ROOT/out/linux/build
REZ=(-rez NOLF.REZ -rez NOLF2.REZ -rez nolfu003.rez -rez NOLFCRES003.REZ -rez NOLFGOTY.REZ)

# game_dir <name>: a folder to run the newest build in. The game's archives
# are links to yours, which is only ever read; saves and settings are its own.
game_dir() {
    : "${NOLF_GAME:?Set NOLF_GAME in dev/local.sh: your copy of the game}"
    [ -f "$BUILD/nolf" ] || { echo "No build yet: dev/build.sh test" >&2; return 1; }
    local d=$NOLF_WORK/run/$1 f
    mkdir -p "$d"
    for f in "$NOLF_GAME"/*; do
        case "${f##*/}" in
            *.REZ|*.rez|*.Rez|*.fnt|*.dll|*.exe|*.flt|Movies|movies|Custom|custom|defctrls.cfg|defaults.cfg) ln -sfn "$f" "$d/${f##*/}" ;;
        esac
    done
    if [ ! -f "$d/autoexec.cfg" ] && [ -f "$NOLF_GAME/autoexec.cfg" ]; then
        cp "$NOLF_GAME/autoexec.cfg" "$d/"; chmod u+w "$d/autoexec.cfg"
    fi
    cp "$BUILD/nolf" "$BUILD"/libnolf_*.so "$d/"
    cp -L "$ROOT/out/linux/sdl/lib/libSDL2-2.0.so.0" "$d/"
    patchelf --force-rpath --set-rpath '$ORIGIN' "$d/nolf"
    echo "$d"
}

# screen <number> <WxH>: a screen nobody sees, for a test
screen() {
    local i
    DISPLAY=:$1 xdotool getdisplaygeometry > /dev/null 2>&1 && return
    rm -f "/tmp/.X$1-lock" "/tmp/.X11-unix/X$1"         # (what a killed one left)
    Xvfb ":$1" -screen 0 "${2}x24" > /dev/null 2>&1 &
    for i in 1 2 3 4 5 6 7 8 9 10; do
        sleep .5; DISPLAY=:$1 xdotool getdisplaygeometry > /dev/null 2>&1 && return
    done
    echo "No screen :$1 (is xvfb installed?)" >&2; exit 1
}
