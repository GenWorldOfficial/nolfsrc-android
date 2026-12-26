#!/bin/bash
# check_links.sh <build folder> -- after a build: is anything of our own missing?
#
# What the game's code calls and nobody defines gets a stub that ends the game
# when it is called (native/emit/README.md): right for what is left of the
# original, but a function of src/modern in there means a file that was not
# built, and a plat_ function that the bridge does not hand on.
cd "$(dirname "$0")/../.." || exit 1
ls "$1"/link/object/report.txt > /dev/null || exit 1
BAD=$(cat "$1"/link/*/report.txt | grep -oE '^ *\$P[0-9][A-Za-z0-9]*_[A-Za-z0-9]+' | tr -d ' $' | sort -u)
for f in $(cat "$1"/link/*/report.txt | grep -oE '^ *plat_[A-Za-z0-9]+' | tr -d ' ' | sort -u); do
    grep -q "IMPORT($f)" native/host/bridge_*.cpp || BAD="$BAD $f"
done
[ -z "${BAD// /}" ] && exit 0
echo "error: called, but not in the build:" $BAD
echo "error: (a new file: run cmake again; a plat_ function: IMPORT() in native/host/bridge_plat.cpp)"
exit 1
