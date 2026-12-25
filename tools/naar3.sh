#!/bin/bash
# naar3.sh <log> [ENV]: via een kopie van een echte opslag meteen in level 2, waar je echt speelt
cd /home/claude/pup; L=$1; shift; rm -f /tmp/leeg /tmp/stil /tmp/lua.in; echo 0 > /tmp/frame
cp ${SAVE:-jobs/save_test}/* run/gamedata/dev_hdd0/home/00000001/savedata/BCJS30078-SAVE_DATA/
fr() { cat /tmp/frame 2>/dev/null | head -1; }
wf() { local a=$(fr) t=$SECONDS; touch /tmp/leeg; while [ $(( $(fr) - a )) -lt $1 ] || [ $((SECONDS-t)) -lt ${2:-0} ]; do sleep 0.3; [ $((SECONDS-t)) -gt 150 ] && break; done; }
./live.sh start $L "$@"
wf 420 55; for n in 1 2 3 4; do ./live.sh druk 0x4000 3; wf 40 7; done; wf 100 12
for n in 1 2; do ./live.sh druk 0x4000 3; wf 60 9; done
for i in $(seq 1 90); do grep -aq "cache/BCES00935/data/${LV:-a12}.img" run/$L && break; sleep 1; done; echo "level $SECONDS s"; wf ${NA:-250} 30; rm -f /tmp/leeg; sleep 5; ./live.sh foto n3; pgrep -x MyGameRecomp > /tmp/pid
