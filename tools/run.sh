#!/bin/bash
# run.sh <seconden> <logbestand>
cd /home/claude/pup/run
PS3_VFS_ROOT=/home/claude/pup/disc SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s INT -k 5 $1 ../build/MyGameRecomp ../disc/PS3_GAME/USRDIR/EBOOT.elf 2>&1 | grep --line-buffered -vE '^\[WAIT\]' | head -c 60000000 > $2
