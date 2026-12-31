#!/bin/bash
# Every check and test of the payload, those that don't need each other at the same time. Arguments: more commands to run beside them.
# The logs come in order at the end; one that fails fails all.
cd "$(dirname "$0")/.." || exit 1
D=$(mktemp -d); n=0; pids=()
run() { local i=$((n++)); echo "$1" > "$D/$i.cmd"; bash -c "$1" > "$D/$i.log" 2>&1 & pids+=($!); }
CXX="g++ -std=c++20 -O2 -fno-exceptions -fno-rtti -w -Ipayload -pthread"
c="true"; for t in gen_payload b3 station focus speed saves leonida calls eyes phone; do c="$c && python3 tools/$t.py --check"; done; run "$c"
run "python3 tests/emulate_payload.py && python3 tests/emulate_station.py && python3 tests/emulate_focus.py && python3 tests/emulate_speed.py && python3 tests/emulate_saves.py && python3 tests/emulate_leonida.py && python3 tests/emulate_calls.py"
run "python3 tests/emulate_eyes.py && python3 tests/emulate_phone.py && python3 tests/check_npc_rvas.py && python3 tests/emulate_b3.py"
run "gcc -w -Itests/ptwalk_sdk -Ipayload/core tests/ptwalk_host.c -o $D/ptw -lpthread && $D/ptw"
# This one goes by the clock: what only counts gives way to it (nice).
run "gcc -w -Ipayload -Ipayload/core tests/payload_host.c -o $D/host -lpthread && $D/host"
run "$CXX tests/nitro_host.cpp payload/own/nitro.cpp -o $D/nitro && nice -n 19 $D/nitro"
run "$CXX tests/racecraft_host.cpp -o $D/craft && $D/craft"
run "$CXX tests/learned_host.cpp payload/own/learn.cpp -o $D/learned && $D/learned"
run "$CXX tests/wheels_host.cpp -o $D/wheels && $D/wheels"
run "$CXX tests/own_host.cpp payload/own/driver.cpp -o $D/own && seq 0 34 | nice -n 19 xargs -P 4 -I{} $D/own {}"
for x in "$@"; do run "$x"; done
bad=0
for i in "${!pids[@]}"; do
    if wait "${pids[$i]}"; then r=0; else r=$?; bad=1; fi
    echo "::group::$(cut -c1-150 "$D/$i.cmd") -> $r"; cat "$D/$i.log"; echo "::endgroup::"
    [ $r = 0 ] || { echo "FAILED ($r): $(cat "$D/$i.cmd")"; grep -h "^FAIL \|error:" "$D/$i.log"; }
done
rm -rf "$D"; exit $bad
