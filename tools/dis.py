import sys
sys.path.insert(0,'/home/claude/pup/ce/tools')
from ppu_disasm import disassemble_bytes
import json
d=open('/home/claude/pup/EBOOT.elf','rb').read()
st=json.load(open('/home/claude/pup/out/stubnames.json')); st={int(k,16):v for k,v in st.items()}
for r in sys.argv[1:]:
    a,b=[int(x,16) for x in r.split('-')]
    print('==',r)
    for i in disassemble_bytes(d[a-0x10000:b-0x10000],a):
        o=i.operands; 
        try: o+=' ; '+st[int(o,16)] if int(o,16) in st else ''
        except: pass
        print(hex(i.addr),i.mnemonic,o)
