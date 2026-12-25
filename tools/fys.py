import sys,collections,bisect
rows=[]; 
for l in open(sys.argv[1]):
    if l[0] in '#T': continue
    k,w,a,b,t0,t1=l.split(); rows.append((float(t0)/1e3,float(t1)/1e3,int(k),int(w),int(a,16),int(b,16)))
rows.sort(); F=float(sys.argv[2]) if len(sys.argv)>2 else 48
runs=[r for r in rows if r[2]==19]; st=[r[0] for r in runs]
c=collections.Counter(); 
for r in rows:
    if r[2]==15 and r[3]==5 and r[4]==0x91066667:
        i=bisect.bisect_left(st,r[0]-60); best=None
        for q in runs[i:]:
            if q[0]>r[1]: break
            o=min(q[1],r[1])-max(q[0],r[0])
            if q[4]!=1 and q[4]!=17 and o>0 and (best is None or o>best[0]): best=(o,q[4])
        c[best[1] if best else 0]+=r[1]-r[0]
print('fysica wacht op img:',[(k,round(v/F,1)) for k,v in c.most_common()])
N={16:'pick',17:'load',18:'turn',19:'run',20:'after',21:'sigwait'}
for k in N:
    d=collections.defaultdict(list)
    for r in rows:
        if r[2]==k: d[r[4]].append(r[1]-r[0])
    print(N[k],{i:(round(len(v)/F),'som %.1f p50 %.3f p90 %.3f'%(sum(v)/F,sorted(v)[len(v)//2],sorted(v)[len(v)*9//10])) for i,v in sorted(d.items()) if i<64})
