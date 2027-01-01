#!/bin/bash
# update.sh <folder with a release's files> ["what is new, in one line"]
#   makes NOLF-Update.txt there, which the game's updater reads (M-P1-43,
#   native/plat/nolfplat_update.cpp). It goes on the release's page with the
#   files it names, under the tag native-<version>, as the latest release.
#   Signed with the update key, NOLF_UPDATE_KEY; its passphrase comes in as file 3.
#   sign.sh does this, and asks for it.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd); D=$(cd "$1" && pwd); NOTE=$2
: "${NOLF_UPDATE_KEY:?}"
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
openssl dgst -sha256 -sign "$NOLF_UPDATE_KEY" -passin fd:3 -out "$T/sig" "$T/list"
# it has to be the key the game knows
{
    echo "-----BEGIN PUBLIC KEY-----"
    { printf 30820222300d06092a864886f70d01010105000382020f003082020a0282020100; grep -o '"[0-9a-f]*"' "$ROOT/native/plat/update_key.h" | tr -d '"\n'; printf 0203010001; } | xxd -r -p | base64
    echo "-----END PUBLIC KEY-----"
} > "$T/public"
openssl dgst -sha256 -verify "$T/public" -signature "$T/sig" "$T/list" > /dev/null || { echo "This is not the key in update_key.h"; exit 1; }
{ cat "$T/list"; echo "signature $(xxd -p -c 2000 "$T/sig")"; } > "$D/NOLF-Update.txt"
cat "$T/list"
