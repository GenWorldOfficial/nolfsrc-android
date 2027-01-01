#!/bin/bash
# keys.sh -- the two keys of a release, each in a file of its own under a passphrase
# of its own, which is typed here and written nowhere:
#   nolf-app.p12     signs the apps (and lineage, which is no secret)
#   nolf-update.pem  signs the list the updater reads (native/plat/update_key.h)
#
#   packaging/keys.sh make <old key's folder> <new folder>   once: the app key as it was under a new
#                                                            passphrase, and a new update key
#   packaging/keys.sh check <folder>                         both open, and are the right ones
#   packaging/keys.sh backup <folder> <stick's folder>       a copy, compared and opened there
#
# The folder for "make" has nolf-release.jks, lineage and the file *ord.txt with what opens it.
set -e
umask 077
APP=${NOLF_APP_CERT:-d7f3b946156586f4298527a2c72b6377ef9865fe25f1778e1ff2a659a978d345}
ROUNDS=1000000
die() { echo; echo "STOPPED: $1"; exit 1; }
ask() { # into $REPLY
    IFS= read -r -s -p "$1: " REPLY || die "nothing was typed"; echo
}
new() { # $1: what for
    while :; do
        ask "  New passphrase for the $1"; local a=$REPLY
        [ ${#a} -ge 16 ] || { echo "  Too short: at least 16 characters. Four or five random words are good."; continue; }
        case $a in *[!\ -~]*) echo "  Only plain letters, digits, spaces and signs, please."; continue;; esac
        [ "$a" != "$FIRST" ] || { echo "  It has to be another one than the first."; continue; }
        ask "  The same again"
        [ "$a" = "$REPLY" ] && return
        echo "  Those were not the same."
    done
}
cert() { openssl x509 -noout -fingerprint -sha256 | cut -d= -f2 | tr -d : | tr A-F a-f; }
app_cert() { openssl pkcs12 -in "$1/nolf-app.p12" -passin fd:3 -nokeys 3<<< "$2" 2>/dev/null | cert; }
app_key() { # the key in it is the certificate's
    [ "$(openssl pkcs12 -in "$1/nolf-app.p12" -passin fd:3 -nocerts -nodes 3<<< "$2" 2>/dev/null | openssl pkey -pubout 2>/dev/null)" = \
      "$(openssl pkcs12 -in "$1/nolf-app.p12" -passin fd:3 -nokeys 3<<< "$2" 2>/dev/null | openssl x509 -noout -pubkey)" ]
}
update_mod() { openssl rsa -in "$1/nolf-update.pem" -passin fd:3 -noout -modulus 3<<< "$2" 2>/dev/null | cut -d= -f2 | tr A-F a-f; }
check() {
    local i
    for i in 1 2 3; do
        ask "  Passphrase for the APP key"
        [ "$(app_cert "$1" "$REPLY")" = "$APP" ] && app_key "$1" "$REPLY" && break
        [ $i = 3 ] && die "the app key did not open"; echo "  That does not open it."
    done
    echo "  The app key opens, and is the right one."
    for i in 1 2 3; do
        ask "  Passphrase for the UPDATE key"
        local m; m=$(update_mod "$1" "$REPLY")
        [ ${#m} = 1024 ] && [ "$m" = "$(cat "$1/update-key-public.txt")" ] && break
        [ $i = 3 ] && die "the update key did not open"; echo "  That does not open it."
    done
    echo "  The update key opens, and is the right one."
}

case $1 in
make)
    O=$2 D=$3; P=$(ls "$O"/*ord.txt); [ -f "$O/nolf-release.jks" ] || die "the old key is not there"
    [ ! -e "$D/nolf-app.p12" ] && [ ! -e "$D/nolf-update.pem" ] || die "there are keys in $D already"
    mkdir -p "$D"
    [ "$(openssl pkcs12 -in "$O/nolf-release.jks" -passin "file:$P" -nokeys 2>/dev/null | cert)" = "$APP" ] || die "this is not the key of the released apps"
    echo "You choose two passphrases now. Put both into your passphrase manager BEFORE you go on:"
    echo "nobody can open the keys without them, and nothing you type is shown or saved."
    echo
    echo "1. The APP key. It signs the Android and Quest apps."
    FIRST=; new "APP key"; FIRST=$REPLY
    openssl pkcs12 -in "$O/nolf-release.jks" -passin "file:$P" -nodes 2>/dev/null |
        openssl pkcs12 -export -name nolf -keypbe AES-256-CBC -certpbe AES-256-CBC -macalg sha256 -iter $ROUNDS -maciter \
            -passout fd:3 -out "$D/nolf-app.p12" 3<<< "$FIRST"
    cp "$O/lineage" "$D/lineage"
    [ "$(app_cert "$D" "$FIRST")" = "$APP" ] && app_key "$D" "$FIRST" || die "the new file does not open"
    echo
    echo "2. The UPDATE key. It signs what the game's updater believes."
    new "UPDATE key"; SECOND=$REPLY
    echo "  Making it..."
    openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:4096 2>/dev/null |
        openssl pkcs8 -topk8 -v2 aes-256-cbc -v2prf hmacWithSHA256 -iter $ROUNDS -passout fd:3 -out "$D/nolf-update.pem" 3<<< "$SECOND"
    update_mod "$D" "$SECOND" | tr -d '\n' > "$D/update-key-public.txt"
    [ "$(wc -c < "$D/update-key-public.txt")" = 1024 ] || die "the new key does not open"
    cat > "$D/README.txt" <<'E'
NOLF release keys
nolf-app.p12           signs the Android and Quest apps. Has a passphrase.
nolf-update.pem        signs the list of updates. Has another passphrase.
lineage                goes with the app key. Not secret.
update-key-public.txt  the public half of the update key. Not secret.
Lost keys or passphrases cannot be made again: no more updates for those who have the game.
Keep copies of this folder on two USB sticks in different places. Never put the passphrases in here.
E
    echo; echo "Done: both keys are made, and were opened once to try them." ;;
check) check "$2"; echo; echo "Both keys are good." ;;
backup)
    [ -d "$3" ] || die "$3 is not there"
    T=$3/NOLF-Keys; mkdir -p "$T"
    for f in nolf-app.p12 nolf-update.pem lineage update-key-public.txt README.txt; do
        cp "$2/$f" "$T/$f"; cmp "$2/$f" "$T/$f" || die "$f is not the same there"
    done
    sync; echo "Copied. Now they are opened from there:"; check "$T"; echo; echo "This copy is good: $3" ;;
*) sed -n '2,13s/^# \{0,1\}//p' "$0"; exit 1 ;;
esac
