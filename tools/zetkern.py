#!/usr/bin/env python3
"""zetkern.py: rekenblok dat taak spu_0008 (img 9) zelf inlaadt: EA 0x6FBB80, 0x910 bytes, LS 0x5980."""
import sys; sys.argv=[sys.argv[0],'niets']
import zetom as Z
Z.BASE=0x5980; EA=0x6FBB80; N=0x910
raw=open('EBOOT.elf','rb').read()[EA-0x10000:EA-0x10000+N]
import struct
end=0x5980+N
while struct.unpack_from('>I',raw,end-4-0x5980)[0]>>21 in (0,): end-=4
Z.extra['kern_6FBB80']|={0x5980,0x5ED8,0x5EEC}
Z.til(raw,'kern_6FBB80',0x5980,end,['--reloc'])
