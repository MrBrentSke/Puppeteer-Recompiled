#!/bin/bash
# wlevel.sh [ENV]: Windows-versie via Continue tot in het level (Wine, D3D12, ca. 1 beeld per 1,5 s; duurt ~20 min)
cd /home/claude/pup; k() { ./wlive.sh foto $1 | awk '{print $2}'; }; T=$SECONDS
kr() { ./wlive.sh druk 0x4000 6; sleep $1; k $2; }
./wlive.sh start "$@"; sleep 60; for i in $(seq 1 100); do [ $(k n0) -gt 100000 ] && break; sleep 3; done; sleep 40; echo "titel $((SECONDS-T))"
kr 75 n1; kr 75 n2; kr 100 n3; kr 60 n4; kr 60 n5; kr 60 n6; kr 360 n7; echo "level $((SECONDS-T))"
