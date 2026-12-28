#!/bin/bash
# build.sh -- dev/build.sh test      the Linux build, for dev/play.sh and the tests: the quick one
#             dev/build.sh linux     out/linux/nolf and NOLF-Linux-Installer.run
#             dev/build.sh windows   out/windows/nolf and NOLF-Windows-Setup.exe (and into NOLF_WIN_TEST)
#             dev/build.sh android   out/android/nolf.apk
#             dev/build.sh quest     out/android/nolf-quest.apk, for a Quest headset by itself
#             dev/build.sh all       all but the first
# What is to be given out is put in $NOLF_WORK/release.
set -e
. "$(dirname "$0")/env.sh"
cd "$ROOT"
mkdir -p "$NOLF_WORK/release"
linux() {
    IMAGES= native/linux/build.sh > "$NOLF_WORK/linux.log" 2>&1 || { grep -E "error|FAILED" "$NOLF_WORK/linux.log" | head -30; tail -5 "$NOLF_WORK/linux.log"; exit 1; }
}
windows() {
    linux       # (the game's own code is the same files)
    IMAGES=$ROOT/out/linux/nolf native/windows/build.sh > "$NOLF_WORK/windows.log" 2>&1 ||
        { grep -E "error|FAILED" "$NOLF_WORK/windows.log" | head -30; tail -5 "$NOLF_WORK/windows.log"; exit 1; }
    makensis -V2 -DPROGRAM="$ROOT/out/windows/nolf" -DOUT="$NOLF_WORK/release/NOLF-Windows-Setup.exe" -DVERSION="$(cat VERSION)" packaging/windows/nolf.nsi
    if [ -n "$NOLF_WIN_TEST" ]; then
        [ -d "$NOLF_WIN_TEST" ] || { echo "NOLF_WIN_TEST is no folder: $NOLF_WIN_TEST"; exit 1; }
        cp out/windows/nolf/nolf.exe out/windows/nolf/libnolf_*.so "$NOLF_WIN_TEST/"
        echo "Copied to $NOLF_WIN_TEST"
    fi
}
case "${1:-test}" in
    test)
        if [ -f "$BUILD/build.ninja" ]; then
            ninja -k 0 -C "$BUILD" > "$NOLF_WORK/test.log" 2>&1 || { grep -E "error|FAILED" "$NOLF_WORK/test.log" | head -30; exit 1; }
            native/tools/check_links.sh "$BUILD"
        else linux; fi ;;
    linux) linux; packaging/linux/make.sh out/linux/nolf "$NOLF_WORK/release/NOLF-Linux-Installer.run" ;;
    windows) windows ;;
    android)
        native/android/build.sh > "$NOLF_WORK/android.log" 2>&1 || { grep -E "error|undefined|FAILED" "$NOLF_WORK/android.log" | head -30; tail -5 "$NOLF_WORK/android.log"; exit 1; }
        cp out/android/nolf.apk "$NOLF_WORK/release/NOLF-Android.apk"
        cp out/android/controller.apk "$NOLF_WORK/release/NOLF-Controller.apk" ;;
    quest)
        native/android/build.sh quest > "$NOLF_WORK/quest.log" 2>&1 || { grep -E "error|undefined|FAILED" "$NOLF_WORK/quest.log" | head -30; tail -5 "$NOLF_WORK/quest.log"; exit 1; }
        cp out/android/nolf-quest.apk "$NOLF_WORK/release/NOLF-Quest-VR.apk" ;;
    all) "$0" windows; "$0" linux; "$0" android; "$0" quest ;;
    *) sed -n 2,8p "$0"; exit 1 ;;
esac
echo "Built: ${1:-test}, version $(cat VERSION)"
