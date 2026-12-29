#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# wb.sh NAME [jvm args]: 32-bit twin, one core: menu, click Play Demo World, time to joined + first chunks. env: ARCH PRE JV XMX OPT DIR(reuse run dir) LIM
unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; N=$1; shift; G=$MEH/game; R=${DIR:-/tmp/wb_$N}; [ -n "$DIR" ] || rm -rf $R; mkdir -p $R/nat; cp ${OPT:-$MEH/pkg2/mehcraft-game/options-low.txt} $R/options.txt
export SDL_OPENGL_FORCE_SRGB_FRAMEBUFFER=skip DISPLAY=:77 LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_OVERRIDE_CPU_CAPS=sse2
pgrep Xvfb >/dev/null || { setsid Xvfb :77 -screen 0 1024x600x24 +extension GLX >/tmp/xvfb.log 2>&1 & sleep 2; }
[ -n "$WORLD" ] && mkdir -p $R/saves && rm -rf $R/saves/* && cp -r "$WORLD" $R/saves/; cd $R; : > out.log; rm -rf crash-reports
F=$MEH/fast; JAVA=${JV:-/usr/lib/jvm/java-25-openjdk-i386/bin/java}
taskset -c 0 $JAVA -Xmx${XMX:-400m} -Xss1M -XX:+UseSerialGC -XX:+UnlockDiagnosticVMOptions -XX:-BytecodeVerificationRemote --enable-native-access=ALL-UNNAMED --sun-misc-unsafe-memory-access=allow --add-exports java.base/jdk.internal.misc=ALL-UNNAMED -Dorg.lwjgl.util.NoChecks=true -Dorg.lwjgl.librarypath=$MEH/out/natives -Djna.tmpdir=$R/nat -Dio.netty.native.workdir=$R/nat "$@" -cp "$MEH/mehpatch.jar:$F/mehfast.jar:$F/mehgame.jar:$(sed s,/client.jar,/client-meh.jar, $G/cp.txt)" net.minecraft.client.main.Main --username MehTwin --version 26.4.1 --gameDir $R --assetsDir $G/assets --assetIndex 36 --uuid 00000000000000000000000000000000 --accessToken 0 --versionType release --demo --width 640 --height 360 > >(python3 -u -c '
import sys,time
t=time.time()
for l in sys.stdin: sys.stdout.write("%7.1f %s"%(time.time()-t,l)); sys.stdout.flush()' > out.log) 2>&1 &
P=$!; echo $P > pid
( while ! cat /proc/$P/task/*/comm 2>/dev/null | grep -q Worker-Main; do sleep 0.3; done; for t in /proc/$P/task/*; do grep -qx "Render thread" $t/comm && renice -n 19 -p ${t##*/}; done ) >/dev/null 2>&1 &
threads() { for t in /proc/$P/task/*; do n=$(cat $t/comm 2>/dev/null); s=$(sed 's/.*) //' $t/stat 2>/dev/null | awk '{print ($12+$13)/100}'); echo "$s $n"; done | awk '{k=$2; for(i=3;i<=NF;i++)k=k" "$i; a[k]+=$1} END{for(k in a) if(a[k]>0.7) printf "%s=%.1f  ", k, a[k]; print ""}'; }
while ! grep -q "TITLE SCREEN" out.log; do kill -0 $P 2>/dev/null || { tail -5 out.log; exit 1; }; sleep 0.3; done; sleep 4; import -window root m.png
eval $(xdotool search --name "Minecraft" getwindowgeometry --shell 2>/dev/null | head -5); X=192; Y=120
xdotool mousemove $((X+${CX:-320})) $((Y+${CY:-148})); sleep 1; xdotool mousemove_relative 2 1; sleep 0.5; xdotool click 1; C=$(awk "BEGIN{print $(date +%s.%N)}"); echo "$(date +%s) click; menu threads: $(threads)"
T0=$(date +%s)
for i in $(seq ${LIM:-540}); do kill -0 $P 2>/dev/null || { echo DIED; break; }; grep -qE "joined the game|Failed to load datapacks|data ?packs?, can" out.log && break; sleep 1; done
for t in /proc/$P/task/*; do renice -n 19 -p ${t##*/}; done >/dev/null 2>&1; echo "joined after $(($(date +%s)-T0)) s"; threads; sleep ${S:-20}; import -window root w.png; echo "rss peak $(awk '/VmHWM/{print int($2/1024)}' /proc/$P/status 2>/dev/null)"; threads
if [ -n "$KEEP" ]; then T1=$(date +%s); kill -TERM $P; for i in $(seq 120); do kill -0 $P 2>/dev/null || break; sleep 1; done; echo "exit took $(($(date +%s)-T1))"; else kill -9 $P; fi
