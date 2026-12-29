#!/bin/sh
# MEHCRAFT: starts Minecraft Java 26.4.1 on 32-bit x86. Everything stays in this folder.
#   sh start.sh          the fast way: the menu first, everything else when you open a world
#   sh start.sh normal   the game loads like it always does (slow)
cd "$(dirname "$0")" || exit 1
# full.sh comes in here with the player's name and sign-in. Everybody else plays the demo.
if [ "$1" = full ]; then shift; [ $# -ge 6 ] || exit 1; WHO=full; else WHO=demo; fi
HERE=$PWD; G=$HERE/game; mkdir -p "$G/run/tmp"
JAVA=${MEHJAVA:-/usr/lib/jvm/java-25-openjdk-i386/bin/java}
[ -x "$JAVA" ] || { echo "Java 25 is missing: sudo apt install openjdk-25-jre-headless"; exit 1; }
# The game itself runs on Meh's own Java: Java 24 with a real compiler for 32-bit processors (Java 25 doesn't have one).
#   OLDJAVA=1 sh start.sh   uses the slow system Java instead
R=https://github.com/persona853/mehcraft/raw/main; RUN=$JAVA; EXTRA=; KIND=fast; LIST=classes.gz; WANT=$(cat java.sum 2>/dev/null)
if [ -z "$OLDJAVA" ] && [ "$1" != normal ] && [ -n "$WANT" ]; then
  if [ "$(cat java/id 2>/dev/null)" != "$WANT" ]; then
    echo "[0] Getting the fast Java (20 MB, once)"
    if wget -q -O java.txz "$R/java.txz" && [ "$(sha256sum java.txz | cut -c1-16)" = "$WANT" ]; then
      rm -rf java java.new; mkdir java.new && python3 -I -c 'import tarfile; tarfile.open("java.txz").extractall("java.new", filter="data")' && java.new/jre-mini/bin/java -version >/dev/null 2>&1 && mv java.new/jre-mini java && sync && echo "$WANT" > java/id && sync
    fi; rm -rf java.new java.txz
  fi
  if [ "$(cat java/id 2>/dev/null)" = "$WANT" ]; then RUN=$HERE/java/bin/java; EXTRA=$HERE/mehjit.jar:; KIND=jit; LIST=classes24.gz; echo "    Using the fast Java"
  else echo "    The fast Java is not there, using the slow one"; fi
fi
if [ ! -f "$G/ready" ]; then
  echo "[1] Getting Minecraft from Mojang (about 200 MB, only the first time)"
  python3 -I get.py "$G" || exit 1
  echo "[2] Preparing it for Meh"
  python3 -I strip.py "$G/client.jar" "$G/client-meh.tmp" && mv "$G/client-meh.tmp" "$G/client-meh.jar" || exit 1
  cp options-low.txt "$G/run/options.txt"; sync; touch "$G/ready"; sync
fi
cd "$G" || exit 1
CP=$(sed "s#^#$G/#; s#:#:$G/#g" cp.txt)
if [ "$1" = normal ]; then FULL=1; A=$G/normal.jsa; [ -s "$G/meh.jsa" ] && mv "$G/meh.jsa" "$A"
else
  FULL=; A=$G/$KIND.jsa
  V=$(cat "$HERE/mehtool.jar" "$HERE/mehfast.jar" | cksum)   # not the file dates: Meh's clock is often wrong
  if [ ! -s mehgame.jar ] || [ "$V" != "$(cat mehgame.id 2>/dev/null)" ]; then
    echo "[2] Teaching your copy of the game to load the menu first (once, a minute or two)"
    rm -f "$G/fast.jsa" "$G/jit.jsa"; "$JAVA" -jar "$HERE/mehtool.jar" client-meh.jar mehgame.jar "$CP" || { echo "that did not work, try: sh mehcraft-game/start.sh normal"; exit 1; }
    echo "$V" > mehgame.id; sync
  fi
  CP="$HERE/mehfast.jar:$G/mehgame.jar:$CP"
fi
if [ -z "$FULL" ] && [ ! -f run/looks-3 ] && [ -f run/options.txt ]; then   # once: change them back in Options if you like
  for o in maxFps:30 vignette:false improvedFog:false cutoutLeaves:false chunkSectionFadeInTime:0.0 bobView:false attackIndicator:0; do sed -i "/^${o%%:*}:/d" run/options.txt; echo "$o" >> run/options.txt; done; touch run/looks-3
fi
if [ -z "$FULL" ] && [ ! -f run/looks-4 ] && [ -f run/options.txt ]; then sed -i "s/^maxFps:30$/maxFps:40/" run/options.txt; touch run/looks-4; fi
if [ -z "$FULL" ] && [ -f run/looks-5 ] && [ -f run/options.txt ]; then sed -i "s/^maxFps:60$/maxFps:40/" run/options.txt; rm -f run/looks-5; fi   # 60 was a short try
# SIXTY=1: no limit instead of 40 pictures per second. SIXTY=2: the same in a small window. For this start only.
# A limit of 60 gives about 45: each world step needs one slow picture, and the quick ones must be allowed to make up for it
if [ -f run/options.txt ]; then
  if [ "$SIXTY" ]; then sed -i "s/^maxFps:.*/maxFps:260/" run/options.txt; touch run/sixty; [ "$SIXTY" = 2 ] && { W=480; H=272; }; echo "    No FPS limit"
  elif [ -f run/sixty ]; then sed -i "s/^maxFps:260$/maxFps:40/" run/options.txt; rm -f run/sixty; fi
fi
WD=$G/run/saves/Demo_World
if [ -z "$FULL" ] && [ -f "$HERE/world.tgz" ] && [ ! -f "$WD/ready-made" ]; then
  mkdir -p "$G/run/saves"
  if [ -d "$WD" ]; then N=1; while [ -e "$G/run/old-worlds/$N" ]; do N=$((N+1)); done; mkdir -p "$G/run/old-worlds/$N"; mv "$WD" "$G/run/old-worlds/$N/" && echo "    Your old demo world is kept in game/run/old-worlds/$N"; fi
  tar xzf "$HERE/world.tgz" -C "$G/run/saves" && sync && echo "    Put a ready-made world in place, so Meh doesn't have to build one"
fi
OPTS="-Xmx320m -Xss1M -XX:+UseSerialGC -XX:+UnlockDiagnosticVMOptions -XX:-BytecodeVerificationRemote -XX:ArchiveRelocationMode=0"; [ $KIND = jit ] && OPTS="$OPTS -XX:ReservedCodeCacheSize=64m -XX:TieredStopAtLevel=1"
# Less memory: start small and grow only when needed (never above 320 MB), little room for brand new objects,
# and no big clean-ups in the middle of the game. They would stop everything for seconds on Meh.
[ $KIND = jit ] && OPTS="$OPTS -Xms64m -Xmn20m -XX:MinHeapFreeRatio=10 -XX:MaxHeapFreeRatio=25 -XX:MetaspaceSize=64m -XX:SweeperThreshold=100"
# MEHVA=1: a try-out. Code is compiled after a fifth of the usual number of runs: warm sooner, but a little more work while starting.
# It only becomes the normal way if the SCORE line below is better on Meh itself.
NAME=current; [ $KIND = jit ] && [ "$MEHVA" ] && { NAME=mehva; OPTS="$OPTS -XX:CompileThresholdScaling=0.2"; echo "    Trying Mehva"; }
export MALLOC_ARENA_MAX=1
[ $KIND = jit ] && LOGGC="-Xlog:gc:file=$G/run/gc.log::filecount=0"
if [ -z "$FULL" ] && [ ! -s "$A" ] && [ -f "$HERE/$LIST" ]; then
  echo "[3] Saving the classes (once, a few minutes, nothing moves meanwhile)"; T=$(date +%s)
  gzip -dc "$HERE/$LIST" > classes.txt
  "$RUN" -Xshare:dump -XX:SharedClassListFile=classes.txt -XX:SharedArchiveFile="$A.new" $OPTS -cp "$EXTRA$HERE/mehpatch.jar:$CP" > run/dump.log 2>&1 && mv "$A.new" "$A"; rm -f classes.txt; sync
  T=$(( $(date +%s) - T )); [ -s "$A" ] && echo "    saved in $((T/60)) min $((T%60)) s" || { echo "    that did not work, starting without them:"; grep -v Skipping run/dump.log | tail -3 | cut -c1-150; }
fi
if [ -s "$A" ]; then CDS="-XX:SharedArchiveFile=$A"; echo "[4] Starting, with the saved classes"
else CDS="-XX:ArchiveClassesAtExit=$A.new"; rm -f "$A.new"; echo "[4] Starting slowly. Close it with Quit Game and wait for DONE: Meh saves the classes for next time."; fi
export LIBGL_ALWAYS_SOFTWARE=1 SDL_OPENGL_FORCE_SRGB_FRAMEBUFFER=skip
: > run/out.log; rm -f run/gc.log; rm -f run/crash-reports/*; T=$(date +%s); [ "$1" = normal ] && shift; [ $WHO = demo ] && set -- --username Meh --uuid 00000000000000000000000000000000 --accessToken 0 --demo
(cd run && exec "$RUN" $OPTS $LOGGC $CDS --enable-native-access=ALL-UNNAMED --sun-misc-unsafe-memory-access=allow --add-exports java.base/jdk.internal.misc=ALL-UNNAMED -Dorg.lwjgl.util.NoChecks=true -Dmeh.pixels=${PIXELS:-2} ${OLDDRAW:+-Dmeh.gl=true} ${LIVE:+-Dmeh.live=true} -Dmeh.smooth=$([ "$SMOOTH" = 0 ] && echo false || echo true) -Dorg.lwjgl.librarypath="$HERE/natives" -Djna.tmpdir="$G/run/tmp" -Dio.netty.native.workdir="$G/run/tmp" -cp "$EXTRA$HERE/mehpatch.jar:$CP" net.minecraft.client.main.Main --version 26.4.1 --gameDir "$G/run" --assetsDir "$G/assets" --assetIndex 36 --versionType release "$@" --width "${W:-640}" --height "${H:-360}" >> out.log 2>&1) &
P=$!
# Laptops switch the touchpad off while keys are pressed, so walking and looking around at once is impossible.
# Off while playing, back afterwards. "libinput" is the usual driver, syndaemon belongs to the older one.
if command -v xinput >/dev/null; then PADS=
  for i in $(xinput list --id-only 2>/dev/null | tr -cd '0-9\n'); do
    xinput list-props $i 2>/dev/null | grep -q "libinput Disable While Typing Enabled ([0-9]*):[[:space:]]*1" && xinput set-prop $i "libinput Disable While Typing Enabled" 0 2>/dev/null && PADS="$PADS $i"
  done
  pkill -STOP -x syndaemon 2>/dev/null && { PADS="$PADS old"; for i in $(xinput list --id-only | tr -cd '0-9\n'); do xinput set-prop $i "Synaptics Off" 0 2>/dev/null; done; }
  padback() { for i in $PADS; do if [ $i = old ]; then pkill -CONT -x syndaemon; else xinput set-prop $i "libinput Disable While Typing Enabled" 1; fi; done 2>/dev/null; PADS=; }
  trap padback EXIT; trap 'exit 130' INT TERM HUP
  [ "$PADS" ] && echo "    Touchpad stays on while you press keys" || echo "    No touchpad setting found to change"
else echo "    xinput is missing: the touchpad may stop while you press keys"; fi
# The logo is drawn without a graphics chip and used to steal half the processor from the loading.
# The loading thread is born from the logo thread, so this has to wait until it exists.
( while kill -0 $P 2>/dev/null; do
    if cat /proc/$P/task/*/comm 2>/dev/null | grep -q Worker-Main; then
      for t in /proc/$P/task/*; do grep -qx "Render thread" "$t/comm" && renice -n 10 -p "${t##*/}"; done; break
    fi; sleep 1; done ) >/dev/null 2>&1 &
