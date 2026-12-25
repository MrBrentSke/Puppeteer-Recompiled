#!/bin/bash
# naarlevel.sh <log> [ENV=..]: wauto.sh, daarna de twee films overslaan tot in de kerker
cd /home/claude/pup; ./wauto.sh "$@"
k() { ./wlive.sh foto auto | awk '{print $2}'; }
for n in 1 2 3 4; do [ $(k) -lt 110000 ] && break; ./wlive.sh druk 0x4000 3; sleep 28; done
sla() { ./wlive.sh druk 0x0008 3; sleep 30; ./wlive.sh foto pz$1; ./wlive.sh druk 0x0040 2; sleep 9; ./wlive.sh druk 0x4000 3; sleep 15; [ $(k) -gt 80000 ] && ./wlive.sh druk 0x4000 3; }
sleep 90; sla 1; echo film1 $SECONDS s; sleep 45; sla 2; echo kerker $SECONDS s
