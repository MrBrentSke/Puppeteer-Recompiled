#!/bin/bash
# wlive.sh start [ENV=..] | foto <naam> | druk .. | stop : de Windows-versie in Wine
R=/home/claude/pup/run; cd /home/claude/wt/Puppeteer-PC
W="env -i HOME=/root PATH=$PATH DISPLAY=:77 WINEDEBUG=-all"
case $1 in
start) shift; /home/claude/pup/wlive.sh stop; pgrep -x Xvfb >/dev/null || (setsid Xvfb :77 -screen 0 1280x760x24 >/dev/null 2>&1 &); sleep 1; : > $R/pad.txt
 setsid $W PUPPETEER_STIL=1 PAD_FILE='Z:\home\claude\pup\run\pad.txt' "$@" /usr/lib/wine/wine64 Puppeteer.exe > $R/wine.txt 2>&1 < /dev/null & ;;
druk) echo "$2 ${3:-3} ${4:-} ${5:-}" > $R/pad.txt ;;
foto) DISPLAY=:77 import -window root $R/shots/$2.png; echo "$2 $(identify -format %k $R/shots/$2.png)" ;;
stop) ps aux | awk '$11=="Puppeteer.exe"{print $2}' | xargs -r kill -9; sleep 1 ;;
esac
