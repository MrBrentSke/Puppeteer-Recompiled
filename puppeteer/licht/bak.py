#!/usr/bin/env python3
# bak.py: zet de shaders (*.hlsl) om naar licht_shaders.inc
import os
d=os.path.dirname(os.path.abspath(__file__)); o=['/* gemaakt met licht/bak.py -- niet met de hand wijzigen */']
for n in('kop','ao','veeg','bundel','klein','groot','samen','spiegel'):
    o.append('static const char* const S_%s =\n'%n.upper()+'\n'.join('"%s\\n"'%l.replace('\\','\\\\').replace('"','\\"') for l in open(f'{d}/{n}.hlsl').read().splitlines())+';')
open(f'{d}/../licht_shaders.inc','w').write('\n'.join(o)+'\n')
