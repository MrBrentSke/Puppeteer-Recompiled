# schoon.py <in-map> <uit-map>: haalt regels weg waarvan het tekenprogramma geen programma is (geheugen dat net gewisseld werd)
import struct,re,sys,os
I,O=sys.argv[1:3]; d=open(I+'/guest_programs.bin','rb').read(); o=0; P={}
while o+16<=len(d):
    m,k,lo,hi=struct.unpack('<4I',d[o:o+16]); n=k&0xffffff; P[(chr(k>>24),hi<<32|lo)]=(d[o:o+16+n]); o+=16+n
def deel(p): g=[p[i:i+16] for i in range(0,len(p),16)]; return sum(x[6]==0x1c and x[7]&0xfc==0x9c for x in g)/len(g), g[0][6]==0x1c
goed=[];weg=[];houd=set()
for l in open(I+'/guest_pipelines.txt'):
    v=int(re.search(r'vp=([0-9a-f]+)',l)[1],16); f=int(re.search(r'fp=([0-9a-f]+)',l)[1],16); q,e=deel(P[('F',f)][16:])
    if e and q>=.25: goed.append(l); houd|={('V',v),('F',f)}
    else: weg.append((len(P[('F',f)])-16,round(q,2),e,P[('F',f)][16:32].hex()))
os.makedirs(O,exist_ok=True); open(O+'/guest_pipelines.txt','w').writelines(goed); open(O+'/guest_programs.bin','wb').write(b''.join(P[k] for k in P if k in houd))
print(len(goed),'goed',len(weg),'weg'); [print(*x) for x in weg]
print('laagste goede:',sorted((round(deel(P[k][16:])[0],2),len(P[k])-16) for k in houd if k[0]=='F')[:8])
