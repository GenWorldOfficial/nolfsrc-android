#!/bin/bash
# The installer of No One Lives Forever for Linux and the Steam Deck: puts the
# program and a copy of the player's own game files into one folder, and an entry
# into the applications menu. packaging/linux/make.sh packs it with the program.
#
#   ./NOLF-Linux-Installer.run [--game <your NOLF folder>] [--dir <where to install>] [--yes]
#
# The game folder you point it to is only read.
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
TITLE="No One Lives Forever"
GAME= DIR= YES= ONLY=
while [ $# -gt 0 ]; do
    case $1 in
    --game) GAME=$2; shift 2;;
    --dir) DIR=$2; shift 2;;
    --yes) YES=1; shift;;
    --update) YES=1; ONLY=1; shift;;     # M-P1-43: only the program, for one that is there (--dir)
    *) sed -n '2,8s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"; exit 1;;
    esac
done

# windows where there are some, or this terminal
GUI=
if [ -n "$DISPLAY$WAYLAND_DISPLAY" ] && [ -z "$YES" ]; then
    command -v kdialog >/dev/null && GUI=kdialog
    [ -z "$GUI" ] && command -v zenity >/dev/null && GUI=zenity
fi
say() {
    echo; echo "$1"
    case $GUI in
    kdialog) kdialog --title "$TITLE" --msgbox "$1";;
    zenity) zenity --info --no-markup --width=480 --title="$TITLE" --text="$1" 2>/dev/null;;
    esac
}
fail() {
    echo; echo "Not installed: $1" >&2
    case $GUI in
    kdialog) kdialog --title "$TITLE" --error "$1";;
    zenity) zenity --error --no-markup --width=480 --title="$TITLE" --text="$1" 2>/dev/null;;
    esac
    exit 1
}
ask() {                                 # yes or no
    [ -n "$YES" ] && return 0
    case $GUI in
    kdialog) kdialog --title "$TITLE" --yesno "$1";;
    zenity) zenity --question --no-markup --width=480 --title="$TITLE" --text="$1" 2>/dev/null;;
    *) [ -t 0 ] || return 1; read -r -p "$1 [y/n] " a; [ "${a,,}" = y ] || [ "${a,,}" = yes ];;
    esac
}
folder() {
    case $GUI in
    kdialog) kdialog --title "$1" --getexistingdirectory "$HOME";;
    zenity) zenity --file-selection --directory --title="$1" 2>/dev/null;;
    *) [ -t 0 ] || return 1; read -r -e -p "$1: " d; echo "${d/#\~/$HOME}";;
    esac
}
# the game's main archive is there, in any case, and whole
find_in() { find -L "$1" -maxdepth 1 -iname "$2" "${@:3}" 2>/dev/null | head -1; }
is_game() { [ -n "$(find_in "$1" nolf.rez -size +100M)" ]; }

[ "$(uname -m)" = x86_64 ] || fail "This needs a 64-bit PC."
[ "$(id -u)" = 0 ] && [ -z "$YES" ] && fail "Please run this as your own user, not as root."

: "${DIR:=$HOME/Games/NOLF}"
UPDATE=
if [ -n "$ONLY" ]; then
    [ -f "$DIR/libnolf_engine.so" ] || fail "There is nothing to update in $DIR."
    UPDATE=1 GAME=$DIR
elif is_game "$DIR"; then
    UPDATE=1
    [ -n "$GAME" ] || GAME=$DIR
fi

if [ -z "$GAME" ]; then
    say "This installs an unofficial version of No One Lives Forever.

This add-on is not made by or supported by Monolith Productions, or any of its affiliates and subsidiaries. All rights to the game are reserved to their holders.

You need your own copy of the game (Game of the Year Edition). Next, choose the folder it is installed in: the one with NOLF.REZ in it. It is only read, not changed."
    GAME=$(folder "Your NOLF folder (with NOLF.REZ in it)") || exit 1
    [ -n "$GAME" ] || exit 1
fi
GAME=${GAME%/}
[ -n "$ONLY" ] || is_game "$GAME" || fail "There is no game in this folder:

$GAME

Choose the folder that has NOLF.REZ in it (about 600 MB)."

mkdir -p "$DIR" || fail "Cannot make the folder $DIR"
DIR=$(cd "$DIR" && pwd)
GAME=$(cd "$GAME" && pwd)
case $DIR/ in "$GAME"/?*) fail "Please install somewhere else than inside your game folder.";; esac

