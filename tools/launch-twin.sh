#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# usage: launch-twin.sh SECONDS HEAP [extra jvm args]   (twin test, demo mode, no login)
unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS
G=$MEH/game; S=$1; H=$2; shift 2; R=/tmp/run; mkdir -p $R/logs $R/nat
[ -f $R/options.txt ] || cp $G/options.txt $R/ 2>/dev/null
export SDL_OPENGL_FORCE_SRGB_FRAMEBUFFER=skip DISPLAY=:77 LIBGL_ALWAYS_SOFTWARE=1
pgrep Xvfb >/dev/null || { Xvfb :77 -screen 0 1024x600x24 +extension GLX >/tmp/xvfb.log 2>&1 & sleep 2; }
cd $R; rm -f shot*.png
timeout $S taskset -c 0 /usr/lib/jvm/java-25-openjdk-i386/bin/java -Xmx$H -Xss1M -XX:+UseSerialGC --enable-native-access=ALL-UNNAMED --sun-misc-unsafe-memory-access=allow --add-exports java.base/jdk.internal.misc=ALL-UNNAMED -Dorg.lwjgl.librarypath=$MEH/out/natives -Djna.tmpdir=$R/nat -Dio.netty.native.workdir=$R/nat "$@" -cp "$MEH/mehpatch.jar:$(sed s,/client.jar,/client-meh.jar, $G/cp.txt)" net.minecraft.client.main.Main --username MehTwin --version 26.4.1 --gameDir $R --assetsDir $G/assets --assetIndex 36 --uuid 00000000000000000000000000000000 --accessToken 0 --versionType release --demo --width ${MW:-640} --height ${MH:-360} >> out.log 2>&1 &
P=$!; T0=$(date +%s)
while kill -0 $P 2>/dev/null; do sleep 3; t=$(( $(date +%s)-T0 )); import -window root shot$(printf %03d $t).png 2>/dev/null; J=$(pgrep -f 'client.main.Main' | tail -1); echo "$t s $(grep -h VmRSS /proc/$J/status 2>/dev/null) $(stat -c %s shot$(printf %03d $t).png)"; done > mem.log
wait $P; echo "exit $?"; tail -${LINES_OUT:-60} out.log | cut -c1-260; echo; awk 'NR%3==1' mem.log | tail -20; ls crash-reports hs_err* 2>/dev/null
