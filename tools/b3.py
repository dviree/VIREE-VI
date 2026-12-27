#!/usr/bin/env python3
"""Patches for the newer game build (the ELF tells the builds apart at run time).

Reads blobs/b3.json and writes payload/patches_b3.h: for each patch key of src/PPSA38500.xml that is mapped on the
newer build, its lines with the bytes the game must hold before (orig) and the bytes written (patch). The ELF writes
a line only when the game holds orig there (or patch already), so a wrong guess changes nothing.

Code caves taken from another project are moved to our cave here: every branch or rip-relative operand that leaves
the code keeps its target, except targets named in "remap" (state the code kept in that project's own memory).

  python3 tools/b3.py           write payload/patches_b3.h
  python3 tools/b3.py --check   fail when it is out of date
"""
import json
import os
import re
import struct
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'blobs', 'b3.json')
OUT = os.path.join(ROOT, 'payload', 'patches_b3.h')
XML = os.path.join(ROOT, 'src', 'PPSA38500.xml')
CAVE_AREA = (0x08EC92DC, 0x08ECC000)   # .text page padding of the newer build


def refs(code, base):
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.detail = True
    out, n = [], 0
    for i in md.disasm(code, base):
        n += i.size
        off = i.address - base
        rel = (i.mnemonic == 'call' or i.mnemonic.startswith('j')) and i.op_str.startswith('0x')
        if rel and i.imm_size == 4 and not base <= int(i.op_str, 16) < base + len(code):
            out.append((off + i.imm_offset, int(i.op_str, 16)))
        elif 'rip' in i.op_str and i.disp_size == 4:
            m = re.search(r'rip ([+-]) (0x[0-9a-f]+)', i.op_str)
            out.append((off + i.disp_offset, i.address + i.size + int(m.group(1) + m.group(2), 16)))
    if n != len(code):
        sys.exit(f'code at {base:#x} does not disassemble cleanly')
    return out


def relocate(r):
    old, new = int(r['original_cave'], 16), int(r['cave'], 16)
    code = bytearray.fromhex(r['code'])
    remap = {int(k, 16): int(v, 16) for k, v in r['remap'].items()}
    before = refs(bytes(code), old)
    for pos, tgt in before:
        ins_end = tgt - struct.unpack_from('<i', code, pos)[0] - old + new   # the instruction's end, moved
        struct.pack_into('<i', code, pos, remap.get(tgt, tgt) - ins_end)
    after = refs(bytes(code), new)
    want = [(p, remap.get(t, t)) for p, t in before]
    if after != want:
        sys.exit(f'{r["cave"]}: relocation changed a target')
    return cave_lines(r, code)


def cave_lines(r, code):
    cave, hook = int(r['cave'], 16), int(r['hook'], 16)
    if not (CAVE_AREA[0] <= cave and cave + len(code) <= CAVE_AREA[1]):
        sys.exit(f'cave {cave:#x} outside the free area')
    hb = b'\xe9' + struct.pack('<i', cave - (hook + 5)) + b'\x90' * (r['hook_len'] - 5)
    return [dict(rva=r['cave'], orig='00' * len(code), patch=bytes(code).hex()),
            dict(rva=r['hook'], orig=r['hook_orig'], patch=hb.hex())]


def assemble(k, r):
    """asm/*.s at its cave here, with this build's addresses; every target outside the cave must be one of them."""
    import build as b2
    syms = {n: int(v, 16) for n, v in r['syms'].items()}
    with tempfile.TemporaryDirectory() as tmp:
        code = b2.assemble(dict(name=k, src=r['src'], defs=r.get('defs', []), cave=int(r['cave'], 16), syms=syms), tmp)
    for _, t in b2.external_refs(code, int(r['cave'], 16)):
        if t not in syms.values():
            sys.exit(f'{k}: unexpected target {t:#x}')
    return cave_lines(r, code)


