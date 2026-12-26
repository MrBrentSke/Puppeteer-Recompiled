#!/usr/bin/env python3
"""check_kit.py <EBOOT.elf> <folder>...: looks for pieces of the game (32 bytes or more in a row) in files that are to be published.
Exits with 1 if it finds any, or if there is a file type that has no place in a download."""
import os, sys
import numpy as np
BAD = ('.iso', '.elf', '.self', '.img', '.dc', '.paz', '.sgb', '.sfo', '.edat', '.rap', '.pkg', '.rif')
def words(b): a = np.frombuffer(b, np.uint8); return np.lib.stride_tricks.sliding_window_view(a, 8).copy().view('>u8').ravel() if len(a) >= 8 else np.zeros(0, '>u8')
def rich(w): v = np.sort(w.astype('>u8').view(np.uint8).reshape(-1, 8), axis=1); return 1 + (np.diff(v.astype(np.int16), axis=1) != 0).sum(axis=1) >= 5
game = open(sys.argv[1], 'rb').read(); g = words(game); g = np.unique(g[rich(g)].astype(np.uint64)); print('%d different pieces of the game' % len(g)); found = files = size = 0
tab = np.zeros(1 << 27, bool); tab[(g * np.uint64(0x9E3779B97F4A7C15)) >> np.uint64(37)] = True
for top in sys.argv[2:]:
    for d, _, ff in os.walk(top):
        for f in ff:
            p = os.path.join(d, f); files += 1; b = open(p, 'rb').read(); size += len(b)
            if f.lower().endswith(BAD) or f.upper().startswith('EBOOT'): print('does not belong here:', p); found += 1
            for s in range(0, max(1, len(b) - 31), 1 << 24):
                w = words(b[s:s + (1 << 24) + 40]).astype(np.uint64)
                if len(w) < 25: continue
                h = tab[(w * np.uint64(0x9E3779B97F4A7C15)) >> np.uint64(37)]; c = np.flatnonzero(h[:-24] & h[8:-16] & h[16:-8] & h[24:])
                c = [int(o) for o in c if game.find(b[s + o:s + o + 32]) >= 0] if len(c) < 200000 else c
                if len(c): found += 1; o = s + int(c[0]); print('%s: %d places, first at 0x%x: %r' % (p, len(c), o, b[o:o + 48]))
print('%d files, %.0f MB, %d with something of the game' % (files, size / 1e6, found)); sys.exit(found > 0)
