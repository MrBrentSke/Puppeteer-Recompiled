#!/usr/bin/env python3
"""make_effects.py --data <...>/USRDIR/data --elf EBOOT.elf --out <folder>

The graphics card needs every effect of the game translated once. Without a list that happens at the moment an effect is first
seen, and the picture stutters. This collects the game's 323 small drawing programs from the player's own disc (places.txt says
where they are), so that the game can get them all ready while it starts. Nothing of the game is in this download."""
import argparse, collections, os, shutil, struct, sys, zlib
def fnv(b):
    x = 0xcbf29ce484222325
    for c in b: x = ((x ^ c) * 0x100000001b3) & 0xffffffffffffffff
    return x
def unpack(f, at):
    f.seek(at); head = f.read(16); mark, _, n, full, _ = struct.unpack('>4sHHII', head)
    if mark != b'segs' or n > 4096: raise ValueError('no block here')
    out = []
    for zs, s, off in struct.iter_unpack('>HHI', f.read(8 * n)):
        f.seek(at + (off & ~1)); b = f.read((zs or 65536) if off & 1 else (s or 65536)); out.append(zlib.decompress(b, -15) if off & 1 else b)
    return b''.join(out)
def main():
    here = os.path.dirname(os.path.abspath(__file__)); p = argparse.ArgumentParser()
    p.add_argument('--data', required=True); p.add_argument('--elf', required=True); p.add_argument('--out', required=True); a = p.parse_args()
    want = [l.split() for l in open(os.path.join(here, 'places.txt'), encoding='utf-8') if l[0] in 'VF']; groups = collections.defaultdict(list); got = {}
    for i, w in enumerate(want): groups[w[3], int(w[4])].append(i)
    for (name, block), items in sorted(groups.items()):
        path = a.elf if name == 'EBOOT.elf' else os.path.join(a.data, *name.split('/'))
        try:
            with open(path, 'rb') as f:
                b = unpack(f, block) if block >= 0 else None
                for i in items:
                    kind, h, size, _, _, at, check = want[i]; size = int(size); at = int(at)
                    if b is None: f.seek(at); x = f.read(size)
                    else: x = b[at:at + size]
                    if len(x) == size and '%016x' % fnv(x) == check: got[i] = x
        except (OSError, ValueError, zlib.error, struct.error) as e: print('%s: %s' % (name, e), file=sys.stderr)      # the others are still worth it
    os.makedirs(a.out, exist_ok=True); tmp = os.path.join(a.out, 'guest_programs.tmp')
    with open(tmp, 'wb') as f:
        for i, w in enumerate(want):
            if i not in got: continue
            x = got[i]; h = int(w[1], 16)
            if w[0] == 'V': x = struct.pack('<%dI' % (len(x) // 4), *struct.unpack('>%dI' % (len(x) // 4), x))
            f.write(struct.pack('<4I', 0x47505247, ord(w[0]) << 24 | len(x), h & 0xffffffff, h >> 32)); f.write(x)
    shutil.copyfile(os.path.join(here, 'pipelines.txt'), os.path.join(a.out, 'guest_pipelines.txt')); os.replace(tmp, os.path.join(a.out, 'guest_programs.bin'))
    open(os.path.join(a.out, 'effects.txt'), 'w').write(open(os.path.join(here, 'version.txt')).read().strip()); print('%d of %d effects' % (len(got), len(want))); return 0 if got else 1
if __name__ == '__main__': sys.exit(main())
