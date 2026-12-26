#!/bin/bash
# mp.sh -- a multiplayer game between copies on this PC, played by script on
# screens nobody sees.
#
#   MODE=5 PLAYERS=2 dev/mp.sh "<actions>"
#
# MODE is NetGameType (src/modern/p6_mode.h): 1 H.A.R.M. vs. UNITY and 2 deathmatch as
# in the original; 3 to 6 tactical: H.A.R.M. vs. UNITY, deathmatch, last one standing,
# teams; 7 all in turn. PLAYERS is 1 (the host alone: for bots) to 3. The host is
# player 1. The actions are shell, with
#   tap <player> <key> [pause]    hold <player> "<keys>" <seconds>
#   look <player> <right> <down>  fire <player> <seconds>      shot <player> <name>
# HOST has more for the host's command line: HOST="+NetBots 3".
# The pictures end in one sheet, $NOLF_WORK/film/mp.png. With GAME=1 (2, ...) another game
# runs beside the first, with folders and a film of its own (film1).
#
#   MODE=4 PLAYERS=2 dev/mp.sh "fire 1 1; shot 1 a; hold 2 d 1; shot 2 b"
. "$(dirname "$0")/env.sh"
export NOLF_NOMSGBOX=1 NOLF_KEEPFOCUS=1 SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy
OUT=$NOLF_WORK/film${GAME:+$GAME}; PORT=$((27888 + ${GAME:-0})); mkdir -p "$OUT"; rm -f "$OUT"/mp_*.png
at()   { echo ":$((90 + 10 * ${GAME:-0} + $1))"; }
tap()  { DISPLAY=$(at $1) xdotool keydown "$2"; sleep .12; DISPLAY=$(at $1) xdotool keyup "$2"; sleep "${3:-.05}"; }
hold() { local k; for k in $2; do DISPLAY=$(at $1) xdotool keydown "$k"; done; sleep "$3"; for k in $2; do DISPLAY=$(at $1) xdotool keyup "$k"; done; }
look() { DISPLAY=$(at $1) xdotool mousemove_relative -- "$2" "$3"; }
fire() { DISPLAY=$(at $1) xdotool mousedown 1; sleep "$2"; DISPLAY=$(at $1) xdotool mouseup 1; }
shot() { DISPLAY=$(at $1) import -window root -crop 640x480+80+60 +repage "$OUT/mp_$2.png"; }
GAMES=()
run() { # player, more
    local n=$1 d; shift
    d=$(game_dir "mp${GAME:+$GAME-}$n") || exit 1
    screen "$(at $n | tr -d :)" 800x600
    sed -i 's/"NetUsePassword" .*/"NetUsePassword" "0"/' "$d/autoexec.cfg" 2>/dev/null
    [ "$n" = 1 ] && cp "$ROOT/dev/NetHost.txt" "$d/NetHost.txt"
    (cd "$d"; DISPLAY=$(at $n) exec timeout -k 3 "${MAX:-240}" ./nolf "${REZ[@]}" ++windowed 1 ++screenwidth 640 ++screenheight 480 ++bitdepth 32 \
        +DisableMovies 1 "$@" > "$OUT/mp$n.log" 2>&1) & GAMES+=($!)
}
run 1 +NetPlayerName Host +NetUsePassword 0 +NetGameType "${MODE:-4}" +NetRoundTime "${ROUND:-300}" +NetRounds 2 +NetPort $PORT $HOST
sleep 14
# (Multiplayer, Host, and to Launch)
for k in Down Return w1 Down Down Down Return w2; do case $k in w*) sleep "${k#w}" ;; *) DISPLAY=$(at 1) xdotool key $k; sleep .6 ;; esac; done
DISPLAY=$(at 1) xdotool mousemove 585 502 click 1; sleep 13
for n in 2 3; do [ "${PLAYERS:-2}" -ge $n ] && run $n +NetPlayerName "Guest$n" +connect 127.0.0.1:$PORT; done
[ "${PLAYERS:-2}" -gt 1 ] && sleep 24
eval "$1"
for g in "${GAMES[@]}"; do pkill -P $g; kill $g 2>/dev/null; done; wait 2>/dev/null & sleep 2
ls "$OUT"/mp_*.png > /dev/null 2>&1 && montage "$OUT"/mp_*.png -tile 4x -geometry 480x+2+2 "$OUT/mp.png" && echo "$OUT/mp.png"
if grep -i -A9 "crashed" "$OUT"/mp?.log; then exit 1; fi
