#!/bin/bash
# build-fast.sh: compiles the helper and the patcher, and makes your own changed game (fast/mehgame.jar, never share that one)
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
cd "$MEH/fast" || exit 1; unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; J=$(dirname "$(readlink -f "$(command -v javac)")")
[ -f ../game/client-meh.jar ] && [ -f ../game/cp.txt ] || { echo "the game is not here yet, run tools/get-game.sh first"; exit 1; }
# cp.txt lists the game's files, with full paths or starting from the game folder
CP=$(tr ':' '\n' < ../game/cp.txt | sed -e 's,client\.jar$,client-meh.jar,' -e "s,^\([^/]\),$MEH/game/\1," | paste -sd:)
rm -rf cls tool mehfast.jar mehgame.jar; mkdir -p cls tool; set -e -o pipefail
bad() { rm -f mehfast.jar mehgame.jar mehgame.jar.tmp; echo "that did not work, nothing was made"; }; trap bad ERR
"$J/javac" -nowarn -proc:none -cp "$CP" -d cls src/meh/*.java 2>&1 | { grep -v "^Note" || true; }
"$J/javac" -nowarn -d tool src/MehPatch.java
"$J/jar" --create --file mehfast.jar -C cls .
"$J/java" -cp tool MehPatch ../game/client-meh.jar mehgame.jar "$CP"
