#!/bin/bash
# wnaar2.sh [ENV..]: de Windows-versie tot in de kerker, geteld in beelden uit het logboek
cd /home/claude/pup; Q=/home/claude/wt/Puppeteer-PC/Puppeteer-log.txt
fr() { awk '/\[frametime\]/{for(i=1;i<=NF;i++) if($i=="of") s+=$(i+1)} END{print s+0}' $Q; }
wf() { local a=$(fr) t=$SECONDS; while [ $(( $(fr) - a )) -lt $1 ] && [ $((SECONDS-t)) -lt 240 ]; do sleep 1; done; }
k() { ./wlive.sh foto $1 | awk '{print $2}'; }
./wlive.sh start "$@"; sleep 60
for i in $(seq 1 100); do [ $(k n0) -gt 100000 ] && break; sleep 3; done; sleep 15; echo "titel $SECONDS s"
for n in 1 2 3; do ./wlive.sh druk 0x4000 3; wf 34; k n$n; done
wf 110; k n4; echo "level $SECONDS s"
sla() { ./wlive.sh druk 0x0008 3; wf 40; k pz$1; ./wlive.sh druk 0x0040 2; wf 12; ./wlive.sh druk 0x4000 3; wf 25; }
sla 1; wf 70; k n5; sla 2; wf 40; k n6; echo "klaar $SECONDS s"
convert run/shots/{n0,n1,n2,n3,n4,pz1,n5,pz2,n6}.png -resize 25% miff:- | montage - -tile 3x -geometry +2+2 run/shots/zw.png
