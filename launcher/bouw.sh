#!/bin/bash
# bouw.sh <uitvoer.exe>: de launcher bouwen met mingw-w64 (Linux)
cd "$(dirname "$0")"; x86_64-w64-mingw32-windres launcher.rc -O coff -o /tmp/launcher.res &&
x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -D_WIN32_WINNT=0x0601 -Wall -Wno-misleading-indentation -Wno-unknown-pragmas launcher.cpp /tmp/launcher.res -o "$1" -mwindows -static -s -lgdiplus -lole32 -luuid -lshell32 -lgdi32 -luser32 -lbcrypt
