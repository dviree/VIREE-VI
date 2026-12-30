#!/usr/bin/env python3
"""The game's saving, in a decrypted eboot.bin of the newer game update: the parts that are still to be read before a manual save can be started: who
starts one (operation 5), and the rest of the functions around it. As text for a phone's terminal. Only reads; writes no file. Stands alone. The output is game code: never put it in the repository.

  python3 find_saves.py <eboot.bin> [page=N]     page=0: all of it at once"""
import base64, lzma, mmap, re, struct, sys
PAGE = 10000
# RVA, read on 2026-12-30 (the hand-off's numbers counted from the file, 0x480d0 more, the data's too)
OPERATION, STATE, SLOTS = 0xc2bd3a0, 0xbfba7c8, 0xbfa24c0  # SLOTS: 0x138 each, +0x108 the file's name, empty = no save there
KNOWN = ((0x64a4000, b'\x55\x48\x89\xe5'), (0x5238e90, b'\x55\x48\x89\xe5'), (0x647e0f0, b'\x55\x48\x89\xe5'), (0x64a41cb, b'\xc7\x05'))
WANT = ((0x64a447d, 0x340), (0x5239310, 0x380), (0x647e7ef, 0x1200), (0x6486d90, 0x140), (0x6481540, 0x60), (0x6481903, 0x320), (0x6483150, 0x100))


def parts(m):
    o, at = 0, None
    if m[:4] in (b'\x4f\x15\x3d\x1d', b'\x54\x14\xf5\xee'):
        n = struct.unpack_from('<H', m, 0x18)[0]
        o, at = 0x20 + n * 0x20, {}
        for i in range(n):
            p, off, _, _ = struct.unpack_from('<4Q', m, 0x20 + i * 0x20)
            if p & 0x800:
                if p & 0xa:
                    sys.exit('a part is still encrypted or compressed')
                at[p >> 20 & 0xfff] = off
    if m[o:o + 4] != b'\x7fELF':
        sys.exit('not a readable ELF')
    ph, r = struct.unpack_from('<Q', m, o + 0x20)[0], []
    for i in range(struct.unpack_from('<H', m, o + 0x38)[0]):
        t, fl, off, va, _, sz, _, _ = struct.unpack_from('<2I6Q', m, o + ph + i * 56)
        if t == 1 and sz:
            r.append((va, off if at is None else at[i], sz, fl & 1))
    return r


def main():
    page = next((int(a[5:]) for a in sys.argv[2:] if a.startswith('page=')), 1)
    f = open(sys.argv[1], 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    va, off, sz, _ = max((p for p in parts(m) if p[3]), key=lambda p: p[2])
    c = m[off:off + sz]
    if any(c[a - va:a - va + len(b)] != b for a, b in KNOWN):
        sys.exit('this is another game update: nothing read')
    got, say = [], []

    def take(a, n):
        a, b = max(a - va, 0), min(a - va + n, sz)
        for x, y in sorted(got):
            if x <= a < y:
                a = y
            elif a < x < b:
                b = x
        if a < b:
            got.append((a, b))
    for a, n in WANT:
        take(a, n)
    for name, t in (('operation', OPERATION), ('state', STATE)):
        r = []
        for x in re.finditer(rb'(?s)\xc7\x05(....)(....)', c):
            if va + x.end() + struct.unpack('<i', x[1])[0] == t:
                r.append((va + x.start(), struct.unpack('<I', x[2])[0]))
        say.append(f'{name} set at ' + ' '.join(f'{a:x}={v:x}' for a, v in r[:40]))
        if name == 'operation':
            for a, v in [q for q in r if q[1] == 5][:4]:
                take(a - 0x180, 0x240)
        q = [va + x.start() - 1 for x in re.finditer(rb'(?s)(?<=\x89)[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](....)', c) if va + x.end() + struct.unpack('<i', x[1])[0] == t]
        say.append(f'{name} set from a register at ' + ' '.join(f'{a:x}' for a in q[:20]))
    raw = b''.join(struct.pack('<II', va + x, y - x) + c[x:y] for x, y in got)
    t = base64.b64encode(lzma.compress(raw, lzma.FORMAT_XZ, filters=[{'id': lzma.FILTER_X86}, {'id': lzma.FILTER_LZMA2, 'preset': 9 | lzma.PRESET_EXTREME}])).decode()
    n = -(-len(t) // PAGE)
    if page > n:
        sys.exit(1)
    if not page:  # all of it, for a file
        print(*say, f'{len(got)} pieces, {len(raw)} bytes:', *(t[i:i + 150] for i in range(0, len(t), 150)), 'end', sep='\n')
        return
    if page == 1:
        print(*say, sep='\n')
    print(f'{len(got)} pieces, {len(raw)} bytes. Page {page} of {n}:')
    print(t[(page - 1) * PAGE:page * PAGE])


if __name__ == '__main__':
    main()
