#!/bin/bash
# naar2.sh <log> [ENV..]: naar de kerker, geteld in spelbeelden; tekent alleen als er gekeken moet worden
cd /home/claude/pup; L=$1; shift; rm -f /tmp/leeg /tmp/profgo; echo 0 > /tmp/frame
fr() { cat /tmp/frame 2>/dev/null | head -1; }
wf() { local a=$(fr) t=$SECONDS; touch /tmp/leeg; while [ $(( $(fr) - a )) -lt $1 ] || [ $((SECONDS-t)) -lt ${2:-0} ]; do sleep 0.3; [ $((SECONDS-t)) -gt 150 ] && break; done; }
kijk() { rm -f /tmp/leeg; sleep 4; ./live.sh foto $1; }
./live.sh start $L "$@"
wf 420 55; kijk n0
for n in 1 2 3; do ./live.sh druk 0x4000 3; wf 36 6; kijk n$n; done
for i in $(seq 1 60); do grep -aq 'cache/BCES00935/data/a11.img' run/$L && break; sleep 1; done; echo "level $SECONDS s"
wf 150 25; kijk n4
sla() { ./live.sh druk 0x0008 3; wf 45 6; kijk pz$1; ./live.sh druk 0x0040 2; wf 14 3; ./live.sh druk 0x4000 3; wf 25 4; }
sla 1; wf 80 12; kijk n5; sla 2; wf 50 8; kijk n6; echo "klaar $SECONDS s beeld $(fr)"
convert run/shots/{n0,n1,n2,n3,n4,pz1,n5,pz2,n6}.png -resize 20% miff:- | montage - -tile 5x -geometry +2+2 run/shots/z.png
