#!/bin/bash
# make_kit.sh <out dir>: puts together the kit that build_game.py needs on a player's Windows PC.
# Contents: the lifter (ps3recomp-ce), Python and clang for Windows, headers, system libraries, and our own code
# compiled (bw/, see windows/confwin.sh). Nothing of the game: check_kit.py looks for that.
set -e
K=$1; HERE=$(cd "$(dirname "$0")" && pwd); P=${PUP:-/home/claude/pup}; DL=${DL:-/home/claude/kit/x}
B=$P/bw; CE=$P/ce; W=/home/claude/win; G=/usr/lib/gcc/x86_64-w64-mingw32; M=/usr/x86_64-w64-mingw32
rm -rf "$K"; mkdir -p "$K"/{tools,include/{mingw,c++,extra,ce},lib/sys,lib/own,clang/bin,licenses}
cp "$HERE"/{build_game.py,run_tool.py,params.py} "$K/"; mkdir -p "$K/include/own/puppeteer"; cp "$HERE/../puppeteer/dbg_params.h" "$K/include/own/puppeteer/"
# --- the lifter: only the scripts that are used
python3 -I - "$CE/tools" "$K/tools" <<'P'
import sys,os,shutil
from modulefinder import ModuleFinder
s,d=sys.argv[1:]; todo=['ppu_loader.py','ppu_lifter.py','spu_lifter.py','extract_spu_images.py','wrap_spu_elf.py','lift_jobmods.py']; need=set(todo)
for t in todo:
    m=ModuleFinder(path=[s]+sys.path); m.run_script(os.path.join(s,t))
    need|={os.path.basename(x.__file__) for x in m.modules.values() if x.__file__ and os.path.dirname(x.__file__)==s}
