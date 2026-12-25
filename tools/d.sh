#!/bin/bash
# d.sh <masker hex> [keer]: knop in het debugmenu (alleen in de testversie)
for i in $(seq 1 ${2:-1}); do echo $1 > /tmp/dk~; mv /tmp/dk~ /tmp/dk; for k in $(seq 1 100); do [ -f /tmp/dk ] || break; sleep 0.05; done; done
