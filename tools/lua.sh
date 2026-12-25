#!/bin/bash
# lua.sh '<code>': voert Lua uit in het draaiende spel
rm -f /tmp/lua.uit; printf '%s' "$1" > /tmp/lua.t; mv /tmp/lua.t /tmp/lua.in
for i in $(seq 1 100); do [ -f /tmp/lua.uit ] && { cat /tmp/lua.uit; exit; }; sleep 0.2; done; echo "(geen antwoord)"
