"""Offline diagnostic for a readable 003 ELF/SELF. No writes or game code output.
Labels are hypotheses from Kerosene. An embedded ID does not establish a signature.
"""
import mmap
import struct
import sys

# Observed file positions, NOT callable addresses. First row checks SC_ME in calls.h.
ROWS = [
    ('PLAYER_PED_ID', 0x6471F11FF69D8A77, 0x6be0ffe),
    ('WEAR_ITEM', 0x33E80177B03DA5B6, 0x6b17147),
    ('REMOVE_ITEM', 0xD91AA37E72B91618, 0x6b167be),
    ('LIST_COLLECTION', 0x279EBA5C6B88DD2F, 0x6b1b43b),
    ('COLLECTION_0154', 0x015459341C6A1F83, 0x6b1ba95),
    ('CREATE_COLLECTION', 0xF3C87E2F9F2FF6B1, 0x6b19257),
    ('FREE_COLLECTION', 0x8D7FC24751107432, 0x6b191c8),
    ('COPY_0190', 0x01905CE10F8F2159, 0x6b1e6c1),
    ('COPY_B50C', 0xB50C7619AE6B8700, 0x6b1cbf1),
    ('GET_ENTITY_LOD', 0xD56B797C20DBF2F3, 0x6ac85d1),
    ('SET_ENTITY_LOD', 0x58378840A04BF80F, 0x6ac997b),
]
NEWER = ((0x04a84d03, '80bbd800000001'), (0x063cd689, 'c5f810054f842e07'))   # bytes only the newer update has there


def parts(m):
    """[(rva, file offset, size, is code)] or None"""
    o, seg = 0, None
    if m[:4] in (b'\x4f\x15\x3d\x1d', b'\x54\x14\xf5\xee'):
        n = struct.unpack_from('<H', m, 0x18)[0]
        o, seg = 0x20 + n * 0x20, {}
        for i in range(n):
            p, off, _, _ = struct.unpack_from('<4Q', m, 0x20 + i * 0x20)
            if p & 0x800 and not p & 0xa:
                seg[p >> 20 & 0xfff] = off
    if m[o:o + 4] != b'\x7fELF':
        return None
    ph, out = struct.unpack_from('<Q', m, o + 0x20)[0], []
    for i in range(struct.unpack_from('<H', m, o + 0x38)[0]):
        t, fl, off, va, _, sz, _, _ = struct.unpack_from('<2I6Q', m, o + ph + i * 56)
        if t in (1, 0x61000010) and sz and (seg is None or i in seg):
            out.append((va, off if seg is None else seg[i], sz, fl & 1))
    return out


def at(m, ps, rva, n):
    for va, off, sz, _ in ps:
        if va <= rva < va + sz:
            return m[off + rva - va:off + min(sz, rva - va + n)]
    return b''


def check(m):
    ps = [p for p in (parts(m) or []) if p[3]]
    if any(off + size > len(m) for _, off, size, _ in ps):
        raise ValueError('truncated executable segment')
    if not all(at(m, ps, a, len(b)//2).hex() == b for a, b in NEWER):
        raise ValueError('003 markers not found in executable segments')
    print('003 markers OK, size', len(m))
    starts = set()
    for name, value, pos in ROWS:
        key = struct.pack('<Q', value)
        matches = [(va, off) for va, off, size, _ in ps if off <= pos and pos + 8 <= off + size]
        if len(matches) != 1 or m[pos:pos+8] != key:
            print(name, 'unexpected file position or segment')
            continue
        va, off = matches[0]
        rva = va + pos - off
        # Same aligned frame heuristic as dump_natives.py. Require the ID
        # to be an immediate in a 64-bit MOV, not just present in the file.
        if pos-off < 2 or not (0x48 <= m[pos-2] <= 0x4f and 0xb8 <= m[pos-1] <= 0xbf):
            print(name, hex(rva), 'no MOV immediate')
            continue
        start = next((a for a in range((rva-2) & ~15, max(va-1, rva-8192), -16)
                      if at(m, ps, a, 4) == bytes.fromhex('554889e5')), None)
        if start is None or b'\xcc\xcc' in m[off+start-va:pos]:
            print(name, hex(rva), 'uncertain boundary')
            continue
        if start in starts:
            print(name, hex(start), 'shared candidate')
            continue
        starts.add(start)
        print(f'{name:18} id={rva:08x} candidate={start:08x} delta={rva-start:#x}')
        if name == 'PLAYER_PED_ID' and start != 0x06b98eb0:
            raise ValueError('player mismatch with calls.h')
    if at(m, ps, 0x06b98eb0, 4) != bytes.fromhex('554889e5'):
        raise ValueError('player entry mismatch')
    print('Candidates:', len(starts), '/', len(ROWS), '(not runtime verified)')
    return len(starts) == len(ROWS)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit('Usage: python3 check_003_ids.py eboot.bin')
    try:
        with open(sys.argv[1], 'rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
            sys.exit(0 if check(m) else 1)
    except (OSError, ValueError, struct.error) as error:
        sys.exit(str(error))