# ---- the player's files, once: a copy
if [ "$GAME" != "$DIR" ] && [ -z "$UPDATE" ]; then
    need=$(du -sLk "$GAME" 2>/dev/null | cut -f1); have=$(df -Pk "$DIR" | awk 'NR == 2 { print $4 }')
    [ -n "$need" ] && [ "$have" -lt "$need" ] && fail "There is not enough room in $DIR: about $((need / 1024)) MB are needed."
    echo "Copying the game's files. This takes a minute or two."
    BAR=
    if [ "$GUI" = zenity ]; then
        (while sleep 1; do echo; done | zenity --progress --pulsate --no-cancel --title="$TITLE" \
            --text="Copying the game's files..." 2>/dev/null) & BAR=$!
    elif [ "$GUI" = kdialog ]; then
        kdialog --title "$TITLE" --passivepopup "Copying the game's files. This takes a minute or two." 60 & 
    fi
    ok=1
    while IFS= read -r -d '' f; do
        cp -L --no-preserve=mode "$f" "$DIR/" || ok=
    done < <(find -L "$GAME" -maxdepth 1 -type f \( -iname '*.rez' -o -iname '*.fnt' -o -iname '*.cfg' \
             -o -iname 'nolfcmds.txt' -o -iname 'ltmsg.dll' -o -iname 'lithtech.exe' \) -print0)
    for d in custom movies save; do
        s=$(find_in "$GAME" $d -type d)
        [ -n "$s" ] && { cp -rL --no-preserve=mode "$s" "$DIR/" || ok=; }
    done
    [ -n "$BAR" ] && pkill -P $BAR 2>/dev/null; [ -n "$BAR" ] && kill $BAR 2>/dev/null
    [ -n "$ok" ] || fail "Some of the game's files could not be copied to $DIR."
fi

# ---- the program
for f in nolf libnolf_engine.so libnolf_cshell.so libnolf_object.so libnolf_render.so libSDL2-2.0.so.0 nolf.png NOTICE.txt; do
    cp "$HERE/program/$f" "$DIR/$f.new" || { rm -f "$DIR"/*.new; fail "Cannot write to $DIR."; }
done
chmod +x "$DIR/nolf.new"
for f in nolf libnolf_engine.so libnolf_cshell.so libnolf_object.so libnolf_render.so libSDL2-2.0.so.0 nolf.png NOTICE.txt; do
    mv -f "$DIR/$f.new" "$DIR/$f" || fail "Cannot write to $DIR."
done
[ -z "$ONLY" ] || exit 0

MENU=${XDG_DATA_HOME:-$HOME/.local/share}/applications
mkdir -p "$MENU"
cat > "$MENU/nolf-native.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=No One Lives Forever
Comment=Unofficial build, not made by or supported by Monolith Productions
Exec="$DIR/nolf"
Path=$DIR
Icon=$DIR/nolf.png
Categories=Game;ActionGame;
Terminal=false
StartupWMClass=nolf
EOF
chmod +x "$MENU/nolf-native.desktop"
cat > "$DIR/uninstall.sh" <<EOF
#!/bin/bash
# Takes the program away. The copied game files and your saves stay here:
# delete this folder yourself if you do not want them.
cd "$DIR" || exit 1
rm -f nolf libnolf_engine.so libnolf_cshell.so libnolf_object.so libnolf_render.so libSDL2-2.0.so.0 nolf.png NOTICE.txt
rm -f "$MENU/nolf-native.desktop" uninstall.sh
echo "The program is gone. Your game files and saves are still in $DIR."
EOF
chmod +x "$DIR/uninstall.sh"

STEAM=
if [ -z "$YES" ] && command -v steamos-add-to-steam >/dev/null; then
    if ask "Installed. Add it to Steam, to play it in Gaming Mode?"; then
        steamos-add-to-steam "$MENU/nolf-native.desktop" && STEAM=1
    fi
fi
say "Done. No One Lives Forever is in your applications menu, under Games.

It is installed in $DIR
$([ -n "$STEAM" ] && echo "
In Steam it is under Non-Steam. Go back to Gaming Mode to play it there." || echo "
To play it from Steam: Games > Add a Non-Steam Game, and choose No One Lives Forever.")"
