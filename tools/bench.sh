#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# bench.sh NAME HEAP [jvm args]: time until title screen, then memory
N=$1; H=$2; shift 2; cd $MEH; rm -rf /tmp/run; mkdir -p /tmp/run; [ -d /tmp/keep ] && cp -r /tmp/keep/. /tmp/run/
S=$(date +%s); (LINES_OUT=2 setsid nohup tools/launch-twin.sh 900 $H "$@" > /tmp/l.txt 2>&1 &); sleep 5
while pgrep -f client.main.Main >/dev/null; do Z=$(tail -1 /tmp/run/mem.log 2>/dev/null | awk '{print $NF}'); [ "${Z:-0}" -gt 60000 ] && break; [ $(( $(date +%s)-S )) -gt 560 ] && break; sleep 2; done
T=$(( $(date +%s)-S )); sleep 12; P=$(pgrep -f client.main.Main | tail -1); echo "$N: title after ~$T s; $(grep -E 'VmHWM|RssAnon' /proc/$P/status 2>/dev/null | tr -s ' \t\n' ' ')"; ls /tmp/run/hs_err* /tmp/run/crash-reports 2>/dev/null; grep -m2 "OutOfMemory" /tmp/run/out.log
[ -n "$P" ] && kill -TERM $P; for i in $(seq 1 40); do pgrep -f client.main.Main >/dev/null || break; sleep 2; done; pkill -9 -f client.main.Main; true
