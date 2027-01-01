#!/bin/bash
# build.sh -- the Android app: out/android/nolf.apk, and out/android/controller.apk,
# which only opens the game's controller screen
#
#   ANDROID_NDK=<ndk> ANDROID_SDK=<folder with android.jar's platform and the build tools>
#   SDL2_SOURCE=<SDL2 2.30's source>  [FFMPEG_SOURCE=<FFmpeg's>]  native/android/build.sh [quest] [x86_64]
#
# quest: the app for a Quest headset by itself, out/android/nolf-quest.apk. It
# needs OPENXR_SOURCE=<Khronos' OpenXR-SDK>, for its loader.
#
# Needs what native/TESTING.md section 7 installs, and binutils-aarch64-linux-gnu,
# a JDK and zip. Without FFMPEG_SOURCE (ext/ffmpeg's commit is what it was made
# with) the app plays no movies. No Gradle: the app is a few small classes and SDL's.
set -e
cd "$(dirname "$0")/../.."
: "${ANDROID_NDK:?}" "${SDL2_SOURCE:?}"
PLATFORM=${ANDROID_PLATFORM_DIR:-$ANDROID_SDK/platforms/android-35}
TOOLS=${ANDROID_BUILD_TOOLS:-$ANDROID_SDK/build-tools/35.0.0}
SDL2_SOURCE=$(realpath "$SDL2_SOURCE")
O=$PWD/out/android
ABI=arm64-v8a ARCH=aarch64
QUEST=
if [ "$1" = quest ]; then QUEST=1; shift; : "${OPENXR_SOURCE:?}"; fi
if [ "$1" = x86_64 ]; then      # for the emulator on a PC
    O=$PWD/out/android-x86_64 ABI=x86_64 ARCH=x86_64
fi
mkdir -p $O

# Who made it. Android installs an update only over an app of the same signer, so
# what is given to others is signed with a key that is not in the repository:
# NOLF_KEYSTORE (its password in the file NOLF_KEYSTORE_PASS names), which the
# first releases' key, public here, handed over to (NOLF_KEY_LINEAGE).
DEBUG="--ks native/android/debug.keystore --ks-pass pass:android"
sign() {
    if [ -n "$NOLF_KEYSTORE" ]; then
        $TOOLS/apksigner sign $DEBUG --next-signer --ks "$NOLF_KEYSTORE" --ks-pass "file:$NOLF_KEYSTORE_PASS" \
            --lineage "$NOLF_KEY_LINEAGE" --rotation-min-sdk-version 30 --out "$2" "$1"
    else
        echo "Signed with the public debug key: for testing, not for giving to others."
        $TOOLS/apksigner sign $DEBUG --out "$2" "$1"
    fi
}

# the game's code
cmake -S native -B $O/images -G Ninja -DNOLF_ARCH=$ARCH -DNOLF_IMAGES_ONLY=ON -DCMAKE_SYSTEM_NAME=Linux \
    -DCMAKE_SYSTEM_PROCESSOR=$ARCH -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_C_COMPILER_TARGET=$ARCH-linux-gnu -DCMAKE_CXX_COMPILER_TARGET=$ARCH-linux-gnu \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY > /dev/null
cmake --build $O/images
native/tools/check_links.sh $O/images
# this side's
MAIN=main MANIFEST=native/android/AndroidManifest.xml APP=nolf
if [ -n "$QUEST" ]; then
    MAIN=main-quest MANIFEST=native/android/quest/AndroidManifest.xml APP=nolf-quest
    cmake -S $OPENXR_SOURCE -B $O/openxr -G Ninja -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
        -DANDROID_ABI=$ABI -DANDROID_PLATFORM=android-30 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
        -DDYNAMIC_LOADER=ON -DBUILD_TESTS=OFF -DBUILD_API_LAYERS=OFF -DBUILD_CONFORMANCE_TESTS=OFF > /dev/null
    cmake --build $O/openxr --target openxr_loader
