#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# scenes.sh NAME [jvm args]: visits a list of places with commands and takes a picture of each
N=$1; shift; export NN=$N; export NOSHOT=1; M=$MEH
sed -e 's#/tmp/rw/Demo_World#/tmp/cw/Demo_World#' -e '/^th > a/,$d' $M/tools/fps.sh > /tmp/sc_$N.sh
cat >> /tmp/sc_$N.sh <<'X'
say() { xdotool key slash; sleep 1.3; xdotool type --delay 12 "$1"; sleep 0.4; xdotool key Return; sleep ${2:-1}; }
shot() { sleep ${2:-2}; import -window root /tmp/sc/$NN-$1.png; echo "$1 $(command grep -a 'mehfast\] fps' out.log | tail -1 | sed 's/.*fps/fps/')" >> /tmp/sc/$NN.txt; }
say "gamerule advance_time false"; say "gamerule spawn_mobs false"; say "kill @e[type=!player]"; say "gamemode creative"; say "effect clear @s"; say "time set noon"
while IFS='|' read -r n w c; do IFS=';' read -ra cs <<< "$c"; for q in "${cs[@]}"; do case "$q" in size:*) W=$(xdotool getactivewindow 2>/dev/null || xdotool search --name Minecraft | tail -1); S=${q#size:}; xdotool windowmove $W 0 0; xdotool windowsize $W ${S%x*} ${S#*x}; sleep 2;; key:*) xdotool key ${q#key:}; sleep 1;; *) say "$q";; esac; done; shot $n $w; done < /tmp/scenes.txt
kill -9 $P
X
mkdir -p /tmp/sc; rm -f /tmp/sc/$N*; NN=$N XJ=$M/mehjit.jar: JV=$M/jre-mini/bin/java BX=620 BY=410 SET=3 OPTS="maxFps:30" NN=$N bash /tmp/sc_$N.sh $N "$@" -Dmeh.land=$M/land/libmehland.so
