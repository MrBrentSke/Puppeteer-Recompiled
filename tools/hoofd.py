import collections,subprocess,sys
maps=[]
for l in open('/tmp/profmaps'):
    p=l.split(); a,b=[int(x,16) for x in p[0].split('-')]; maps.append((a,b,int(p[2],16),p[5] if len(p)>5 else '?'))
base=min(m[0] for m in maps if m[3].endswith('MyGameRecomp'))
def mod(x):
    for a,b,o,n in maps:
        if a<=x<b: return n
    return '?'
S=[l.split() for l in open('/tmp/prof.txt')]; thr=dict(l.split()[:2] for l in open('/tmp/profthr') if len(l.split())>1)
pcs={int(x,16) for s in S for x in s[1:] if x!='(nil)'}; me={}; m2={}
for p in pcs: m2[p]=mod(p).split('/')[-1]
L=[p for p in pcs if m2[p]=='MyGameRecomp']
sym=[]
for l in subprocess.run(['nm','-n','-C','--defined-only','/home/claude/pup/bv/MyGameRecomp'],capture_output=True,text=True).stdout.splitlines():
    q=l.split(' ',2)
    if q[1] in 'tTwW': sym.append((int(q[0],16),q[2]))
import bisect; ad=[a for a,_ in sym]
def nm(p): 
    if m2[p]!='MyGameRecomp': return '<'+m2[p]+'>'
    i=bisect.bisect_right(ad,p-base)-1; return sym[i][1] if i>=0 else '?'
f=collections.Counter(); m=collections.Counter(); t=collections.Counter(); ch=collections.Counter()
for s in S:
    b=[int(x,16) for x in s[1:] if x!='(nil)']; 
    if not b: continue
    names=[nm(x) for x in b]
    lv='lvp' in ''.join(m2[x] for x in b) or 'llvm' in thr.get(s[0],'') or m2[b[0]]=='?'
    k='GPU-software' if lv else 'spel'
    m[k]+=1
    if lv: continue
    t[thr.get(s[0],'(kort)')+' '+s[0] if s[0] in thr else '(korte draden)']+=1; f[names[0]]+=1; ch[' < '.join(names[:4])]+=1
tot=m['spel']; print(m, 'spel-cpu s:',tot*0.004)

tt=collections.Counter(); w=collections.Counter()
for s in S:
    tt[s[0]]+=1
    if any(nm(int(x,16)).startswith('func_') for x in s[1:] if x!='(nil)'): w[s[0]]+=1
for t0,_ in w.most_common(3):
    print('== draad',t0,thr.get(t0),tt[t0]*.004,'s'); c=collections.Counter(); g=collections.Counter()
    for s in S:
        if s[0]!=t0: continue
        n=[nm(int(x,16)) for x in s[1:] if x!='(nil)']; c[n[0][:60]]+=1; g[' < '.join(x[:44] for x in n[:4])]+=1
    for n,v in c.most_common(16): print('  %5.2f s %s'%(v*.004,n))
    for n,v in g.most_common(12): print('     %5.2f s %s'%(v*.004,n))
