import sys,struct
d=open('/home/claude/pup/EBOOT.elf','rb').read()
t={int(x,16) for x in sys.argv[1:]}
base=0x10000
for off in range(0,0x5e653c-base,4):
    w=struct.unpack('>I',d[off:off+4])[0]
    if w>>26==18 and not w&2:
        a=(w&0x3fffffc); a=a-0x4000000 if a&0x2000000 else a
        tgt=(base+off+a)&0xffffffff
        if tgt in t: print(hex(base+off),'->',hex(tgt),'bl' if w&1 else 'b')
