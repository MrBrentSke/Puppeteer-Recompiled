#!/bin/bash
# Zet de spelcode opnieuw om; argumenten: extra --hook adressen
cd /home/claude/pup
python3 ce/tools/ppu_lifter.py EBOOT.elf --functions out/functions.trim.json --hle-stubs out/EBOOT.imports.json --code-end 0x5e653c --chunk-lines 100000 --hook 0x20670 --hook 0x46C560 --hook 0x48C37C --hook 0x24030 --hook 0x4742D0 --hook 0x97B30 --hook 0x3821BC --hook 0x43E20 --hook 0x5BBA24 --hook 0x5E3C1C "$@" -o proj/recompiled > lift.log 2>&1; grep 'files changed' lift.log
