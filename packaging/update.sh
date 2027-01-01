#!/bin/bash
# update.sh <folder with a release's files> ["what is new, in one line"]
#   makes NOLF-Update.txt there, which the game's updater reads (M-P1-43,
#   native/plat/nolfplat_update.cpp). It goes on the release's page with the
#   files it names, under the tag native-<version>, as the latest release.
#   Signed with the release key: NOLF_KEYSTORE, and the file NOLF_KEYSTORE_PASS.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd); D=$(cd "$1" && pwd); NOTE=$2
: "${NOLF_KEYSTORE:?}" "${NOLF_KEYSTORE_PASS:?}"
ONLINE=$(sed -n 's/^#define P6_ONLINE_VERSION[^"]*"\([0-9.]*\)".*/\1/p' "$ROOT/src/game/Shared/ClientServerShared.h")
[ -n "$ONLINE" ] || { echo "No P6_ONLINE_VERSION"; exit 1; }
case $NOTE in *[!\ -~]*) echo "The line has something in it that is not ASCII"; exit 1;; esac
T=$(mktemp -d); chmod 700 "$T"; trap 'rm -rf "$T"' EXIT
{
    echo "NOLF update 1"
    echo "version $(cat "$ROOT/VERSION")"
    echo "online $ONLINE"
    [ -z "$NOTE" ] || echo "note $NOTE"
    while read -r s f; do
        [ -f "$D/$f" ] || { echo "Not there: $f" >&2; exit 1; }
        echo "file $s $f $(stat -c %s "$D/$f") $(sha256sum "$D/$f" | cut -d' ' -f1)"
    done <<< "windows NOLF-Windows-Setup.exe
linux NOLF-Linux-Installer.run
android NOLF-Android.apk
quest NOLF-Quest-VR.apk"
} > "$T/list"
openssl pkcs12 -in "$NOLF_KEYSTORE" -passin "file:$NOLF_KEYSTORE_PASS" -nocerts -nodes 2>/dev/null |
    openssl dgst -sha256 -sign /dev/stdin -out "$T/sig" "$T/list"
# it has to be the key the game knows
M=$(openssl pkcs12 -in "$NOLF_KEYSTORE" -passin "file:$NOLF_KEYSTORE_PASS" -nokeys 2>/dev/null | openssl x509 -noout -modulus | cut -d= -f2 | tr A-F a-f)
grep -q "$M" <(tr -d '\n "\\' < "$ROOT/native/plat/update_key.h") || { echo "This is not the key in update_key.h"; exit 1; }
{ cat "$T/list"; echo "signature $(xxd -p -c 2000 "$T/sig")"; } > "$D/NOLF-Update.txt"
cat "$T/list"
