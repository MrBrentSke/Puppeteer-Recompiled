import struct,sys
d=open(sys.argv[1],'rb').read();k,v,n=struct.unpack_from('<III',d,8)
for i in range(n):
  ko,f,l,m,o=struct.unpack_from('<HHIII',d,20+16*i);key=d[k+ko:d.index(b'\0',k+ko)].decode();x=d[v+o:v+o+l]
  print(key,struct.unpack('<I',x)[0] if f==0x404 else x.rstrip(b'\0').decode('utf8','replace')[:120])