say() { S=$(( $(date +%s) - T )); echo "    $((S/60)) min $((S%60)) s: $1"; }
step() { while ! grep -q "$1" run/out.log; do kill -0 $P 2>/dev/null || return 1; sleep 1; done; say "$2"; }
echo "    Started. Don't touch the charger!"
step "Setting user" "game code loaded" && step "Created window" "WINDOW OPEN" && { if [ "$FULL" ]; then step "gui.png-atlas" "textures ready, title screen is next"; else step "TITLE SCREEN" "TITLE SCREEN!"; fi; }
MENU=$S
# Slow? Say what took the time: who used the processor, how long Java cleaned its memory, and whether the disk had to help out.
slow() {
  GN=$(wc -l < run/gc.log 2>/dev/null || echo 0); SW=$(awk '/^pswpin|^pswpout|^pgmajfault/{n+=$2} END{print n}' /proc/vmstat)
  f=${1#fps }; f=${f%%.*}
  if [ "$f" -lt 13 ] 2>/dev/null; then
    GC=$(tail -n +$((${GL:-0} + 1)) run/gc.log 2>/dev/null | sed -n 's/.*Pause.* \([0-9]*\)\.[0-9]*ms$/\1/p' | awk '{n+=$1; if ($1 > m) m = $1} END{print n+0 " ms, longest " m+0 " ms"}')
    echo "      SLOW: $(grep "mehfast\] cpu" run/out.log | tail -1 | sed "s/.*cpu: //")"
    echo "      memory cleaning $GC | from disk $((SW - ${SL:-$SW})) times | $(awk '/MHz/{print int($4) " MHz"; exit}' /proc/cpuinfo)"
  fi; GL=$GN; SL=$SW
}
# Inside a world the picture and the world itself go first, and inventing new land gets what is left.
# Without this, new land takes half the processor and the frame rate halves while walking. A normal user can only move
# threads back, never forward: that is why the picture waits at 10 and not at 19 while loading.
# The first 40 seconds everybody gets the same, so the land around you is there quickly.
# Threads come and go, so this looks again every ten seconds, but only touches the ones it has not seen yet.
share() {
  ROUND=$(( ${ROUND:-0} + 1 )); [ $ROUND = 5 ] && SEEN=; A1=; A2=; A3=
  for t in /proc/$P/task/*; do i=${t##*/}; case "$SEEN" in *" $i "*) continue;; esac
    n=; read -r n < "$t/comm" || continue; SEEN="$SEEN $i "
    case "$n" in "Render thread"|"Server thread") A1="$A1 $i";; Worker-Main*|IO-Worker*) A3="$A3 $i";; *) A2="$A2 $i";; esac
  done 2>/dev/null
  if [ $ROUND -lt 5 ] || [ "$EQUAL" ]; then A1="$A1$A2$A3"; A2=; A3=; fi
  [ "$A1" ] && renice -n 10 -p $A1; [ "$A2" ] && renice -n 12 -p $A2; [ "$A3" ] && renice -n 19 -p $A3
} >/dev/null 2>&1
ROUND=0; SEEN=
# One line to compare two starts: loading, and the first two minutes in the world (12 times 10 seconds). The first two do not count, that is loading too
score() {
  f=${1#fps }; f=${f%%,*}; ALL="$ALL $f"; set -- $ALL; [ $# = 14 ] || return; shift 2
  echo "    SCORE $NAME: menu ${MENU:-?} s, world ${LOAD:-?} s, $(echo "$*" | awk '{m=$1; for(i=1;i<=NF;i++){t+=$i; if($i<m)m=$i} printf "average %.1f FPS, slowest %.1f FPS", t/NF, m}'), memory $(awk '/VmHWM/{print int($2/1024)}' /proc/$P/status 2>/dev/null) MB"
}
# A world: its own clock, and once inside the processor is shared out.
( Q=; while kill -0 $P 2>/dev/null; do sleep 1
    # a server: there is no world to open here, the frame rate just starts
    if [ "$Q" != 4 ] && grep -q "mehfast\] fps" run/out.log; then Q=4; echo "    YOU ARE IN!"; share; fi
    if [ -z "$Q" ]; then grep -q "OPENING A WORLD" run/out.log && { Q=1; T=$(date +%s); echo "    Opening the world. It looks frozen, that is normal"; }
    elif [ $Q = 1 ]; then if grep -q "Failed to load datapacks" run/out.log; then echo "=== the world did not open, because:"; grep -A40 "Failed to load datapacks" run/out.log | grep -E "Exception|Error|Caused" | head -6 | cut -c1-200; break; fi
      grep -q "WORLD RULES READY" run/out.log && { Q=2; say "world rules loaded"; }
    elif [ $Q = 2 ]; then grep -q "Starting integrated" run/out.log && { Q=3; say "blocks and models loaded"; }
    elif [ $Q = 3 ]; then grep -q "joined the game" run/out.log && { Q=4; say "YOU ARE IN THE WORLD!"; LOAD=$S; share; }
    else sleep 9; share; F=$(grep "mehfast\] fps" run/out.log | tail -1 | sed "s/.*mehfast\] //"); [ -n "$F" ] && [ "$F" != "$L" ] && { echo "    $F"; slow "$F"; score "$F"; }; L=$F; N=$(( ${N:-0} + 1 )); [ $((N % 6)) = 0 ] && grep "mehfast\] \(cpu\|ms\|world step\)" run/out.log | tail -3 | sed "s/.*mehfast\] /      /"; fi
  done ) &
wait $P; C=$?; say "game closed, code $C"
if [ -s "$A.new" ] && { [ $C -lt 128 ] || [ $C -eq 255 ]; }; then mv "$A.new" "$A" && sync && echo "    Classes saved: the next start is faster."; fi
if [ $C -ne 0 ]; then echo "=== what went wrong ==="
  R=$(ls run/crash-reports/*.txt 2>/dev/null | tail -1)
  if [ -n "$R" ]; then sed -n '/^Time:/,/^A detailed/p' "$R" | head -16 | cut -c1-150; else grep -v '^[[:space:]]*at ' run/out.log | tail -12 | cut -c1-150; fi
fi
echo DONE
