#!/usr/bin/env python3
"""build_game.py: makes Puppeteer.exe out of the player's own EBOOT.elf, on the player's own PC.

    python build_game.py --elf EBOOT.elf --out Puppeteer.exe [--work DIR] [--kit DIR] [--jobs N]

The kit (see make_kit.sh) holds the lifter, a compiler and our own code, already compiled. It holds nothing of the game.
 1. check that EBOOT.elf is the version this port was written for
 2. translate the PowerPC code to C++ and the 48 SPU programs to C
 3. compile what came out
 4. link it with our own code
Prints "progress <0..1> <text>" lines (the launcher and RecompLauncher read those) and exits with 0 when it worked.
A build that was stopped goes on where it was.
What was compiled is kept (parts, about 120 MB): when a new version changes only our own code, steps 2 and 3 are skipped
and the update takes seconds (--no-parts: keep nothing)."""
import argparse, collections, concurrent.futures as cf, ctypes, glob, hashlib, json, os, shutil, struct, subprocess, sys, threading, time

VERSION = 1                       # raise this when a new kit has to translate or compile the game again
SHA256 = '97c16981a0f5e123c10e424bbea3c1b301adcba0c649008e3685e9270287b4bf'     # BCES00935 v01.00, EBOOT.elf
CODE_END, STUBS_END = 0x5E653C, 0x5E44FC                                        # end of the code, start of the firmware stubs
HOOKS = (0x20670, 0x46C560, 0x48C37C, 0x24030, 0x4742D0, 0x97B30, 0x3821BC, 0x43E20, 0x5BBA24, 0x5E3C1C)
WWSPM = (0x6FC500, 11520)         # job manager module, runs at local store 0xA00
KERNEL = (0x6FBB80, 0x910, 0x5980, (0x5980, 0x5ED8, 0x5EEC))                    # block that program 8 loads by itself
# loose SPURS jobs: fingerprint, address, size
JOBS = (('C6D838B74E38BA21', 0x645780, 8784), ('A229DC7230E943E6', 0x647B80, 14288), ('544F8B7C3859B638', 0x64E080, 24896),
        ('4EC5C59B2D4E508B', 0x663380, 6480), ('B03CEC4C0DA40A4B', 0x664D00, 48784), ('2E4EA203CB00F691', 0x673580, 4160),
        ('F523F26F69764538', 0x6FF480, 64912), ('1B6BDAC375C5438D', 0x70F280, 13840), ('82D0BE145EC28AEE', 0x712900, 17424),
        ('5DA195169669A5FF', 0x716D80, 72464), ('FDFFAAC1BCD5352E', 0x728900, 34704), ('80435D36E623FAA0', 0x731100, 19488),
        ('49C1D6C47E80AF43', 0x735D80, 24720), ('48AF2BC79A72CB50', 0x73BE80, 25232), ('ABD49FC58F53F368', 0x742180, 9488),
        ('FE031AF67ED048DE', 0x744700, 46928), ('9804ABA84566F431', 0x74FE80, 20624), ('CB9BD0241BB0DE67', 0x754F80, 53280))

class Stop(Exception): pass
_last = [0.0]; _lock = threading.Lock(); _running = set()
def progress(f, text):
    with _lock:
        _last[0] = max(_last[0], f); print('progress %.3f %s' % (_last[0], text), flush=True)
def low_priority():
    return {'creationflags': 0x00004000 | 0x08000000} if os.name == 'nt' else {}       # below normal, no console window
def run(cmd, log, cwd=None):
    with open(log, 'wb') as f:
        p = subprocess.Popen(cmd, stdout=f, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, cwd=cwd, **low_priority())
        with _lock: _running.add(p)
        try: code = p.wait()
        finally:
            with _lock: _running.discard(p)
    if code:
        tail = open(log, errors='replace').read()[-1500:]
        raise Stop('%s stopped with code %d (see %s)\n%s' % (os.path.basename(cmd[0]), code, log, tail))
def memory_gb():
    try:
        if os.name == 'nt':
            class M(ctypes.Structure): _fields_ = [('n', ctypes.c_ulong), ('load', ctypes.c_ulong)] + [(x, ctypes.c_ulonglong) for x in 'abcdefg']
            m = M(); m.n = ctypes.sizeof(m); ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m)); return m.b / 2**30      # free right now
        return os.sysconf('SC_AVPHYS_PAGES') * os.sysconf('SC_PAGE_SIZE') / 2**30
    except Exception: return 4.0

