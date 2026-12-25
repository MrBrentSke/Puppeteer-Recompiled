#!/bin/bash
# start.sh <curtain> <log>: spel vanaf de bewaarde stand, opnemen aan, dan de robot
cd /home/claude/pup
SAVE=jobs/saves/$1 LV=$1 ./naar3.sh $2 SLOTOFF=$(nm bv/MyGameRecomp | grep -w vm_base | cut -d" " -f1) LD_PRELOAD=/home/claude/pup/jobs/slot.so PAD_STICK_FILE=/tmp/stick TEXTUREN=ps3 PS3RECOMP_GUEST_DIR=/home/claude/pup/jobs/gids
exec python3 -I ronde.py $2 $3
