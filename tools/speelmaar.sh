#!/bin/bash
# speelmaar.sh <seconden>: rent en springt vanzelf; elke 60 s een foto
cd /home/claude/pup; e=$((SECONDS+$1)); k=0; touch /tmp/leeg
while [ $SECONDS -lt $e ]; do for i in 1 2 3 4 5 6; do ./live.sh druk 0 30 255 128; sleep 4; ./live.sh druk 0x4000 8 255 128; sleep 2; ./live.sh druk 0x8000 4 255 128; sleep 2; done
rm -f /tmp/leeg; sleep 9; k=$((k+1)); ./live.sh foto m$k; touch /tmp/leeg; done; rm -f /tmp/leeg