class Build:
    def __init__(s, a):
        s.kit, s.work, s.out, s.elf = (os.path.abspath(x) for x in (a.kit, a.work, a.out, a.elf))
        s.keep = os.path.join(os.path.dirname(s.out), 'parts'); s.tools = os.path.join(s.kit, 'tools'); s.logs = os.path.join(s.work, 'log'); s.a = a
        s.jobs = a.jobs or max(1, min(os.cpu_count() or 2, int(memory_gb() / 0.6)))
        for d in (s.work, s.logs): os.makedirs(d, exist_ok=True)
    def py(s, tool, *args): return [sys.executable, '-I', '-B', '-X', 'utf8', os.path.join(s.kit, 'run_tool.py'), os.path.join(s.tools, tool), *map(str, args)]
    def check(s):
        progress(0.0, 'Checking your game')
        try: s.data = open(s.elf, 'rb').read()
        except OSError as e: raise Stop('Cannot read EBOOT.elf: %s' % e)
        if s.data[:4] == b'SCE\0': raise Stop('This EBOOT is still encrypted. Decrypt it first (RPCS3: Utilities, Decrypt PS3 Binaries).')
        if s.data[:4] != b'\x7fELF': raise Stop('This is not an EBOOT.elf.')
        if hashlib.sha256(s.data).hexdigest() != SHA256: raise Stop('This is another version of the game. Only the European disc version (BCES00935, version 01.00) works, without an update installed.')
        free = shutil.disk_usage(s.work).free / 2**30
        if free < 3: raise Stop('Not enough disk space: 3 GB is needed, %.1f GB is free.' % free)
    def once(s, name, fn):
        """skip a step that a build that was stopped had finished already"""
        mark = os.path.join(s.work, name + '.done'); key = s.code_id()
        if os.path.exists(mark) and open(mark).read() == key: return
        fn(); open(mark, 'w').write(key)
    def kit_id(s):
        p = os.path.join(s.kit, 'kit.txt'); return open(p).read().strip() if os.path.exists(p) else '-'
    def code_id(s):
        """what the compiled game depends on: the lifter, the headers, the compiler, and how this script uses them"""
        p = os.path.join(s.kit, 'code.txt'); return (open(p).read().strip() if os.path.exists(p) else s.kit_id()) + ' %d %s %s' % (VERSION, s.a.chunk_lines, s.a.spu_opts)
    def parts(s):
        """the objects an earlier build kept, when they are all there and still fit this kit"""
        try: m = json.load(open(os.path.join(s.keep, 'parts.json')))
        except (OSError, ValueError): return None
        if not isinstance(m, dict) or m.get('code') != s.code_id() or not m.get('files'): return None
        r = []
        for n, size in m['files'].items():
            p = os.path.join(s.keep, os.path.basename(n))
            if not os.path.exists(p) or os.path.getsize(p) != size: return None
            r.append(p)
        return r
    def keep_parts(s):
        try:
            shutil.rmtree(s.keep, ignore_errors=True); os.makedirs(s.keep, exist_ok=True); m = {}
            for p in s.objects: n = os.path.basename(p); os.replace(p, os.path.join(s.keep, n)); m[n] = os.path.getsize(os.path.join(s.keep, n))
            json.dump({'code': s.code_id(), 'files': m}, open(os.path.join(s.keep, 'parts.json'), 'w'))
        except OSError as e: print('the parts could not be kept: %s' % e, flush=True); shutil.rmtree(s.keep, ignore_errors=True)
    # ------------------------------------------------------------------ PowerPC
    def lift_ppu(s):
        d = os.path.join(s.work, 'ppu'); shutil.rmtree(d, ignore_errors=True); os.makedirs(d); t = os.path.join(s.work, 'info'); os.makedirs(t, exist_ok=True)
        local = os.path.join(t, 'EBOOT.elf'); open(local, 'wb').write(s.data)
        run(s.py('ppu_loader.py', local, '-o', t), os.path.join(s.logs, 'loader.txt'))
        f = json.load(open(os.path.join(t, 'EBOOT.functions.json')))
        for x in f:
            if int(x['end'], 16) > STUBS_END: x['end'] = hex(STUBS_END)
        json.dump(f, open(os.path.join(t, 'functions.json'), 'w'))
        cmd = s.py('ppu_lifter.py', local, '--functions', os.path.join(t, 'functions.json'), '--hle-stubs', os.path.join(t, 'EBOOT.imports.json'),
                   '--code-end', hex(CODE_END), '--chunk-lines', s.a.chunk_lines, '-j', s.jobs)
        for h in HOOKS: cmd += ['--hook', hex(h)]
        run(cmd + ['-o', d], os.path.join(s.logs, 'ppu.txt'))
        sys.path.insert(0, s.kit); import params       # the list of the game's own values for Debug Mode
        open(os.path.join(d, 'params_recomp.cpp'), 'w').write(params.source(params.find(s.data, CODE_END)))
    # ------------------------------------------------------------------ SPU
    def lift_spu(s):
        sys.path.insert(0, s.tools)
        import lift_jobmods as L
        from wrap_spu_elf import wrap
        d = os.path.join(s.work, 'spu'); shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
        bits = os.path.join(s.work, 'spu_in'); shutil.rmtree(bits, ignore_errors=True); os.makedirs(bits)
        at = lambda ea, n: s.data[ea - 0x10000:ea - 0x10000 + n]; todo = []
        def add(name, elf, *opts):
            if isinstance(elf, bytes): p = os.path.join(bits, name + '.elf'); open(p, 'wb').write(elf); elf = p
            todo.append((name, s.py('spu_lifter.py', '--auto-functions', elf, '-o', os.path.join(d, name), '--symbol-prefix', name + '_', *opts)))
        def leaders(raw, hi, base):
            out = set(); w = lambda o: struct.unpack_from('>I', raw, o)[0]
            for o in range(0, hi - 4, 4):
                x = w(o)
                if (x >> 23) in (0x064, 0x060) or (x >> 21) in (0x1A8, 0x1AA):            # br, bra, bi, iret
                    k = o + 4
                    while k < hi and (w(k) >> 21) in (0x201, 0x001): k += 4               # nop/lnop
                    if k < hi and w(k) and (w(k) >> 21): out.add(base + k)
            return out
        def module(name, raw, base, entry, end, *opts, extra=()):
            e = sorted(a for a in leaders(raw, end - base, base) | {int(x, 16) for x in L.module_seeds(raw)} | set(extra) if base <= a < end)
            add(name, wrap(raw, base=base, entry=entry), '--return-entries', '--merge-chunks', '--code-end', hex(end), '--extra-funcs', ','.join(map(hex, e)), *opts)
        def code_end(raw, entry, base=0x4000):
            top = base + len(raw); w = lambda a: struct.unpack_from('>I', raw, a - base)[0]; seen = L.reachable(raw, {entry, base + 0x30}, top)
            while True:
                k = max(seen) + 4
                while k < top and (w(k) >> 21) in (0x201, 0x001): k += 4
                if k >= top: return k
                n = L.reachable(raw, {k}, top) - seen
                if any((w(a) >> 21) == 0 for a in n) or len(n) < 2: return max(seen) + 4
                seen |= n
        run(s.py('extract_spu_images.py', os.path.join(s.work, 'info', 'EBOOT.elf'), '-o', bits), os.path.join(s.logs, 'spu_images.txt'))
        images = sorted(glob.glob(os.path.join(bits, 'spu_*_at_*.elf')))
        if len(images) != 17: raise Stop('Found %d SPU programs instead of 17.' % len(images))
        for p in images: add(os.path.basename(p)[:-4], p, *s.a.spu_opts.split())
        add('spu_0017_wwspm_at_006FC500', wrap(at(*WWSPM), base=0xA00, entry=0xA00), '--return-entries'); todo[-1][1][todo[-1][1].index('--symbol-prefix') + 1] = 'spu_0017_wwspm_'
        for fp, ea, n in JOBS: module('job_' + fp, at(ea, n), 0x4000, 0x4000, 0x4000 + n)
        o = -1
        while (o := s.data.find(b'\xC0\xDE\xC0\xDE', o + 1)) >= 0:
            h = o - 0x20
            if h % 16: continue
            e, n = struct.unpack_from('>II', s.data, h + 0x10); raw = s.data[h:h + n - 32]; name = 'wws_%06X' % (h + 0x10000)
            module(name, raw, 0x4000, 0x4000 + e, max(L.module_code_end(raw, name), code_end(raw, 0x4000 + e)), '--reloc')
        ea, n, base, extra = KERNEL; raw = at(ea, n); end = base + n
        while struct.unpack_from('>I', raw, end - 4 - base)[0] >> 21 == 0: end -= 4
        module('kern_%X' % ea, raw, base, base, end, '--reloc', extra=extra)
        if len(todo) != 48: raise Stop('Found %d SPU programs instead of 48.' % len(todo))
        with cf.ThreadPoolExecutor(s.jobs) as ex:
            for i, _ in enumerate(ex.map(lambda t: run(t[1], os.path.join(s.logs, t[0] + '.txt')), todo)): progress(0.10 + 0.03 * i / 48, 'Translating the game (2 of 2)')
    # ------------------------------------------------------------------ compile and link
    def flags(s, lang):
        inc = os.path.join(s.kit, 'include'); r = ['--target=x86_64-w64-windows-gnu', '-nostdinc', '-D_WIN32_WINNT=0x0A00', '-DNTDDI_VERSION=0x0A000007', '-DPS3RECOMP_RSX_VULKAN',
            '-w', '-fno-strict-aliasing', '-fwrapv', '-msse4.1', '-O2']
        clang = os.path.join(s.kit, 'clang'); res = glob.glob(os.path.join(clang, 'lib', 'clang', '*', 'include')) or [os.path.join(inc, 'clang')]
        if lang == 'ppu': r += ['-std=gnu++20', '-ffp-contract=off', '-march=haswell', '-I' + os.path.join(s.work, 'ppu'), '-I' + os.path.join(inc, 'own')]
        else: r += ['-std=gnu17', '-mavx2', '-mfma', '-DSPU_FLOAT_RZ_X86', '-DSPU_LS_PROBES=0', '-DSPU_USE_DISPATCH_MT', '-I' + os.path.join(inc, 'ce', 'runtime', 'spu')]
        for x in ('ce/include', 'ce/runtime/ppu', 'ce/runtime/spu', 'ce/runtime/memory', 'ce/runtime/syscalls', 'ce/runtime/platform', 'ce/libs/video'): r.append('-I' + os.path.join(inc, *x.split('/')))
        r += ['-isystem', os.path.join(inc, 'extra')]
        if lang == 'ppu': r += ['-isystem', os.path.join(inc, 'c++'), '-isystem', os.path.join(inc, 'c++', 'x86_64-w64-mingw32')]
        return r + ['-isystem', res[0], '-isystem', os.path.join(inc, 'mingw'), '-include', 'compat_mingw.h']
    def tool(s, name):
        p = os.path.join(s.kit, 'clang', 'bin', name + ('.exe' if os.name == 'nt' else '')); return p if os.path.exists(p) else shutil.which(name) or name
    def compile(s):
        o = os.path.join(s.work, 'obj'); os.makedirs(o, exist_ok=True); todo = []; cc = s.tool('clang')
        for f in glob.glob(os.path.join(s.work, 'ppu', '*.cpp')): todo.append((os.path.getsize(f) * 1.0, 'ppu', f, os.path.join(o, os.path.basename(f)[:-4] + '.o')))
        for f in glob.glob(os.path.join(s.work, 'spu', '*', 'spu_recomp.c')): todo.append((os.path.getsize(f) * 0.4, 'spu', f, os.path.join(o, os.path.basename(os.path.dirname(f)) + '.o')))
        todo.sort(key=lambda t: (not t[2].endswith('params_recomp.cpp'), -t[0])); total = sum(t[0] for t in todo); done = [0.0]; s.objects = [t[3] for t in todo]; t0 = time.time(); new = [0.0]; fail = []
        fl = {}
        for lang in ('ppu', 'spu'):
            fl[lang] = os.path.join(s.work, lang + '.rsp'); open(fl[lang], 'w', encoding='utf-8').write('\n'.join('"%s"' % x.replace('\\', '/') for x in s.flags(lang)))
        def one(t):
            if fail: return
            size, lang, src, obj = t; fresh = not os.path.exists(obj)
            if fresh:
                try: run([cc, '@' + fl[lang], '-x', 'c++' if lang == 'ppu' else 'c', '-c', src, '-o', obj + '.tmp'], os.path.join(s.logs, os.path.basename(obj) + '.txt'))
                except Exception as e: fail.append(e); return
                os.replace(obj + '.tmp', obj)
            with _lock: done[0] += size; new[0] += size if fresh else 0
            left = (time.time() - t0) / new[0] * (total - done[0]) / 60 if new[0] > total * 0.04 else None
            progress(0.13 + 0.83 * done[0] / total, 'Building the game' + ('' if left is None else ', about %d min left' % (left + 1)))
        progress(0.13, 'Building the game')
        with cf.ThreadPoolExecutor(s.jobs) as ex: list(ex.map(one, todo))
        if fail: raise fail[0]
    def link(s):
        progress(0.97, 'Putting it together'); lib = os.path.join(s.kit, 'lib'); q = lambda p: '"%s"' % p.replace('\\', '/')
        order = open(os.path.join(lib, 'link.txt'), encoding='utf-8').read().split('\n'); r = []
        for x in order:
            x = x.strip()
            if x == '@GAME': r += [q(p) for p in sorted(s.objects)]
            elif x.startswith('@'): r.append(q(os.path.join(lib, x[1:])))
            elif x: r.append(x)
        tmp = s.out + '.tmp'; r += ['-L' + q(os.path.join(lib, 'sys')), '-o', q(tmp)]; p = os.path.join(s.work, 'link.rsp'); open(p, 'w', encoding='utf-8').write('\n'.join(r))
        run([s.tool('ld.lld'), '@' + p], os.path.join(s.logs, 'link.txt')); os.replace(tmp, s.out)
    def go(s):
        t0 = time.time(); s.check(); stamp = s.out + '.txt'; key = 'build %d kit %s' % (VERSION, s.kit_id())
        if os.path.exists(s.out) and os.path.exists(stamp) and open(stamp).read() == key: shutil.rmtree(s.work, ignore_errors=True); progress(1, 'Already built'); return
        if os.path.exists(stamp): os.remove(stamp)          # a build that is cut short must never look finished
        s.objects = s.parts()
        if s.objects:
            s.link(); open(stamp, 'w').write(key); shutil.rmtree(s.work, ignore_errors=True)
            progress(1, 'Ready to play'); print('updated in %.0f seconds' % (time.time() - t0), flush=True); return
        progress(0.01, 'Translating the game (1 of 2)'); s.once('ppu', s.lift_ppu)
        progress(0.10, 'Translating the game (2 of 2)'); s.once('spu', s.lift_spu)
        mark = os.path.join(s.work, 'obj', 'kit'); key2 = s.code_id()
        if not os.path.exists(mark) or open(mark).read() != key2:
            shutil.rmtree(os.path.dirname(mark), ignore_errors=True); os.makedirs(os.path.dirname(mark)); open(mark, 'w').write(key2)
        s.compile(); s.link(); open(stamp, 'w').write(key)
        if not s.a.no_parts and not s.a.keep: s.keep_parts()
        if not s.a.keep: shutil.rmtree(s.work, ignore_errors=True)
        progress(1, 'Ready to play'); print('built in %.1f minutes with %d at a time' % ((time.time() - t0) / 60, s.jobs), flush=True)

def main():
    here = os.path.dirname(os.path.abspath(__file__)); p = argparse.ArgumentParser(description='Builds Puppeteer.exe from your own EBOOT.elf')
    p.add_argument('--elf', required=True); p.add_argument('--out', required=True); p.add_argument('--kit', default=here); p.add_argument('--work', default=None)
    p.add_argument('--jobs', type=int, default=0); p.add_argument('--chunk-lines', type=int, default=30000); p.add_argument('--keep', action='store_true'); p.add_argument('--no-parts', action='store_true'); p.add_argument('--spu-opts', default='')
    p.add_argument('--only-lift', action='store_true'); a = p.parse_args(); a.work = a.work or os.path.join(os.path.dirname(os.path.abspath(a.out)), 'build')
    try:
        b = Build(a)
        if a.only_lift: b.check(); b.lift_ppu(); b.lift_spu(); return 0
        b.go(); return 0
    except Stop as e: print('error ' + str(e), flush=True); return 2
    except KeyboardInterrupt: return 3
    except OSError as e: print('error %s' % e, flush=True); return 2
if __name__ == '__main__': sys.exit(main())
