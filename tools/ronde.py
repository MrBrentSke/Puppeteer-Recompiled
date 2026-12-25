#!/usr/bin/env python3
# ronde.py <log> [maxscenes]: loopt het hele spel af, scene per scene (Linux). Uit: /tmp/ronde.txt en run/shots/r_*.png
import subprocess as S,time,os,sys,shutil,re,glob
R='/home/claude/pup/'; LOG=R+'run/'+sys.argv[1]; MAX=int(sys.argv[2]) if len(sys.argv)>2 else 400
U=open('/tmp/ronde.txt','a',buffering=1)
def z(*a): U.write(time.strftime('%H:%M:%S ')+' '.join(map(str,a))+'\n')
def fr():
    try: return int(open('/tmp/frame').read().split()[0])
    except Exception: return 0
def leeg(a):
    if a: open('/tmp/leeg','w').close()
    elif os.path.exists('/tmp/leeg'): os.remove('/tmp/leeg')
def leeft(): return S.run(['pgrep','-x','MyGameRecomp'],capture_output=True).returncode==0
def wf(n,mx=60):
    a=fr();t=time.time()
    while fr()-a<n and time.time()-t<mx: time.sleep(.2)
    return fr()-a
def lua(c,mx=4):
    try: os.remove('/tmp/lua.uit')
    except OSError: pass
    open('/tmp/lua.t','w').write(c); os.rename('/tmp/lua.t','/tmp/lua.in'); t=time.time()
    while time.time()-t<mx:
        if os.path.exists('/tmp/lua.uit'): time.sleep(.05); return open('/tmp/lua.uit').read().strip()
        time.sleep(.1)
    return None
def druk(m,n=3): S.run([R+'live.sh','druk',m,str(n)])
def stick(s):
    if s: open('/tmp/stick','w').write(s)
    elif os.path.exists('/tmp/stick'): os.remove('/tmp/stick')
def naam():
    r=lua('return get_currentlayername()')
    if not r: return None
    m=re.search(r'([a-zA-Z0-9]+_[A-Za-z0-9_]+|[a-z]\d\d\w*)',r.replace('ok 1','').replace('ok','')); return m.group(1) if m else r[-40:]
def foto(n): leeg(False); wf(3,25); time.sleep(.5); return S.run([R+'live.sh','foto',n],capture_output=True,text=True).stdout.split()[-1]
pos=[0]
def fouten():
    with open(LOG,'rb') as f: f.seek(pos[0]); d=f.read(); pos[0]+=len(d)
    c={}
    for l in d.decode('latin1').split('\n'):
        if re.search(r'unresolved|unimpl|\[slot\]|SIGSEGV|\[crash\]|not found|invalid|assert|unhandled|UNKNOWN|failed|not supported',l,re.I) and not re.search(r'program area|programmagebied',l):
            k=re.sub(r'0x[0-9a-fA-F]+|\b\d+\b','#',l)[:150]; c.setdefault(k,[0,l[:220]]); c[k][0]+=1
    for k,(n,l) in c.items(): z('   !',n,l)
def main():
    n=0; vorig=None; act=None; vast=0
    while n<MAX:
        if not leeft(): z('GESTOPT na',vorig); fouten(); return
        leeg(True); a=naam()
        if a is None:      # geen level: uitslag, keuzescherm of laden. Alleen kruisje.
            vast+=1; druk('0x4000',3); wf(45,10)
            if vast in (12,25): z('   geen level na',vorig,'kleuren',foto('w_%03d_%d'%(n,vast)))
            if vast%8==7: druk('0x2000',3); wf(30,8); druk('0x2000',3); wf(40,8)   # misschien in een menu beland
            if vast>40: z('VAST (geen level) na',vorig); fouten(); return
            continue
        if a==vorig:
            vast+=1
            if vast in (3,6,9,12,15): druk('0x4000',3)
            if vast in (5,11,17): druk('0x0008',3); wf(70); druk('0x0040',2); wf(14); druk('0x4000',3)
            if vast in (8,20): z('   nog eens springen in',a); lua('go_to_next_layer(1) return 1')
            if vast in (10,24): z('   blijft in',a,'kleuren',foto('w_%03d_%d'%(n,vast))); leeg(True)
            if vast>34: z('VAST in',a); fouten(); return
            wf(60,12); continue
        vast=0; n+=1; t=time.time(); vorig=a; b=wf(70,30)
        v=a[:3]
        if v!=act and re.match(r'a\d\d',v):
            act=v; d=R+'jobs/saves/'+v; shutil.rmtree(d,True); shutil.copytree(R+'run/gamedata/dev_hdd0/home/00000001/savedata/BCJS30078-SAVE_DATA',d); z('=== curtain',v)
        stick('255 128 128 128'); wf(15,10); druk('0x8000',3); wf(12,8); druk('0x4000',3); wf(12,8); stick("0 128 128 128"); wf(20,10); druk('0x1000',3); wf(12,8); stick(None)
        k=foto('r_%03d_%s'%(n,a)); leeg(True); z('%3d %-26s kleuren %s, %d beelden in %.0f s'%(n,a,k,fr(),time.time()-t)); fouten()
        r=lua('go_to_next_layer(1) return 1'); 
        if r is None: z('   springen: geen antwoord')
        wf(25,12)
    z('KLAAR')
main()
