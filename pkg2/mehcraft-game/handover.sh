#!/bin/sh
# Prism runs this instead of Java. It tells us, line by line, who is playing, and says "launch" when the game may start.
# The sign-in key goes straight to the game. It is never written to a file or shown.
cd "$(dirname "$0")" || exit 1
set --; while IFS= read -r l; do case "$l" in "param "*) set -- "$@" "${l#param }";; launch) break;; abort) exit 1;; esac; done
[ "$l" = launch ] && [ $# -ge 6 ] || exit 1
setsid sh start.sh full "$@" > prism/play.log 2>&1 < /dev/null &
sleep 3; kill $PPID   # Prism's work is done, Meh needs the memory
