#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# fps.sh NAME: 32-bit twin on one core, inside the world with the popup closed: frames per second by counting, thread use. env OPTS="k:v k:v" X64=1 for stacks
unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; M=$MEH; G=$M/game; F=$M/fast; N=$1; shift; R=/tmp/fps_$N; rm -rf $R; mkdir -p $R/nat $R/saves; cp -r /tmp/rw/Demo_World $R/saves/; cp $M/pkg2/mehcraft-game/options-low.txt $R/options.txt
for o in $OPTS; do k=${o%%:*}; sed -i "/^$k:/d" $R/options.txt; echo "$o" >> $R/options.txt; done
export SDL_OPENGL_FORCE_SRGB_FRAMEBUFFER=skip DISPLAY=:77 LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_OVERRIDE_CPU_CAPS=sse2
pgrep -f 'Xvfb :77' >/dev/null || { setsid Xvfb :77 -screen 0 1024x600x24 +extension GLX >/dev/null 2>&1 & sleep 2; }
cd $R; MP=$XJ$M/mehpatch.jar:; L=-Dorg.lwjgl.librarypath=$M/out/natives; J=${JV:-/usr/lib/jvm/java-25-openjdk-i386/bin/java}; [ -n "$X64" ] && { MP=; L="-Dorg.lwjgl.system.SharedLibraryExtractPath=/tmp/lx -Xint"; J=/usr/lib/jvm/java-25-openjdk-amd64/bin/java; }
taskset -c 0 $J -Xmx320m -Xss1M -XX:+UseSerialGC -XX:+UnlockDiagnosticVMOptions -XX:-BytecodeVerificationRemote --enable-native-access=ALL-UNNAMED --sun-misc-unsafe-memory-access=allow --add-exports java.base/jdk.internal.misc=ALL-UNNAMED -Dorg.lwjgl.util.NoChecks=true $L -Djna.tmpdir=$R/nat -Dio.netty.native.workdir=$R/nat -Dmeh.stats=true "$@" -cp "$MP$F/mehfast.jar:$F/mehgame.jar:$(sed s,/client.jar,/client-meh.jar, $G/cp.txt)" net.minecraft.client.main.Main --username Meh --version 26.4.1 --gameDir $R --assetsDir $G/assets --assetIndex 36 --uuid 00000000000000000000000000000000 --accessToken 0 --versionType release --demo --width ${MW:-640} --height ${MH:-360} > out.log 2>&1 &
P=$!; trap "kill -9 $P 2>/dev/null" EXIT; w() { for i in $(seq 240); do command grep -q "$1" out.log && return; kill -0 $P 2>/dev/null || { tail -5 out.log; exit 1; }; sleep 1; done; echo "never: $1"; exit 1; }
w "TITLE SCREEN"; sleep 3; xdotool mousemove 512 268; sleep 1; xdotool mousemove_relative 2 1; sleep .5; xdotool click 1; w "joined the game"; sleep 25; xdotool mousemove ${BX:-590} ${BY:-354}; sleep 1; xdotool click 1; sleep ${SET:-25}
th() { for t in /proc/$P/task/*; do echo "$(sed 's/.*) //' $t/stat 2>/dev/null | awk '{print $12+$13}') ${t##*/} $(tr ' ' _ < $t/comm)"; done; }
th > a; command grep -c . out.log >/dev/null; [ -n "$X64" ] && for i in $(seq 60); do kill -3 $P; sleep 0.5; done || sleep 30; th > b; import -window root w.png
echo "$N: $(command grep -a 'mehfast\] fps' out.log | tail -5 | sed "s/.*\] fps/fps/" | tr '\n' ';')"; awk 'NR==FNR{a[$2]=$1;next}{d[$3]+=($1-a[$2])}END{for(k in d)if(d[k]>40)printf "%s=%.1fs ",k,d[k]/100;print ""}' a b
