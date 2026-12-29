#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# genworld.sh: lets normal 64-bit Java make the demo world, so Meh doesn't have to
export DISPLAY=:78 SDL_OPENGL_FORCE_SRGB_FRAMEBUFFER=skip LIBGL_ALWAYS_SOFTWARE=1; unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; G=$MEH/game; F=$MEH/fast; R=/tmp/gen; rm -rf $R; mkdir -p $R/nat; sed 's/^renderDistance:.*/renderDistance:12/; s/^maxFps:.*/maxFps:10/' $MEH/pkg2/mehcraft-game/options-low.txt > $R/options.txt; cd $R
pgrep -f 'Xvfb :78' >/dev/null || { setsid Xvfb :78 -screen 0 1024x600x24 +extension GLX >/dev/null 2>&1 & sleep 2; }
taskset -c 1 /usr/lib/jvm/java-25-openjdk-amd64/bin/java -Xmx3g -XX:+UseSerialGC --enable-native-access=ALL-UNNAMED --sun-misc-unsafe-memory-access=allow -Dorg.lwjgl.system.SharedLibraryExtractPath=/tmp/lx -cp "$F/mehfast.jar:$F/mehgame.jar:$(sed s,/client.jar,/client-meh.jar, $G/cp.txt)" net.minecraft.client.main.Main --username Meh --version 26.4.1 --gameDir $R --assetsDir $G/assets --assetIndex 36 --uuid 00000000000000000000000000000000 --accessToken 0 --versionType release --demo --width 640 --height 360 > out.log 2>&1 &
P=$!; echo $P > pid; while ! command grep -aq "TITLE SCREEN" out.log; do sleep 1; done; sleep 4; xdotool mousemove 512 268; sleep 1; xdotool mousemove_relative 2 1; sleep .5; xdotool click 1
while ! command grep -aq "joined the game" out.log; do kill -0 $P || exit 1; sleep 2; done; echo joined; sleep ${S:-300}; import -window root w.png; kill -TERM $P; wait $P; echo code $?; du -sh saves/*
