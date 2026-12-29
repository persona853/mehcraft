#!/bin/bash
# get-game.sh: your own copy of Minecraft from Mojang, into game/, ready for the other scripts. Never share that folder
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
set -e; cd "$MEH"; python3 -I pkg2/mehcraft-game/get.py game; echo
[ -f game/client-meh.jar ] || python3 -I pkg2/mehcraft-game/strip.py game/client.jar game/client-meh.jar
# the test scripts want full paths in the list of files
tr ':' '\n' < game/cp.txt | sed "s,^\([^/]\),$MEH/game/\1," | paste -sd: > game/cp.new; mv game/cp.new game/cp.txt; echo "the game is ready"
