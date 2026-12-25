#!/bin/bash
# auto.sh <log> [ENV=..]: start het spel en ga door het menu tot in level 1 (wacht telkens op het beeld)
cd /home/claude/pup; L=$1; shift; ./live.sh start $L "$@"
k() { ./live.sh foto auto | awk '{print $2}'; }
for i in $(seq 1 100); do sleep 3; [ $(k) -gt 100000 ] && break; done; sleep 25; echo titel $SECONDS s
for n in 1 2 3; do ./live.sh druk 0x4000 3; sleep 24; ./live.sh foto stap$n; done
for i in $(seq 1 6); do sleep 3; grep -aq 'cache/BCES00935/data/a11.img' run/$L && break; done; echo level $SECONDS s
