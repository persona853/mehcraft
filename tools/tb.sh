#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# tb.sh NAME [jvm args...]  stage times on one core with Meh-like (SSE2) graphics. env: MW MH EXTRA_ENV CPJ JV KEEP OPT
unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; N=$1; shift; G=$MEH/game; R=/tmp/run_$N; rm -rf $R; mkdir -p $R/nat; cp ${OPT:-$G/options.txt} $R/options.txt; [ -n "$PACKS" ] && cp -r $PACKS $R/resourcepacks
export SDL_OPENGL_FORCE_SRGB_FRAMEBUFFER=skip DISPLAY=:77 LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_OVERRIDE_CPU_CAPS=sse2 $EXTRA_ENV
pgrep Xvfb >/dev/null || { setsid Xvfb :77 -screen 0 1024x600x24 +extension GLX >/tmp/xvfb.log 2>&1 & sleep 2; }
cd $R; T0=$(date +%s.%N)
taskset -c 0 ${JV:-/usr/lib/jvm/java-25-openjdk-i386/bin/java} -Xmx400m -Xss1M -XX:+UseSerialGC -XX:+UnlockDiagnosticVMOptions -XX:-BytecodeVerificationRemote --enable-native-access=ALL-UNNAMED --sun-misc-unsafe-memory-access=allow --add-exports java.base/jdk.internal.misc=ALL-UNNAMED -Dorg.lwjgl.librarypath=${NAT:-$MEH/out/natives} -Djna.tmpdir=$R/nat -Dio.netty.native.workdir=$R/nat "$@" -cp "${PRE}$MEH/mehpatch.jar:$(sed s,/client.jar,/${CPJ:-client-meh.jar}, $G/cp.txt)" net.minecraft.client.main.Main --username MehTwin --version 26.4.1 --gameDir $R --assetsDir $G/assets --assetIndex 36 --uuid 00000000000000000000000000000000 --accessToken 0 --versionType release --demo --width ${MW:-640} --height ${MH:-360} >> out.log 2>&1 &
P=$!; [ -n "$RN" ] && ( while ! cat /proc/$P/task/*/comm 2>/dev/null | grep -q "Worker-Main"; do sleep 0.3; done; for t in /proc/$P/task/*; do grep -qx "Render thread" $t/comm && renice -n 19 -p ${t##*/}; done ) >/dev/null 2>&1 &
el() { echo "$(date +%s.%N) $T0" | awk '{printf "%.1f",$1-$2}'; }
threads() { for t in /proc/$P/task/*; do n=$(cat $t/comm 2>/dev/null); s=$(sed 's/.*) //' $t/stat 2>/dev/null | awk '{print ($12+$13)/100}'); echo "$s $n"; done | awk '{k=$2; for(i=3;i<=NF;i++)k=k" "$i; a[k]+=$1} END{for(k in a) if(a[k]>0.7) printf "%s=%.1f  ", k, a[k]; print ""}'; }
O="$N:"; for m in "Setting user" "Created window" "${END:-gui.png-atlas}"; do while ! grep -q "$m" out.log 2>/dev/null; do kill -0 $P 2>/dev/null || { echo "$O DIED"; tail -5 out.log | cut -c1-200; exit 1; }; sleep 0.3; done; O="$O $(el)"; [ "$m" = "Created window" ] && W=$(threads); done
E=$(threads); sleep ${LINGER:-8}; import -window root /tmp/$N.png; echo "$O | rss $(awk '/VmHWM/{print int($2/1024)}' /proc/$P/status) MB"; echo "  at window: $W"; echo "  at textures: $E"
if [ -n "$KEEP" ]; then kill -TERM $P; for i in $(seq 60); do kill -0 $P 2>/dev/null || break; sleep 1; done; else kill -9 $P; fi; wait $P 2>/dev/null; true