# Nearby NPCs 2.1: 002 RVAs -> 003. All external game targets also occur
# in the 003 player clothing patch. Keep the saved NPC handles separate.
NPC_MAP = {
    0x1000: 0xff0, 0x1050: 0x1040, 0x12d0: 0x2a10,
    0x496e40: 0x38aef0, 0x29a9870: 0x277d8f0, 0x29abd90: 0x32dfee0,
    0x29ac4b0: 0x32e0600, 0x37764f0: 0x3764ef0, 0x45ec6e0: 0x44a22e0,
    0x5c48470: 0x5b3f720, 0x7caf3b0: 0x7c19cb0, 0x7cb09d0: 0x7c1b480,
    0xe063630: 0xdf7fcb0, 0xdcdbcb0: 0xdbf8000, 0xdcece80: 0xdc092b0,
    0xb0f8b50: 0xb054400, 0xb10656c: 0xb061e1c, 0xb106570: 0xb061e20,
    0xe7c7d00: 0xdba3240,
}


def npc_lines():
    import xml.etree.ElementTree as ET
    line, _ = ET.parse(XML).find(".//Metadata[@Name='No clothing (Nearby NPCs)']/PatchList")
    old = int(line.get('Address'), 16) - 0x400000
    code = line.get('Value')
    if {t for _, t in refs(bytes.fromhex(code), old)} != set(NPC_MAP):
        sys.exit('NPC target list changed')
    # Compare the type-check method, not the whole vtable. Keep the original
    # type query, pool flags, player exclusion and outfit checks intact.
    import build as b2
    with tempfile.TemporaryDirectory() as tmp:
        filt = b2.assemble(dict(name='npc_filter', src='npc_filter.s', cave=0x182-8,
                                syms={'NEXT_PED': 0x2a0}), tmp)
    raw = bytearray.fromhex(code)
    assert raw[0xcd:0xd5].hex() == '488b0848894c2418'
    assert raw[0x1ba:0x1c5].hex() == '483b4424180f85db000000'
    assert len(filt) == 8+0x1c5-0x182
    raw[0xcd:0xd5], raw[0x182:0x1c5] = filt[:8], filt[8:]
    code = raw.hex()
    hook = 0x06b98f24
    orig = b'\xe9' + struct.pack('<i', NPC_MAP[0x1000] - hook - 5)
    return relocate(dict(original_cave=hex(old), code=code, cave='0x08eca400',
                         hook=hex(hook), hook_len=5, hook_orig=orig.hex(),
                         remap={hex(k): hex(v) for k, v in NPC_MAP.items()}))


def npc_split():
    """Keep the entire 003 FGNG launch, flip, upscaler and menu region clear."""
    main, hook = npc_lines()
    old = int(main['rva'], 16)
    code = bytes.fromhex(main['patch'])
    # Short branches stay local. The short jump to +0x50 lands on a bridge.
    # Preserve the last 32 bytes requested by the radio after its code.
    cuts = (0, 0x50, 0xcd, 0x179, 0x22a, 0x2b0, 0x3ec, 0x4fc)
    slots = ((0xbfa0,0xc000), (0xadf0,0xae80), (0xb140,0xb200),
             (0xb548,0xb600), (0xb270,0xb300), (0xbe00,0xbf40), (0xac00,0xad20))
    assert len(code) == cuts[-1] and code[0x3eb] == 0xc3
    pieces = [(a,b,0x08ec0000+slot[0]) for a,b,slot in zip(cuts,cuts[1:],slots)]
    lines = []
    for index, (lo, hi, dest) in enumerate(pieces):
        block = bytearray(code[lo:hi])
        before = refs(block, old + lo)
        expected = []
        for pos, target in before:
            end = target - struct.unpack_from('<i', block, pos)[0] - (old + lo)
            for a, b, where in pieces:
                if old+a <= target < old+b:
                    target = where + target - old - a
                    break
            struct.pack_into('<i', block, pos, target - dest - end)
            expected.append((pos, target))
        assert refs(block, dest) == expected
        if hi < 0x3ec:
            block += b'\xe9' + struct.pack('<i', pieces[index+1][2]-dest-len(block)-5)
        assert dest+len(block) <= 0x08ec0000+slots[index][1]
        lines.append(dict(rva=hex(dest), orig='00'*len(block), patch=block.hex()))
    hook['patch'] = (b'\xe9' + struct.pack('<i', pieces[0][2]-int(hook['rva'],16)-5)).hex()
    return lines + [hook]


