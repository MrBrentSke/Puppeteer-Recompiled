#!/bin/bash
# hang.sh: laat zien waar elke thread van het draaiende spel staat
cd /home/claude/pup/run; P=$(pgrep -x MyGameRecomp|head -1)
timeout 90 gdb -q -batch -p $P -ex 'set pagination off' -ex 'thread apply all bt 22' > hang.out 2>&1
python3 - <<'P'
import re
t=open('/home/claude/pup/run/hang.out').read()
for b in re.split(r'\nThread ',t)[1:]:
    L=b.split('\n'); f=[re.sub(r'.* in |\(.*','',re.sub(r'^#\d+ +','',l)).strip() for l in L[1:] if l.startswith('#')]
    f=[x for x in f if x and not re.search(r'futex|pthread|start_thread|clone3|nanosleep|trampoline|host_thread|cond_wait|hle_call|__GI',x)]
    if any('func_' in x or 'spu' in x or 'jc_' in x or 'gcm' in x.lower() for x in f): print(L[0].split('"')[1] if '"' in L[0] else '?','|',' < '.join(f[:12])[:420])
P
