#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
as --64 --defsym FOCUS_EXTRA=1 -o "$tmp/f.o" asm/focus.s
objcopy --redefine-sym _start=run_focus "$tmp/f.o"
gcc -Wall -Wextra -Werror -O2 -no-pie -Wl,-z,noexecstack tests/focus_extra.c "$tmp/f.o" -o "$tmp/test"
"$tmp/test"
PYTHONPATH=tools python3 - <<'PY'
import focus,focus_profile
syms=dict(SETSTAT=1,GETPED=2,SETRANK=3,SKILL=focus.SYMS['SKILL'])
assert 'FM_EXTRA' not in focus.text()
assert 'FM_CHECK' in focus.text((syms,{k:bytes(32) for k in syms}))
try:
    focus_profile.match(b'',b'')
except ValueError:
    pass
else:
    raise AssertionError("invalid input accepted")
PY
