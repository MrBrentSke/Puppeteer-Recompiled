# tbtest.py: tussenbeelden raden uit beeld i-1 en i+1 en vergelijken met het echte beeld i (vraagt een lopend spel op Linux)
import numpy as np,sys,os,time
def rd(n):
    d=open(n,'rb').read(); h=d.index(b'255\n')+4; return np.frombuffer(d[h:],np.uint8).reshape(720,1280,3).astype(np.float32)/255
L=[int(x) for x in sys.argv[1:]] or list(range(2,34,4))
os.makedirs('/tmp/uit',exist_ok=True)
if os.path.exists('/tmp/tbklaar'): os.remove('/tmp/tbklaar')
open('/tmp/tb~','w').write(''.join('/tmp/rec/%04d.ppm /tmp/rec/%04d.ppm /tmp/uit/%04d.ppm\n'%(i-1,i+1,i) for i in L)); os.rename('/tmp/tb~','/tmp/tb')
t=time.time()
while not os.path.exists('/tmp/tbklaar') and time.time()-t<300: time.sleep(.3)
psnr=lambda a,b:-10*np.log10(((a-b)**2).mean())
r=[]
for i in L:
    a,m,b,u=[rd(p) for p in ('/tmp/rec/%04d.ppm'%(i-1),'/tmp/rec/%04d.ppm'%i,'/tmp/rec/%04d.ppm'%(i+1),'/tmp/uit/%04d.ppm'%i)]
    r.append((psnr(a,m),psnr((a+b)/2,m),psnr(u,m))); print(i,'herhaal %.2f  mengen %.2f  tussenbeeld %.2f dB'%r[-1])
print('gemiddeld %.2f %.2f %.2f'%tuple(np.mean(r,0)))
