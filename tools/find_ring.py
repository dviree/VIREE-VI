#!/usr/bin/env python3
"""Look in a decrypted eboot.bin (newer game update) for what a ring beside the map needs: how the game makes its own shape and text
widgets, puts them into a panel and paints a shape. Only reads; writes no file. Stands alone.

  python3 find_ring.py <eboot.bin>

After UriFuentes/gta6-speedometer (MIT), which does it on PC. A widget is laid out the same there and here (+14c what is to be done
anew, +154 visible, +155 shown, +168/16c/170 its children), and that is what is looked for."""
import base64, lzma, mmap, re, struct, sys
SETVIS, SETTEXT, DIRTY = 0x23A44D0, 0x23A1F00, 0x1B02210
CLASS, MORE, NUMBERS = 0xA326670, 0x34D720, (0x9BDA634, 0x8675CDC, 0x8675CD8)
MOST = 8800                                      # letters of the last line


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
    f = open(sys.argv[1], 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    va, off, sz, _ = max((p for p in parts(m) if p[3]), key=lambda p: p[2])
    c = m[off:off + sz]                          # place in c = RVA - va
    for a in (SETVIS, SETTEXT, DIRTY):
        if c[a - va:a - va + 4] != b'\x55\x48\x89\xe5':
            sys.exit(f'not the newer game update ({a:x})')
    i32 = lambda i: struct.unpack_from('<i', c, i)[0]

    def start(i):
        a = i
        while (a := c.rfind(b'\x55\x48\x89\xe5', max(0, i - 0x3000), a)) >= 0:
            if a % 16 == 0:
                return a
        return max(0, i - 0x100)

    def end(a, most):                            # the next function, as far as its start tells
        b = a + 16
        while (b := c.find(b'\x55\x48\x89\xe5', b, a + most)) >= 0:
            if b % 16 == 0:
                return b
            b += 1
        return min(sz, a + most)

    calls = {}                         # target -> the places; only for what is asked for

    def who(want):
        want = {w for w in want if w not in calls}
        if want:
            for w in want:
                calls[w] = []
            for x in re.finditer(rb'[\xe8\xe9]', c):
                i = x.start()
                if i + 5 <= sz and (t := i + 5 + i32(i + 1)) in want:
                    calls[t].append(i)

    h = lambda i: f'{i + va:x}'
    some = lambda l, n=8: ' '.join(h(i) for i in l[:n]) + (f' (+{len(l) - n})' if len(l) > n else '')

    def table(t, n):                             # a class table, from the relocations
        r = []
        for k in range(n):
            i = m.find(struct.pack('<QQ', t + k * 8, 8))
            r.append(struct.unpack_from('<Q', m, i + 16)[0] if i >= 0 else 0)
        return ' '.join(f'{x:x}' for x in r)

    ps = parts(m)
    for a in NUMBERS:
        for v, o, z, _ in ps:
            if v <= a < v + z:
                print(f'number {a:x}: {struct.unpack_from("<f", m, o + a - v)[0]:g}')
    print('table', table(CLASS, 72))
    # every function that reads how many children there are (+16c) and where they are (+170)
    kids = {}
    for x in re.finditer(rb'\x6c\x01\x00\x00', c):
        i = x.start()
        if b'\x70\x01\x00\x00' in c[max(0, i - 0x200):i + 0x200]:
            f = start(i)
            if f not in kids and c[f:f + 4] == b'\x55\x48\x89\xe5':
                e = end(f, 0x1000)
                s = c[f:e]
                if b'\x70\x01\x00\x00' in s:
                    kids[f] = e
    who([DIRTY - va, MORE - va])
    dirt = {}
    for i in calls[DIRTY - va] + calls[MORE - va]:
        dirt.setdefault(start(i), []).append(i)
    grow = {f for f in kids if b'\x68\x01\x00\x00' in c[f:kids[f]]}
    writes = {f for f in kids if re.search(rb'\xff[\x40-\x47\x80-\x8f]\x6c\x01\x00\x00|\x89.\x6c\x01\x00\x00', c[f:kids[f]], re.S)}
    draws = {f for f in kids if re.search(rb'\xff[\x50-\x57\x90-\x97]\x08\x01\x00\x00', c[f:kids[f]])}
    show = lambda l: ' '.join(f'{h(f)}+{kids[f] - f:x}' for f in l[:14]) + f' ({len(l)})'
    size = lambda f: kids[f] - f
    put = sorted((f for f in kids if f in dirt and f in grow and f in writes), key=size)
    print('puts a', show(put))
    b2 = sorted((f for f in kids if f in dirt and f in writes and f not in put), key=size)
    print('puts b', show(b2))
    b3 = sorted((f for f in kids if f in grow and f in writes and f not in put and f not in b2), key=size)
    print('puts c', show(b3))
    draw = sorted(draws, key=size)
    print('paints children', show(draw))
    who(put[:4])
    for f in put[:4]:
        print(f'callers of {h(f)}:', some(calls[f], 8))
    want = [(f, 0x900) for f in put[:2]] + [(MORE - va, 0x200), (0x1a07f10 - va, 0x200)] + [(f, 0x600) for f in draw[:1]] + [(f, 0x500) for f in put[2:4] + b2[:2] + draw[1:2] + b3[:3]]
    got, last = [], ''
    for a, n in want:
        b = end(a, n)
        if any(x <= a < y for x, y in got):
            continue
        raw = b''.join(struct.pack('<II', va + x, y - x) + c[x:y] for x, y in got + [(a, b)])
        t = base64.b64encode(lzma.compress(raw, lzma.FORMAT_XZ, filters=[{'id': lzma.FILTER_X86}, {'id': lzma.FILTER_LZMA2, 'preset': 9 | lzma.PRESET_EXTREME}])).decode()
        if len(t) <= MOST:
            got.append((a, b))
            last = t
    print('pieces', ' '.join(f'{h(x)}+{y - x:x}' for x, y in got))
    print(last)


if __name__ == '__main__':
    main()
