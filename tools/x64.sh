#!/bin/bash
# x64.sh NAME: wb.sh on 64-bit Java without compiler: about the same work, but the stack samples are complete
sed -e 's#-Dorg.lwjgl.librarypath=/home/claude/meh/out/natives#-Dorg.lwjgl.system.SharedLibraryExtractPath=/tmp/lx -Xint#' -e 's#"/home/claude/meh/mehpatch.jar:#"#' -e 's#XMX:-400m#XMX:-700m#' /home/claude/meh/tools/wb.sh > /tmp/wb64.sh
export JV=/usr/lib/jvm/java-25-openjdk-amd64/bin/java
( sleep 3; while pgrep -f "gameDir /tmp/wb_$1 " >/dev/null; do kill -3 $(cat /tmp/wb_$1/pid) 2>/dev/null; sleep ${STEP:-0.7}; done ) &
bash /tmp/wb64.sh "$@"
