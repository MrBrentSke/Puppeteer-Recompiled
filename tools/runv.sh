#!/bin/bash
# runv.sh <seconden> <log> [omgevingsvariabelen...]  draait met software-Vulkan en maakt schermfoto's
S=$1; L=$2; shift 2; cd /home/claude/pup/run; mkdir -p shots; rm -f shots/*
pgrep -x Xvfb >/dev/null || (Xvfb :77 -screen 0 1280x720x24 >/dev/null 2>&1 &) ; sleep 1
export DISPLAY=:77
(for i in $(seq 1 40); do sleep $((S/40>0?S/40:1)); import -window root shots/$(printf %02d $i).png 2>/dev/null || break; done) & P=$!
{ env "$@" PS3_VFS_ROOT=/home/claude/pup/disc SDL_AUDIODRIVER=dummy timeout -s INT -k 5 $S ../bv/MyGameRecomp ../disc/PS3_GAME/USRDIR/EBOOT.elf 2>&1; echo "EXIT $?"; } | grep --line-buffered -vE '^\[WAIT\]|SEMA-REL|sleeping' | head -c 60000000 > $L
kill $P 2>/dev/null
