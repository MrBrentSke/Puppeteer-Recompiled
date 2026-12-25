"""Lees een 'segs'-bestand (EDGE zlib) en pak het uit."""
import struct,zlib,sys
def unpack(d):
    assert d[:4]==b'segs'
    ver,typ,n,full,z=struct.unpack_from('>BBHII',d,4)
    out=bytearray()
    for i in range(n):
        zs,s,off=struct.unpack_from('>HHI',d,16+8*i); s=s or 65536; comp=off&1; off&=~1
        zs=zs or 65536
        c=d[off:off+zs]
        out+= zlib.decompress(c,-15) if comp else d[off:off+s]
    return (ver,typ,n,full,z),bytes(out)
if __name__=='__main__':
    for p in sys.argv[1:]:
        d=open(p,'rb').read(); h,o=unpack(d); print(p.split('/')[-1],h,len(d),'->',len(o),'OK' if len(o)==h[3] else 'FOUT'); open('/tmp/'+p.split('/')[-1]+'.raw','wb').write(o); print(o[:96].hex())
