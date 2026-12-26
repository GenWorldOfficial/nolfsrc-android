#!/bin/bash
# record.sh -- plays by script on a screen nobody sees, and films it.
#
#   dev/record.sh <name> "<console variables>" "<actions>"
#   dev/frames.sh <name> [start second] [frames a second] [columns] [rows]
#
# The actions are shell, with these to help:
#   say <text>          into the console line (T): cheats
#   look <right> <down> the mouse                 tap <key> [pause after]
#   hold "<keys>" <seconds>                       fire <seconds>
# LEV: the level (M01S02). MORTAL=1: no mpgod. WEAP: the weapon's number key.
#
#   dev/record.sh dive "+ThirdPerson 1" "hold w 1; xdotool keydown w; tap space; tap c; sleep 2"
. "$(dirname "$0")/env.sh"
NAME=${1:?name}; D=$(game_dir test) || exit 1
screen 87 1280x720; export DISPLAY=:87
OUT=$NOLF_WORK/film; mkdir -p "$OUT"; cd "$D" || exit 1
NOLF_NOMSGBOX=1 SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy timeout -k 3 "${MAX:-120}" ./nolf "${REZ[@]}" ++windowed 1 ++screenwidth 960 ++screenheight 540 \
    ++bitdepth 32 +DisableMovies 1 $2 +runworld "Worlds\\${LEV:-M01S02}" > "$OUT/$NAME.log" 2>&1 & GAME=$!
sleep "${LOAD:-17}"; for i in 1 2 3; do xdotool key space; sleep 1; done
say()  { xdotool key t; sleep .6; xdotool type --delay 60 "$1"; xdotool key Return; sleep .8; }
look() { xdotool mousemove_relative -- "$1" "$2"; }
tap()  { xdotool keydown "$1"; sleep .11; xdotool keyup "$1"; sleep "${2:-.05}"; }
hold() { local k; for k in $1; do xdotool keydown "$k"; done; sleep "$2"; for k in $1; do xdotool keyup "$k"; done; }
fire() { xdotool mousedown 1; sleep "$1"; xdotool mouseup 1; }
[ -z "$MORTAL" ] && say mpgod; say mpsanta; xdotool key "${WEAP:-2}"; sleep 1.5
ffmpeg -y -loglevel error -f x11grab -framerate 15 -video_size 960x540 -i :87+160,90 -t 90 -c:v libx264 -preset ultrafast "$OUT/$NAME.mp4" & FILM=$!
sleep 1; eval "$3"
kill -INT $FILM; wait $FILM 2>/dev/null; pkill -P $GAME -x nolf; kill $GAME 2>/dev/null; wait $GAME 2>/dev/null
if grep -i -A9 "crashed" "$OUT/$NAME.log"; then exit 1; fi
echo "$OUT/$NAME.mp4"
