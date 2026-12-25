#!/bin/bash
# Zet de WWS-jobverdeler om (rauwe SPU-module, 11520 bytes op EA 0x6FC500, laadt op LS 0xA00).
# Gebruik: wwspm.sh <ps3recomp-ce> <EBOOT.elf> <map voor SPU-uitvoer>
set -e
CE=$1; ELF=$2; OUT=$3/spu_0017_wwspm_at_006FC500; T=$(mktemp -d); mkdir -p "$OUT"
dd if="$ELF" of="$T/pm.bin" bs=1 skip=$((0x6fc500-0x10000)) count=11520 status=none
python3 "$CE/tools/wrap_spu_elf.py" "$T/pm.bin" --base 0xA00 --entry 0xA00 --out "$T/pm.elf"
python3 "$CE/tools/spu_lifter.py" --auto-functions "$T/pm.elf" -o "$OUT" --symbol-prefix spu_0017_wwspm_ --return-entries
echo "Voeg aan spu_workloads.c toe (beeld 18):"
echo '  spu_begin_image(18); spu_0017_wwspm_spu_recomp_register();'
echo '  spu_workload_register_img(0x44A974051D235D2DULL, spu_0017_wwspm_spu_func_00000A00, 18, "wwsjob-pm");'
