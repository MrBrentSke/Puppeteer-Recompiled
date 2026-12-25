#!/bin/bash
# voorna.sh <naam>: spel stil, foto voor (stand 0) en na (stand 2), op volle grootte
cd /home/claude/pup; mkdir -p /tmp/vn; f() { rm -f /tmp/film /tmp/vn/x.mp4; echo "${2:-2} /tmp/vn/x.mp4" > /tmp/film.t; mv /tmp/film.t /tmp/film; for i in $(seq 200); do [ -f /tmp/vn/x.mp4 ] && break; sleep .5; done; ffmpeg -v error -y -sseof -0.01 -i /tmp/vn/x.mp4 -update 1 $1 2>/dev/null; [ -f $1 ] || ffmpeg -v error -y -i /tmp/vn/x.mp4 -update 1 $1; }
rm -f /tmp/leeg; echo 1 > /tmp/licht/stil; sleep 2; if [ "$2" != na ]; then echo 0 > /tmp/licht/stand; sleep 4; rm -f /tmp/vn/$1-voor.png; f /tmp/vn/$1-voor.png; fi
echo 2 > /tmp/licht/stand; sleep 4; rm -f /tmp/vn/$1-na.png; f /tmp/vn/$1-na.png; touch /tmp/leeg; ls -la /tmp/vn/$1*
