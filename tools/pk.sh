#!/bin/bash
# pk.sh: runs the package like Meh does, clicks Play, waits, quits
export DISPLAY=:77 GALLIUM_OVERRIDE_CPU_CAPS=sse2; unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS
cd /tmp; taskset -c 0 sh /tmp/pk/mehcraft-game/start.sh > /tmp/pk.txt 2>&1 & Q=$!
O=/tmp/pk/mehcraft-game/game/run/out.log; while ! command grep -q "TITLE SCREEN" /tmp/pk.txt; do kill -0 $Q || { cat /tmp/pk.txt; exit; }; sleep 1; done; sleep 4
xdotool mousemove 512 268; sleep 1; xdotool mousemove_relative 2 1; sleep .5; xdotool click 1
for i in $(seq 260); do command grep -qE "joined the game|Failed to load data" $O && break; sleep 1; done; sleep ${S:-25}; import -window root /tmp/pk.png; free -m | sed -n 2p
P=$(pgrep -f 'gameDir /tmp/pk/' | head -1); awk '/VmHWM|RssAnon|RssFile/{print $1,int($2/1024)}' /proc/$P/status; [ -n "$EXTRA" ] && eval "$EXTRA"; kill -TERM $P; wait $Q; cat /tmp/pk.txt
