#!/bin/bash
# A short hidden split-screen run and what both copies said: bash tools/split_run.sh NAME SECONDS PLAN
cd "$(dirname "$0")/.." || exit 2; N=$1; L=build/runs/$N/a
DUO_ONLINE=0 TMX_TRACE_SPLIT=1 TMX_STATS=1 TMX_SHOT_WINDOW=1 python tools/duo.py "$N" "$2" "$3" > "build/${N}_out.txt" 2>&1; tail -3 "build/${N}_out.txt"
for f in $(find "$L" -name log.txt); do echo "== $f"; grep -v " [<>] " "$f" | grep "split-screen\|player 2\|controls:\|shape\|copies:\|online: \|STOPPED\|WRONG\|== " | cut -c1-190 | tail -50; done
