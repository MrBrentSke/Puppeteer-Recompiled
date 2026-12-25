#!/usr/bin/env python3
"""zetom.py: zet de losse SPURS-jobs (jobs/los/*.bin, LS 0x4000) en de 11 WWS-modules uit EBOOT.elf
(verplaatsbaar, --reloc) om naar C. Extra ingangen: het begin van elk stuk code na een sprong zonder
terugkeer (doelen van switch-tabellen) en de adressen uit jobs/ingangen.txt (img-naam adres, uit het logboek)."""
import sys,os,struct,glob,subprocess,hashlib,collections
T='ce/tools'; sys.path.insert(0,T)
import lift_jobmods as L
from wrap_spu_elf import wrap
BASE=0x4000
extra=collections.defaultdict(set)
if os.path.exists('jobs/ingangen.txt'):
    for r in open('jobs/ingangen.txt'):
        n,a=r.split()[:2]; extra[n].add(int(a,16))
def leiders(raw,lo,hi):
    out=set(); W=lambda o: struct.unpack_from('>I',raw,o)[0]
    for o in range(lo,hi-4,4):
        w=W(o)
        if (w>>23) in (0x064,0x060) or (w>>21) in (0x1A8,0x1AA):   # br, bra, bi, iret
            k=o+4
            while k<hi and (W(k)>>21) in (0x201,0x001): k+=4        # nop/lnop
            if k<hi and W(k) and (W(k)>>21)!=0: out.add(BASE+k)
    return out
def til(raw,naam,entry,end,opts):
    d='proj/spu/'+naam; os.makedirs(d,exist_ok=True); open('/tmp/j.elf','wb').write(wrap(raw,base=BASE,entry=entry))
    ent=sorted(a for a in leiders(raw,0,end-BASE)|{int(x,16) for x in L.module_seeds(raw)}|extra[naam] if BASE<=a<end)
    r=subprocess.run([sys.executable,T+'/spu_lifter.py','--auto-functions','/tmp/j.elf','-o',d,'--symbol-prefix',naam+'_','--return-entries','--merge-chunks',
        '--code-end',hex(end),'--extra-funcs',','.join(map(hex,ent))]+opts,capture_output=True,text=True)
    if r.returncode: sys.exit(naam+r.stderr[-2000:])
    u=[x.strip() for x in r.stdout.splitlines() if 'unsupported' in x or 'function(s)' in x]
    print(naam,'entry=%X end=%X van %X extra=%d'%(entry,end,BASE+len(raw),len(ent)),u)
def codeeinde(raw,entry):
    """Een voorbij de laatste instructie: alles wat bereikbaar is, plus functies die er direct achter staan
    (alleen via een aanwijzer bereikt), tot het eerste stuk dat geen code kan zijn (bevat een stop/0-woord)."""
    top=BASE+len(raw); W=lambda a: struct.unpack_from('>I',raw,a-BASE)[0]
    seen=L.reachable(raw,{entry,BASE+0x30},top); overgeslagen=0
    while True:
        k=max(seen)+4
        while k<top and (W(k)>>21) in (0x201,0x001): k+=4
        if k>=top: return k
        n=L.reachable(raw,{k},top)-seen
        if any((W(a)>>21)==0 for a in n) or len(n)<2: return max(seen)+4
        seen|=n
wat=sys.argv[1:] or ['jobs','wws']
if 'jobs' in wat:
    for f in sorted(glob.glob('jobs/los/*.bin')):
        raw=open(f,'rb').read(); n=os.path.basename(f)[:-4]
        til(raw,n,BASE,BASE+len(raw),[])
if 'wws' in wat:
    elf=open('EBOOT.elf','rb').read(); reg=[]; o=-1; seen={}
    while (o:=elf.find(b'\xC0\xDE\xC0\xDE',o+1))>=0:
        h=o-0x20
        if h%16: continue
        e,sz=struct.unpack_from('>II',elf,h+0x10); raw=elf[h:h+sz-32]; ea=h+0x10000
        naam='wws_%06X'%ea; end=L.module_code_end(raw,naam) ; end=max(end,codeeinde(raw,BASE+e))
        til(raw,naam,BASE+e,end,['--reloc']); reg.append((naam,ea,end-BASE))
    open('proj/puppeteer/puppeteer_wws.inc','w').write(''.join('W(%s, 0x%08Xu, 0x%Xu)\n'%r for r in reg))
