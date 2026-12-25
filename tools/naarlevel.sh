#!/bin/bash
# naarlevel.sh <log> [ENV=..]: auto.sh, daarna de twee films overslaan tot in de kerker
cd /home/claude/pup; ./auto.sh "$@"
k() { ./live.sh foto auto | awk '{print $2}'; }
for n in 1 2 3 4; do [ $(k) -lt 110000 ] && break; ./live.sh druk 0x4000 3; sleep 28; done
sla() { ./live.sh druk 0x0008 3; sleep 30; ./live.sh foto pz$1; ./live.sh druk 0x0040 2; sleep 9; ./live.sh druk 0x4000 3; sleep 15; [ $(k) -gt 80000 ] && ./live.sh druk 0x4000 3; }
sleep 90; sla 1; echo film1 $SECONDS s; sleep 45; sla 2; echo kerker $SECONDS s