for f in sorted(need): shutil.copy(os.path.join(s,f),d)
print('lifter:',' '.join(sorted(need)))
P
# --- headers: what the compiler really read for the game code
ninja -C "$B" -t deps | awk '/^CMakeFiles/{ok=($1 ~ /recompiled\/|spu_recomp\.c\.obj/)} ok&&/^    /{print $1}' | sort -u > /tmp/deps.txt
while read -r f; do case $f in
  $CE/*) t=ce/${f#$CE/};; $W/extra/*) t=extra/${f#$W/extra/};; $G/13-posix/include/c++/*) t=c++/${f#$G/13-posix/include/c++/};; $M/include/*) t=mingw/${f#$M/include/};; *) continue;; esac
  mkdir -p "$K/include/$(dirname "$t")"; cp "$f" "$K/include/$t"; done < /tmp/deps.txt
mkdir -p "$K/include/ce/runtime/spu" "$K/include/ce/include"
# --- our own code and the libraries, and the order to link them in
n=0; { echo '-m i386pep --subsystem windows -Bstatic -s --stack 268435456 --delayload=SDL2.dll --major-image-version 0 --minor-image-version 0' | tr ' ' '\n'
for f in $M/lib/crt2.o $G/13-win32/crtbegin.o; do cp $f "$K/lib/sys/"; echo "@sys/$(basename $f)"; done
for f in $(ninja -C "$B" -t commands MyGameRecomp.exe | tail -1 | tr ' ' '\n' | grep '\.obj$\|app\.rc\.res$' | grep -v 'recompiled/\|spu_recomp\.c'); do t=$(basename "$f" .obj).o; cp "$B/$f" "$K/lib/own/$t"; echo "@own/$t"; done
echo @GAME
cp "$B/ps3recomp_sdk/libps3recomp_runtime.a" "$K/lib/own/"; echo @own/libps3recomp_runtime.a
L=""; syslib() { for l in "$@"; do echo "-l$l"; for d in $G/13-posix $G/13-win32 $M/lib; do for e in .a .dll.a; do [ -f $d/lib$l$e ] && { cp --update=none $d/lib$l$e "$K/lib/sys/lib$l.a"; continue 3; }; done; done; echo "missing $l" >&2; exit 1; done; }
syslib dbghelp user32 gdi32 winmm ws2_32 ole32 bcrypt mfplat mfreadwrite mfuuid d3dcompiler
cp $W/sdl2/lib/libSDL2.a "$K/lib/sys/"; echo @sys/libSDL2.a; syslib delayimp
for l in glslang MachineIndependent GenericCodeGen OSDependent SPIRV glslang-default-resource-limits SPIRV-Tools-opt SPIRV-Tools; do cp "$W/VulkanSDK/Lib/$l.lib" "$K/lib/sys/"; echo "@sys/$l.lib"; done
syslib kernel32 oleaut32 uuid advapi32 shell32 avrt dxgi d3d12 dxguid synchronization xinput1_4
echo --start-group; syslib stdc++ gcc_eh gcc winpthread mingw32 moldname mingwex msvcrt comdlg32 user32 gdi32 ole32 advapi32 shell32 kernel32; echo --end-group
cp $G/13-win32/crtend.o "$K/lib/sys/"; echo @sys/crtend.o; } > "$K/lib/link.txt"
# --- the compiler
L=$(echo "$DL"/llvm-mingw-*); mkdir -p "$K/clang/lib"
cp "$L"/bin/{clang-18.exe,ld.lld.exe,libLLVM-18.dll,libclang-cpp.dll,libc++.dll,libunwind.dll,libwinpthread-1.dll} "$K/clang/bin/" 2>/dev/null || true
[ -f "$K/clang/bin/clang-18.exe" ] && mv "$K/clang/bin/clang-18.exe" "$K/clang/bin/clang.exe" || cp "$L/bin/clang.exe" "$K/clang/bin/"
mkdir -p "$K/clang/lib/clang/18"; cp -r "$L/lib/clang/18/include" "$K/clang/lib/clang/18/"
rm -rf "$K"/clang/lib/clang/18/include/{openmp_wrappers,cuda_wrappers,llvm_libc_wrappers,hlsl,sanitizer,fuzzer,orc,xray,profile}
# --- Python, without what is not used
cp -r "$DL/python" "$K/python"; cd "$K/python"; rm -rf tcl libs include Scripts pythonw.exe Lib/{test,idlelib,tkinter,lib2to3,ensurepip,site-packages,turtledemo,pydoc_data,unittest,sqlite3,dbm,curses,msilib,venv,distutils,wsgiref,xmlrpc,asyncio,email,http,xml,html,zoneinfo}
find . -name __pycache__ -prune -exec rm -rf {} +; find DLLs -type f ! -name '_ctypes.pyd' ! -name 'libffi*' ! -name '_multiprocessing.pyd' ! -name '_socket.pyd' ! -name 'select.pyd' ! -name '_queue.pyd' ! -name '_bz2.pyd' ! -name '_lzma.pyd' -delete
cp LICENSE.txt "$K/licenses/Python.txt"; cp "$L/LICENSE.TXT" "$K/licenses/LLVM-mingw.txt" 2>/dev/null || cp "$L"/LICENSE* "$K/licenses/"; cp "$CE/LICENSE" "$K/licenses/ps3recomp-ce.txt"
cp /usr/share/doc/mingw-w64-common/copyright "$K/licenses/mingw-w64.txt"; cp /usr/share/doc/gcc-mingw-w64-base/copyright "$K/licenses/libstdc++ and libgcc.txt" 2>/dev/null || cp /usr/share/doc/g*mingw-w64*/copyright "$K/licenses/libstdc++ and libgcc.txt"
cp "$HERE"/licenses/*.txt "$K/licenses/"
# code.txt: what the compiled game depends on. The same code.txt in a newer kit: the player's PC only links again.
cd "$K"; { find tools include python clang -type f | sort | xargs -d '\n' sha256sum; sha256sum params.py run_tool.py; } | sha256sum | cut -c1-16 > code.txt
cd "$K"; find . -type f ! -name kit.txt ! -path './licenses/*' | sort | xargs -d '\n' sha256sum | sha256sum | cut -c1-16 > kit.txt
du -sh "$K" "$K"/*; cat kit.txt
