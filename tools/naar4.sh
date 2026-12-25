#!/bin/bash
# naar4.sh <log> [ENV]: level 2, voorbij het filmpje, waar je zelf speelt
cd /home/claude/pup; NA=60 ./naar3.sh "$@"
wf() { a=$(cat /tmp/frame); touch /tmp/leeg; while [ $(( $(cat /tmp/frame) - a )) -lt $1 ]; do sleep 0.4; done; }
./live.sh druk 0x0008 3; wf 60; ./live.sh druk 0x0040 2; wf 12; ./live.sh druk 0x4000 3; wf 130
for i in 1 2 3 4 5; do ./live.sh druk 0x8000 4 255 128; wf 20; ./live.sh druk 0 8 255 128; wf 25; done; rm -f /tmp/leeg; sleep 8; ./live.sh foto n4
