"""Cross-check the NAS matcher against the relocated 002 XML and synthetic callers."""
import contextlib
import io
from pathlib import Path
import random
import re
import struct
import sys
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import match_builds as mb

code, data = mb.npc_targets()
xml = ET.parse(ROOT / 'src/PPSA38500.xml')
cave, hook = xml.find(".//Metadata[@Name='No clothing (Nearby NPCs)']/PatchList")
assert code['NPC hook'] == int(hook.get('Address'), 16) - 0x400000 == 0x6c7c244
assert code['control SETSTAT (want 19d09a0)'] == 0x1a4aa80
base = int(cave.get('Address'), 16) - 0x400000
blob = bytes.fromhex(cave.get('Value'))
refs = {base + m.end() + struct.unpack('<i', m[1])[0]
        for m in re.finditer(rb'[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](....)', blob, re.S)}
targets = {r for name, r in code.items() if name.startswith('NPC function')}
assert refs == targets | set(data.values()) | {0xebc7d00 - 0x400000}, refs ^ (targets | set(data.values()))
# Synthetic caller moved 32 bytes, target moved 64.
rng = random.Random(42)
a = bytearray(rng.getrandbits(8) for _ in range(512))
a[128:133] = struct.pack('<Bi', 0xe8, 320-133)
b = bytearray(32) + a
b[160:165] = struct.pack('<Bi', 0xe8, 384-165)
with contextlib.redirect_stdout(io.StringIO()) as out:
    mb.npc_calls(a, b, {'NPC function test': 320})
assert '-> 180:1' in out.getvalue(), out.getvalue()
print('NPC XML targets and synthetic call match OK')

# Independently verify all game targets against the existing 003 player patch.
import b3
import capstone
import json
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
md.detail = True
known = set()
player = json.loads(Path(b3.SRC).read_text())['groups']['no_clothing']
for line in player['lines']:
    for ins in md.disasm(bytes.fromhex(line['patch']), int(line['rva'], 16)):
        if 'rip' in ins.op_str:
            known.add(ins.address + ins.size + ins.disp)
        if ins.mnemonic == 'call' and ins.op_str.startswith('0x'):
            known.add(int(ins.op_str, 16))
assert set(b3.NPC_MAP.values()) - known == {0xdba3240}
assert mb.branch_target(bytes.fromhex(b3.npc_lines()[1]['orig']),0) + 0x6b98f24 == 0xff0
print('003 player patch confirms all 18 external game targets')
