"""Cross-check the NAS matcher against the relocated 002 XML and known 003 callers."""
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
