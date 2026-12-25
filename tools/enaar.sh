#!/bin/bash
# wnaar2.sh [ENV..]: de Windows-versie tot in de kerker, geteld in beelden uit het logboek
cd /home/claude/pup; Q=/home/claude/wt/Puppeteer-PC/Puppeteer-log.txt
fr() { head -1 /tmp/frame; }
wf() { local a=$(fr) t=$SECONDS; while [ $(( $(fr) - a )) -lt $1 ] && [ $((SECONDS-t)) -lt 240 ]; do sleep 1; done; }
k() { ./live.sh foto $1 | awk '{print $2}'; }
./live.sh start echt.log "$@"; sleep 60
for i in $(seq 1 100); do [ $(k n0) -gt 100000 ] && break; sleep 3; done; sleep 15; echo "titel $SECONDS s"
for n in 1 2 3 3b; do ./live.sh druk 0x4000 3; wf 45; [ $(k $n) -lt 60000 ] && break; done
wf 110; k n4; echo "level $SECONDS s"
sla() { ./live.sh druk 0x0008 3; wf 40; k pz$1; ./live.sh druk 0x0040 2; wf 12; ./live.sh druk 0x4000 3; wf 25; }
sla 1; wf 70; k n5; sla 2; wf 40; k n6; echo "klaar $SECONDS s"
convert run/shots/{n0,n1,n2,n3,n4,pz1,n5,pz2,n6}.png -resize 25% miff:- | montage - -tile 3x -geometry +2+2 run/shots/ze.png
