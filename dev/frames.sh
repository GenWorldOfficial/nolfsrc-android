#!/bin/bash
# frames.sh <name> [start second] [frames a second] [columns] [rows]: a sheet
# of pictures from a recording (record.sh)
. "$(dirname "$0")/env.sh"
ffmpeg -v error -y -ss "${2:-0}" -i "$NOLF_WORK/film/$1.mp4" -vf "fps=${3:-2},scale=480:-1,tile=${4:-4}x${5:-4}" -frames:v 1 "$NOLF_WORK/film/$1.png"
echo "$NOLF_WORK/film/$1.png"