fi
FF=
if [ -n "$FFMPEG_SOURCE" ]; then
    native/tools/ffmpeg.sh "$FFMPEG_SOURCE" $O/ffmpeg $ARCH
    FF=$O/ffmpeg
fi
cmake -S native/android -B $O/$MAIN -DNOLF_QUEST=${QUEST:-0} -G Ninja -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
    -DANDROID_ABI=$ABI -DANDROID_PLATFORM=android-30 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
    -DSDL2_SOURCE=$SDL2_SOURCE -DNOLF_FFMPEG=$FF > /dev/null
cmake --build $O/$MAIN -- -k 0

# the app
rm -rf $O/apk && mkdir -p $O/apk/lib/$ABI $O/apk/assets $O/classes
cp packaging/NOTICE.txt $O/apk/assets/
grep -o '"[0-9a-f]*"' native/plat/update_key.h | tr -d '"\n' > $O/apk/assets/update.key      # M-P1-43: whom Updater.java believes
BIN=$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin
$BIN/llvm-strip -o $O/apk/lib/$ABI/libmain.so $O/$MAIN/libmain.so
$BIN/llvm-strip -o $O/apk/lib/$ABI/libSDL2.so $(find $O/$MAIN -name libSDL2.so | head -1)
[ -z "$QUEST" ] || $BIN/llvm-strip -o $O/apk/lib/$ABI/libopenxr_loader.so $(find $O/openxr -name libopenxr_loader.so | head -1)
for i in engine cshell object render; do cp $O/images/libnolf_$i.so $O/apk/lib/$ABI/; done
rm -rf $O/classes/*
javac -nowarn -source 11 -target 11 -classpath $PLATFORM/android.jar -d $O/classes \
    $(find native/android/java $SDL2_SOURCE/android-project/app/src/main/java -name '*.java') 2>&1 | grep -v "^Note\|warning\|Picked up" || true
$TOOLS/d8 --release --min-api 30 --lib $PLATFORM/android.jar --output $O/apk $(find $O/classes -name '*.class')
$TOOLS/aapt2 compile --dir native/android/res -o $O/res.zip
$TOOLS/aapt2 link -I $PLATFORM/android.jar --manifest $MANIFEST --min-sdk-version 30 \
    --target-sdk-version 34 --version-code $(git rev-list --count HEAD) --version-name "$(cat VERSION)" \
    ${NOLF_DEBUGGABLE:+--debug-mode} -o $O/unsigned.apk $O/res.zip
(cd $O/apk && zip -q -r $O/unsigned.apk classes.dex lib assets)
$TOOLS/zipalign -f 4 $O/unsigned.apk $O/aligned.apk
sign $O/aligned.apk $O/$APP.apk
if [ -n "$QUEST" ]; then ls -la $O/$APP.apk; exit; fi

# NOLF Controller, for launchers that show one icon for each app
C=native/android/controller
rm -rf $O/controller && mkdir -p $O/controller/classes
javac -nowarn -source 11 -target 11 -classpath $PLATFORM/android.jar -d $O/controller/classes \
    $(find $C/java -name '*.java') 2>&1 | grep -v "^Note\|warning\|Picked up" || true
$TOOLS/d8 --release --min-api 30 --lib $PLATFORM/android.jar --output $O/controller $(find $O/controller/classes -name '*.class')
$TOOLS/aapt2 compile --dir $C/res -o $O/controller/res.zip
$TOOLS/aapt2 link -I $PLATFORM/android.jar --manifest $C/AndroidManifest.xml --min-sdk-version 30 \
    --target-sdk-version 34 --version-code $(git rev-list --count HEAD) --version-name "$(cat VERSION)" -o $O/controller/unsigned.apk $O/controller/res.zip
(cd $O/controller && zip -q unsigned.apk classes.dex)
$TOOLS/zipalign -f 4 $O/controller/unsigned.apk $O/controller/aligned.apk
sign $O/controller/aligned.apk $O/controller.apk
ls -la $O/nolf.apk $O/controller.apk
