"""stops a release that has a file in it that must never be shared"""
import os, sys
bad = [os.path.join(d, f) for d, _, ff in os.walk(sys.argv[1]) for f in ff if f.lower().endswith(('.iso', '.elf', '.self', '.img', '.dc', '.paz', '.sgb', '.sfo', '.edat', '.rap', '.pkg', '.rif', '.sav')) or f.lower() in ('puppeteer.exe', 'mygamerecomp.exe', 'eboot.bin', 'guest_programs.bin') or 'ppu_recomp_' in f or f == 'spu_recomp.c']
sys.exit('must not be published: ' + ', '.join(bad) if bad else 0)
