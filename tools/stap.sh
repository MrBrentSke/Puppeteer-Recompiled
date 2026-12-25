w(){ a=$(cat /tmp/frame); for i in $(seq 1 ${2:-90}); do [ $(( $(cat /tmp/frame) - a )) -ge $1 ] && break; sleep .3; done; }
l(){ rm -f /tmp/lua.uit; echo "$1" > /tmp/lua.t; mv /tmp/lua.t /tmp/lua.in; for i in $(seq 1 25); do [ -f /tmp/lua.uit ] && break; sleep .2; done; echo "$(cat /tmp/frame) $(cat /tmp/lua.uit 2>/dev/null)"; }
d(){ touch /tmp/leeg; ./live.sh druk $1 3; w ${2:-30}; }
f(){ rm -f /tmp/leeg; w 3; ./live.sh foto $1; touch /tmp/leeg; }
P='local n="" local function f(c) if get_name(c)=="pl_sprite" or get_name(c)=="pl_KUTARO" then local x,y,z=get_pos(c) n=n..get_name(c)..string.format(" %.2f %.2f %.2f; ",x,y,z) end end each_ch(f) return n'
naarscene(){ for i in $(seq 1 14); do r=$(l 'return get_currentlayername()'); echo "$r"; case "$r" in *$1*) return;; *ok*) l 'go_to_next_layer(1) return 1' >/dev/null;; *) d 0x4000 20;; esac; w 60; done; }
