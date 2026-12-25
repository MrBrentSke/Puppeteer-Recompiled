#!/bin/bash
# live.sh start <log> [ENV=..] | druk <masker> [polls] | foto <naam> | stop
R=/home/claude/pup/run; export DISPLAY=:77; cd $R
AUD=${AUD:-SDL_AUDIODRIVER=dummy}
case $1 in
start) L=$2; shift 2; pkill -x MyGameRecomp; pgrep -x Xvfb >/dev/null || (setsid Xvfb :77 -screen 0 1280x720x24 >/dev/null 2>&1 &); sleep 1; : > $R/pad.txt
  setsid env "$@" PAD_FILE=$R/pad.txt PS3_VFS_ROOT=/home/claude/pup/disc $AUD ../bv/MyGameRecomp ../disc/PS3_GAME/USRDIR/EBOOT.elf > $L 2>&1 < /dev/null & ;;
druk) echo "$2 ${3:-3} ${4:-} ${5:-}" > $R/pad.txt ;;
foto) import -window root shots/$2.png; echo "$2 $(identify -format %k shots/$2.png)" ;;
stop) pkill -9 -x MyGameRecomp ;;
esac
