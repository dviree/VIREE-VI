#!/usr/bin/env python3
"""Look in a decrypted eboot.bin (newer game update) for what a ring beside the map needs: how the game makes its own shape and text
widgets, puts them into a panel and paints a shape. Only reads; writes no file. Stands alone.

  python3 find_ring.py <eboot.bin>

After UriFuentes/gta6-speedometer (MIT), which does it on PC. A widget is laid out the same there and here (+14c what is to be done
anew, +154 visible, +155 shown, +168/16c/170 its children), and that is what is looked for."""
import base64, lzma, mmap, re, struct, sys
SETVIS, SETTEXT, DIRTY = 0x23A44D0, 0x23A1F00, 0x1B02210
NEW, NEWSHAPE, WIDGET, DRAW = 0xA78340, 0x1AFEBE0, 0x1B00510, (0x119FB50, 0x23AA050)
MOST = 9800                                      # letters of the last line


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

    def out(f, e):                               # the calls of a function
        return [(i, i + 5 + i32(i + 1)) for i in range(f, e - 4) if c[i] in (0xe8, 0xe9) and 0 <= i + 5 + i32(i + 1) < sz and (i + 5 + i32(i + 1)) % 16 == 0]

    def table(t, n):                             # a class table, from the relocations
        r = []
        for k in range(n):
            i = m.find(struct.pack('<QQ', t + k * 8, 8))
            r.append(struct.unpack_from('<Q', m, i + 16)[0] if i >= 0 else 0)
        return ' '.join(f'{x:x}' for x in r)

    # 1. everything small that asks for the memory of a widget and makes it, as NEWSHAPE does
    news = []
    for x in re.finditer(rb'\x6a\x08\x5e\xbf..\x00\x00\xe8|\xbf..\x00\x00\x6a\x08\x5e\xe8', c, re.S):
        i = x.end() - 1
        n = struct.unpack_from('<I', x.group(), x.group().index(b'\xbf') + 1)[0]
        f = start(i)
        if i + 5 + i32(i + 1) == NEW - va and 0x160 <= n <= 0x340 and i - f < 0x20:
            news.append((f, n))
    who([f for f, _ in news] + [SETVIS - va, NEWSHAPE - va])
    print('makers', len(news), 'callers of the plain one:', some(calls[NEWSHAPE - va], 12))
    # 2. what is called with -1 (the end of the list) soon after one of them
    tell, seen = {}, {}
    for f, n in news:
        for i in calls[f]:
            for x in re.finditer(rb'\xba\xff\xff\xff\xff|\x83\xca\xff|\x6a\xff\x5a', c[i:i + 0x140]):
                for j in range(i + x.end(), i + x.end() + 16):
                    if c[j] in (0xe8, 0xe9) and 0 <= (t := j + 5 + i32(j + 1)) < sz and t % 16 == 0:
                        tell[t] = tell.get(t, 0) + 1
                        seen.setdefault(t, set()).add(start(i))
                        break
    put = sorted(tell, key=lambda t: -tell[t])[:6]
    print('puts', ' '.join(f'{h(t)}+{end(t, 0xa00) - t:x}*{tell[t]}' for t in put))
    hides = {start(i) for i in calls[SETVIS - va]}
    uses = sorted({f for t in put[:2] for f in seen[t]}, key=lambda f: (f not in hides, end(f, 0x3000) - f))
    print('uses', ' '.join(f'{h(f)}+{end(f, 0x3000) - f:x}' for f in uses[:8]))
    # 3. "lay it out anew"
    lay = sorted({start(x.start()) for x in re.finditer(rb'\xbe\x00\x0a\x00\x00', c)}, key=lambda f: end(f, 0x3000) - f)
    print('lay out', ' '.join(f'{h(f)}+{end(f, 0x3000) - f:x}' for f in lay[:8]))
    # 4. how the game draws a round and a square: their calls, and the class tables they fill in
    for d in DRAW:
        d -= va
        e = end(d, 0xc00)
        print(f'draw {h(d)}+{e - d:x} calls', ' '.join(dict.fromkeys(h(t) for _, t in out(d, e))))
        for x in re.finditer(rb'[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]', c[d:e]):
            t = d + x.start() + 7 + i32(d + x.start() + 3)
            if t > sz and m.find(struct.pack('<QQ', t + va, 8)) >= 0:
                print(f'  table {h(t)}:', table(t + va, 6))
    first = [t for _, t in out(DRAW[0] - va, end(DRAW[0] - va, 0xc00))]
    want = [(t, 0x700) for t in put[:1]] + [(DRAW[0] - va, 0xa00), (WIDGET - va, 0x500)] + [(f, 0x300) for f in uses[:1]]
    want += [(f, 0x100) for f in lay[:2]] + [(t, 0x500) for t in dict.fromkeys(first) if t not in (0x8ec89f0 - va, 0x4eadc0 - va)][:6] + [(t, 0x500) for t in put[1:2]]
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
