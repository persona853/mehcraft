#!/bin/bash
# prof2.sh NAME args: like tb.sh, but takes a stack sample every ~0.7 s
( LINGER=6 tools/tb.sh "$@" > /tmp/$1.res 2>&1 & ); sleep 3
while pgrep -f client.main.Main >/dev/null; do P=$(pgrep -f 'bin/java.*client.main.Main' | tail -1); echo "@@@ $(date +%s.%N)" >> /tmp/run_$1/out.log; kill -3 $P 2>/dev/null; sleep ${STEP:-0.7}; done; cat /tmp/$1.res
