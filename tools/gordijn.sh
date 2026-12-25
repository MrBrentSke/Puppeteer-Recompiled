#!/bin/bash
# gordijn.sh <log> [ENV..]: 30 foto's van het titelscherm, telt rode pixels links/rechts
cd /home/claude/pup; ./live.sh start "$@"; sleep 100
for i in $(seq 1 30); do DISPLAY=:77 import -window root -crop 800x300+240+330 +repage /tmp/gd.png; convert /tmp/gd.png -crop 2x1@ -scale 1x1! -format '%[fx:int(255*r)] ' info:; echo -n '| '; sleep 1; done; echo; ./live.sh stop
