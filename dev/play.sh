#!/bin/bash
# play.sh -- the newest test build in a window, to play.
#   dev/play.sh                                   the menu
#   dev/play.sh +runworld 'Worlds\M01S02'         straight into a level
. "$(dirname "$0")/env.sh"
D=$(game_dir play) || exit 1
cd "$D" && exec ./nolf "${REZ[@]}" ++windowed 1 ++screenwidth "${W:-1280}" ++screenheight "${H:-720}" ++bitdepth 32 +DisableMovies 1 "$@"
