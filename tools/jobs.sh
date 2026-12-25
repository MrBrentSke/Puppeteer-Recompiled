#!/bin/bash
# jobs.sh: zoek de losse SPURS-jobs in EBOOT.elf (zoekjobs.c, op vingerafdruk) en zet ze om op LS 0x4000.
# Uitvoeren in de map met EBOOT.elf; ce = ps3recomp-ce, proj = de port. Registratie: puppeteer/puppeteer_jobs.cpp.
set -e
mkdir -p jobs/los; gcc -O3 "$(dirname "$0")/zoekjobs.c" -o jobs/zoekjobs; ./jobs/zoekjobs
python3 "$(dirname "$0")/zetom.py"   # zet ze om, samen met de 11 WWS-modules