def build():
    d = json.load(open(SRC))
    keys = re.findall(r'<Metadata[^>]*Name="([^"]+)"', open(XML, encoding='utf-8').read())
    groups = {k: dict(v) for k, v in d['groups'].items()}
    for k, r in d['relocate'].items():
        groups[k] = dict(source=r['source'], lines=relocate(r))
    for k, r in d['assemble'].items():
        groups[k] = dict(source=r['source'], lines=assemble(k, r))
    out = ['/* Generated by tools/b3.py from blobs/b3.json. Do not edit. */',
           '#ifndef XP_PATCHES_B3_H', '#define XP_PATCHES_B3_H', '',
           '/* Patches on the newer game build. A line is written only where the game holds orig (or patch already). */',
           'struct xp3_line { uint32_t rva; uint32_t len; const uint8_t *orig; const uint8_t *patch; };',
           'struct xp3_group { const char *key; const char *note; uint32_t count; const struct xp3_line *lines; };', '']
    groups['no_clothing_nearby_npcs'] = dict(source='Miami 2.1, 003 port', lines=npc_lines())
    rows, spans = [], []
    for gi, (k, g) in enumerate(sorted(groups.items())):
        ls = []
        for li, l in enumerate(g['lines']):
            o, p = bytes.fromhex(l['orig']), bytes.fromhex(l['patch'])
            if len(o) != len(p):
                sys.exit(f'{k}: orig and patch differ in length at {l["rva"]}')
            rva = int(l['rva'], 16)
            spans.append((rva, rva + len(p), k))
            for nm, b in (('o', o), ('p', p)):
                out.append(f'static const uint8_t xp3_{nm}{gi}_{li}[{len(b)}] = {{ ' + ', '.join(f'0x{x:02x}' for x in b) + ' };')
            ls.append(f'    {{ 0x{rva:08x}u, {len(p)}u, xp3_o{gi}_{li}, xp3_p{gi}_{li} }},')
        out.append(f'static const struct xp3_line xp3_l{gi}[{len(ls)}] = {{')
        out += ls + ['};', f'/* {k}: {g["source"]} */']
        note = g.get('note', '')
        rows.append(f'    {{ "{k}", "{note}", {len(ls)}u, xp3_l{gi} }},')
    excl = {frozenset(('no_dark_edges', 'sky_and_side_lighting_fix'))}
    for i, (s, e, n) in enumerate(spans):
        for s2, e2, n2 in spans[i + 1:]:
            if s < e2 and s2 < e and n != n2 and frozenset((n, n2)) not in excl:
                sys.exit(f'overlap: {n} and {n2} at {s:#x}')
    out += ['', f'#define XP3_GROUP_COUNT {len(rows)}u', 'static const struct xp3_group XP3_GROUPS[] = {']
    out += rows + ['};', '']
    split = npc_split()
    for i, line in enumerate(split):
        for label in ('orig', 'patch'):
            values = ', '.join(f'0x{x:02x}' for x in bytes.fromhex(line[label]))
            out.append(f'static const uint8_t npc_{label}_{i}[] = {{ {values} }};')
    out.append('static const struct xp3_line npc_fg_lines[] = {')
    for i, line in enumerate(split):
        out.append(f'    {{ {line["rva"]}u, sizeof npc_patch_{i}, npc_orig_{i}, npc_patch_{i} }},')
    out += ['};', 'static const struct xp3_group npc_fg = { "no_clothing_nearby_npcs", "", sizeof npc_fg_lines / sizeof npc_fg_lines[0], npc_fg_lines };', '', '#endif', '']
    return '\n'.join(out)


def main():
    text = build()
    old = open(OUT).read() if os.path.exists(OUT) else ''
    if '--check' in sys.argv:
        if text != old:
            sys.exit('payload/patches_b3.h is out of date: run python3 tools/b3.py')
        print('payload/patches_b3.h is up to date')
    elif text != old:
        open(OUT, 'w').write(text)
        print('wrote payload/patches_b3.h')
    else:
        print('payload/patches_b3.h unchanged')


if __name__ == '__main__':
    main()
