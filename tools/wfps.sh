#!/bin/bash
# wfps.sh <exe> [ENV..]: beelden/s op het titelscherm in Wine (vulkan)
cd /home/claude/pup; W=/home/claude/wt/Puppeteer-PC; Q=$W/Puppeteer-log.txt; cp "$1" $W/Puppeteer.exe; shift
sed "s/^RSX_BACKEND=.*/RSX_BACKEND=vulkan/" uitw/Puppeteer-PC/Puppeteer.ini > $W/Puppeteer.ini
./wlive.sh start "$@"; T=$SECONDS
for i in $(seq 1 70); do sleep 3; [ $(./wlive.sh foto fin | awk '{print $2}') -gt 100000 ] && break; done; a=$((SECONDS-T)); sleep 25
echo "titel na $a s; $(grep -a fps $Q | tail -3 | awk '{print $3}' | tr '\n' ' ') $*"; ./wlive.sh stop
