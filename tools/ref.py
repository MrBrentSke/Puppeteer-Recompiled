# ref.py: strings en verwijzingen. gebruik: ref.py s <van> <tot> (adressen) | x <adres..> (wie verwijst) | t <tekst..>
import sys,struct,pickle,os
d=open('/home/claude/pup/EBOOT.elf','rb').read()
u=lambda o:struct.unpack('>I',d[o:o+4])[0]
# program headers
ph=[]; phoff=struct.unpack('>Q',d[32:40])[0]; n=struct.unpack('>H',d[56:58])[0]
for i in range(n):
    t,f,off,va,pa,fs,ms,al=struct.unpack('>IIQQQQQQ',d[phoff+56*i:phoff+56*i+56])
    if t==1: ph.append((va,off,fs,ms))
def off(a):
    for va,o,fs,ms in ph:
        if va<=a<va+fs: return a-va+o
def cstr(a):
    o=off(a)
    if o is None: return None
    e=d.index(b'\0',o); return d[o:e]
TOC=0x78B878
def build():
    X={}
    # data-pointers
    for va,o,fs,ms in ph:
        if va>=0x5e653c or True:
            for k in range(0,fs-3,4):
                v=u(o+k)
                if 0x10000<=v<0x1000000 and (va+k>=0x5e653c): X.setdefault(v,[]).append(('D',va+k))
    # code: lis/addi, lwz toc
    regs={}
    for a in range(0x10000,0x5e653c,4):
        w=u(off(a)); op=w>>26; rt=(w>>21)&31; ra=(w>>16)&31; im=w&0xffff; s=im-65536 if im&0x8000 else im
        if w==0x4e800020: regs={}
        if op==15:
            regs[rt]=((s<<16)+(TOC if ra==2 else 0 if ra==0 else regs.get(ra,0) if ra in regs else -1<<40)); 
            if regs[rt]<0: regs.pop(rt)
        elif op in(12,13) and ra in regs: v=regs[ra]+s; X.setdefault(v,[]).append(('C',a)); regs[rt]=v
        elif op==24 and im==0:
            if rt in regs: regs[ra]=regs[rt]
            else: regs.pop(ra,None)
        elif op==24 and rt in regs: v=regs[rt]|im; X.setdefault(v,[]).append(('C',a)); regs[ra]=v
        elif op==14 and ra==2: X.setdefault(TOC+s,[]).append(('C',a)); regs[rt]=TOC+s
        elif op==14 and ra in regs: v=regs[ra]+s; X.setdefault(v,[]).append(('C',a)); regs[rt]=v
        elif op in(32,34,40,42,48,50,36,38,44,52) or op in (58,62):
            if op in(58,62): s&=~3
            b=TOC if ra==2 else regs.get(ra)
            if b is not None: X.setdefault(b+s,[]).append(('L' if op not in(36,38,44,52,62) else 'S',a))
            if op in(32,34,40,42,58): regs.pop(rt,None)
            if op==32 and b is not None and 0x780000<=b+s<0x7a0000:
                o=off(b+s)
                if o: 
                    regs[rt]=u(o); X.setdefault(u(o),[]).append(('T',a))
        elif op in (31,): regs.pop(rt,None) if False else None
    pickle.dump(X,open('/tmp/x.pkl','wb'))
if not os.path.exists('/tmp/x.pkl'): build()
X=pickle.load(open('/tmp/x.pkl','rb'))
import bisect
F=sorted(int(x,16) for x in open('/tmp/funcs.txt').read().split()) if os.path.exists('/tmp/funcs.txt') else []
def fn(a):
    i=bisect.bisect_right(F,a)-1; return F[i] if i>=0 else 0
def show(a):
    return ' '.join('%s%x(f%x)'%(k,p,fn(p)) if k!='D' else 'D%x'%p for k,p in X.get(a,[]))
if __name__=='__main__':
    m=sys.argv[1]
    if m=='s':
        a,b=int(sys.argv[2],16),int(sys.argv[3],16)
        while a<b:
            o=off(a)
            if d[o]==0: a+=1; continue
            s=cstr(a)
            print('%x %-40s %s'%(a,s.decode('latin1')[:80],show(a))); a+=len(s)
    if m=='x':
        for q in sys.argv[2:]: q=int(q,16); print('%x: %s'%(q,show(q)))
    if m=='t':
        for q in sys.argv[2:]:
            i=-1
            while (i:=d.find(q.encode('latin1')+b'\0',i+1))>=0:
                for va,o,fs,ms in ph:
                    if o<=i<o+fs: print('%x %s: %s'%(i-o+va,q,show(i-o+va)))
