#!/bin/bash
# overzicht.sh <voorvoegsel> <stap> [helderheid%] [van] : montage van genummerde foto's
cd /home/claude/pup/run/shots; T=""; i=${4:-1}; rm -f /tmp/ov_*.png ../lv.png
while [ -f $1$(printf %02d $i).png ]; do n=$(printf %02d $i); convert $1$n.png -resize 640x -level 0,${3:-60}% /tmp/ov_$n.png; T="$T /tmp/ov_$n.png"; i=$((i+$2)); done
montage $T -tile 4x -geometry 425x239+2+2 ../lv.png; ls -la ../lv.png
