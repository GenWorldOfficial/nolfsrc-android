#!/bin/bash
# sign.sh <keys' folder> <release's folder> ["what is new, in one line"]
#   signs a release's apps and makes NOLF-Update.txt (update.sh), and asks for the
#   two passphrases (keys.sh) itself. In <release's folder>/unsigned are the apps as
#   native/android/build.sh leaves them (aligned.apk), by the names they will have:
#   NOLF-Android.apk NOLF-Controller.apk NOLF-Quest-VR.apk. The installers are
#   beside that folder already.
set -e
umask 077
ROOT=$(cd "$(dirname "$0")/.." && pwd); K=$(cd "$1" && pwd); D=$(cd "$2" && pwd); NOTE=$3
APP=${NOLF_APP_CERT:-d7f3b946156586f4298527a2c72b6377ef9865fe25f1778e1ff2a659a978d345}
TOOLS=${ANDROID_BUILD_TOOLS:?}
die() { echo; echo "STOPPED: $1"; exit 1; }
echo "Signing version $(cat "$ROOT/VERSION") of No One Lives Forever"; echo
for i in 1 2 3; do
    IFS= read -r -s -p "  Passphrase for the APP key: " A; echo
    openssl pkcs12 -in "$K/nolf-app.p12" -passin fd:3 -noout 3<<< "$A" 2>/dev/null && break
    [ $i = 3 ] && die "the app key did not open"; echo "  That does not open it."
done
for i in 1 2 3; do
    IFS= read -r -s -p "  Passphrase for the UPDATE key: " U; echo
    openssl pkey -in "$K/nolf-update.pem" -passin fd:3 -noout 3<<< "$U" 2>/dev/null && break
    [ $i = 3 ] && die "the update key did not open"; echo "  That does not open it."
done
for n in NOLF-Android NOLF-Controller NOLF-Quest-VR; do
    echo "  Signing $n..."
    "$TOOLS/apksigner" sign --ks "$ROOT/native/android/debug.keystore" --ks-pass pass:android --next-signer --ks "$K/nolf-app.p12" --ks-pass stdin \
        --lineage "$K/lineage" --rotation-min-sdk-version 30 --out "$D/$n.apk" "$D/unsigned/$n.apk" <<< "$A" > /dev/null
    rm -f "$D/$n.apk.idsig"
    "$TOOLS/apksigner" verify --print-certs "$D/$n.apk" | grep -q "$APP" || die "$n is not signed as the released ones are"
done
echo "  Signing the list of updates..."
NOLF_UPDATE_KEY=$K/nolf-update.pem "$ROOT/packaging/update.sh" "$D" "$NOTE" 3<<< "$U" > /dev/null
rm -rf "$D/unsigned"
echo; echo "Done: everything is signed, in $D"
