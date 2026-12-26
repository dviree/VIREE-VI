"""Read-only check of the two Focus setter signatures against a local 003 executable."""
import re
import sys
from pathlib import Path
import match_builds

def check(code, base, header):
    rows = re.findall(r'FM_SETATTR \+ (\w+)u, \{ ([^}]+) \}', header)
    if len(rows) != 2:
        raise ValueError('expected two marker definitions')
    ok = True
    for offset, raw in rows:
        at = int(offset, 0)
        sig = bytes(int(x, 16) for x in raw.split(','))
        if len(sig) != 12:
            raise ValueError('unexpected marker length')
        found = code.find(sig)
        matches = code[at:at+len(sig)] == sig
        ok &= matches
        print(f'{base+at:#010x}:', 'OK' if matches else 'MISMATCH',
              'first match:', hex(base+found) if found >= 0 else 'none')
    return ok

if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit('usage: python3 tools/check_focus_setter.py eboot.bin')
    payload = Path(__file__).resolve().parents[1] / 'payload'
    base = int(re.search(r'#define FM_SETATTR (0x[0-9a-fA-F]+)', (payload/'focus_code.h').read_text()).group(1),16)
    text, va = match_builds.text(sys.argv[1])
    if va or not check(text[base:base+512], base, (payload/'focus_meter.h').read_text()):
        sys.exit('STOP: setter mismatch')
