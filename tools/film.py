#!/usr/bin/env python3
# film.py <save> <log> stap...   stap: naar=<scene> | wacht=<n> | film=<naam>,<spelbeelden>[,invoer] | hud=uit | lua=<code> | foto=<naam>
import subprocess as S,time,os,sys,re
R='/home/claude/pup/'; os.makedirs('/tmp/clips',exist_ok=True); T0=time.time()
def z(*a): print('%4d'%(time.time()-T0),*a,flush=True)
def fr():
    try: return int(open('/tmp/frame').read().split()[0])
    except Exception: return 0
def leeg(a):
    if a: open('/tmp/leeg','w').close()
    elif os.path.exists('/tmp/leeg'): os.remove('/tmp/leeg')
def wf(n,mx=120):
    a=fr();t=time.time()
    while fr()-a<n and time.time()-t<mx: time.sleep(.1)
def lua(c,mx=6):
    try: os.remove('/tmp/lua.uit')
    except OSError: pass
    open('/tmp/lua.t','w').write(c); os.rename('/tmp/lua.t','/tmp/lua.in'); t=time.time()
    while time.time()-t<mx:
        if os.path.exists('/tmp/lua.uit'): time.sleep(.05); return open('/tmp/lua.uit').read().strip()
        time.sleep(.1)
def pad(s): open(R+'run/pad.txt','w').write(s)
def druk(m,n=3): pad('%s %d'%(m,n))
def naam():
    r=lua('return get_currentlayername()'); m=re.search(r'(a\d\d\w*)',r or ''); return m.group(1) if m else None
def naar(doel,mx=480):
    t=time.time(); leeg(True); v=None; vast=0
    while time.time()-t<mx:
        a=naam()
        if a and re.search(doel,a): z('in',a,'beeld',fr()); return True
        if a is None: druk('0x4000'); wf(40,10); continue
        if a!=v: v=a; vast=0; z('  langs',a); wf(30,20); lua('go_to_next_layer(1) return 1'); wf(40,20); continue
        vast+=1
        if vast in(3,7,11): druk('0x4000')
        if vast in(5,12): lua('go_to_next_layer(1) return 1')
        wf(30,12)
    z('NIET bereikt',doel,'nu',v); return False
def muis(c):
    x,y=c.split(); S.run('DISPLAY=:77 xdotool mousemove_relative -- %s %s'%(x,y),shell=True)
def film(n,k,inv=None):
    leeg(False); wf(1,20); open('/tmp/film.t','w').write('%d /tmp/clips/%s.mp4\n'%(k,n)); os.rename('/tmp/film.t','/tmp/film'); a=fr(); t=time.time(); i=0; L=inv.split(';') if inv else []
    while not os.path.exists('/tmp/clips/%s.mp4'%n) and time.time()-t<k*6+60:
        if i<len(L):
            w,c=L[i].split(':')
            if fr()-a>=int(w): (muis(c[1:]) if c[0]=='M' else pad(c)); i+=1
        time.sleep(.05)
    leeg(True); z('film',n,k,'beelden in %.0f s'%(time.time()-t))
sv,lg=sys.argv[1:3]; env=['RSX_SCALE=1.5','TEXTUREN=ps3']+os.environ.get('EXTRA','').split()+(['INVOER=1'] if os.environ.get('INVOER') else [])
if sv!='-':
    S.run(R+'live.sh stop',shell=True); S.run('SAVE=jobs/saves/%s LV=%s ./naar3.sh %s %s'%(sv,sv,lg,' '.join(env)),shell=True,cwd=R,stdout=S.DEVNULL); z('level geladen')
for s in sys.argv[3:]:
    k,_,v=s.partition('=')
    if k=='naar': naar(v)
    elif k=='wacht': leeg(True); wf(int(v))
    elif k=='hud': lua('Hud_off() return 1'); lua('set_visible_hud(false) return 1')
    elif k=='lua': z(lua(v))
    elif k=='pad': pad(v)
    elif k=='foto': leeg(False); wf(3,60); S.run([R+'live.sh','foto',v]); leeg(True)
    elif k=='film': p=v.split(',',2); film(p[0],int(p[1]),p[2] if len(p)>2 else None)
