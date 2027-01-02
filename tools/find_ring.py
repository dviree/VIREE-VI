#!/usr/bin/env python3
"""Look in a decrypted eboot.bin (newer game update) for what a ring beside the map needs: how the game makes its own shape and text
widgets, puts them into a panel and paints a shape. Only reads; writes no file. Stands alone.

  python3 find_ring.py <eboot.bin>

After UriFuentes/gta6-speedometer (MIT), which does it on PC. A widget is laid out the same there and here (+14c what is to be done
anew, +154 visible, +155 shown, +168/16c/170 its children), and that is what is looked for."""
import base64, lzma, mmap, re, struct, sys
SETVIS, SETTEXT, DIRTY = 0x23A44D0, 0x23A1F00, 0x1B02210
SETPATH = 0x2399AF0
SHAPES = [0x1afa7e0, 0x510df10, 0x510ddf0, 0x33ee630, 0x1afec10, 0x51112a0]
TABLES = [0xa325fb0, 0xa3261f0, 0xa326430, 0xa326670, 0xa3268d0, 0xa326b30, 0xa326d70]
MOST = 8600                                      # letters of the last line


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

    KIN = b'\x55\x48\x89\xe5'

    def sized(i):                                # the memory asked for shortly before this call
        r = [struct.unpack_from('<I', c, x.start() + max(0, i - 0x60) + 1)[0] for x in re.finditer(rb'[\xbe\xbf\xba]..\x00\x00', c[max(0, i - 0x60):i], re.S)]
        r = [n for n in r if 0x150 <= n <= 0x300 and n % 8 == 0]
        return r[-1] if r else 0

    # 1. the makers of the classes that find_ring.py's first round saw, and the makers of a text (its point size begins as -1)
    shape = [x - va for x in SHAPES]
    text = sorted({start(x.start()) for x in re.finditer(rb'\x66[\x41\x42\x43]?\xc7.\xe0\x01\x00\x00\xff\xff', c, re.S)})[:12]
    print('text makers', some(text, 12))
    # 2. who puts a widget into a list: capacity, count and list together, and the parent is written
    puts = {}
    for x in re.finditer(rb'\x68\x01\x00\x00', c):
        i = x.start()
        s = c[max(0, i - 0x180):i + 0x180]
        if b'\x6c\x01\x00\x00' in s and b'\x70\x01\x00\x00' in s and re.search(rb'[\x48-\x4f]\x89[\x40-\x7f]\x70', s):
            f = start(i)
            if f not in puts:
                puts[f] = end(f, 0xa00) - f
    puts = {f: n for f, n in puts.items() if c[f:f + 4] == KIN}
    who(shape + text + list(puts) + [SETVIS - va])
    put = sorted(puts, key=lambda f: -len(calls[f]))[:8]
    print('puts', ' '.join(f'{h(f)}+{puts[f]:x}*{len(calls[f])}' for f in put))
    # 3. makers -> who asks for the memory (size), or a maker of a kind made of it
    news, derived = {}, {}
    for kind, l in (('shape', shape), ('text', text)):
        for f in l:
            out = []
            for i in calls[f]:
                n, g = sized(i), start(i)
                out.append((g, n))
                if n:
                    news.setdefault(kind, []).append((end(g, 0x1000) - g, n, g, f))
                else:
                    derived.setdefault(kind, set()).add(g)
            if out:
                print(kind, h(f), '<-', ' '.join(f'{h(g)}:{n:x}' for g, n in out[:7]), f'({len(out)})')
    who([g for l in derived.values() for g in sorted(l)[:40]])
    for kind, l in derived.items():
        for f in sorted(l)[:40]:
            for i in calls[f]:
                if n := sized(i):
                    g = start(i)
                    news.setdefault(kind, []).append((end(g, 0x1000) - g, n, g, f))
    for kind, l in news.items():
        l[:] = sorted(set(l))
        print('new', kind, ' '.join(f'{h(g)}+{z:x}:{n:x}>{h(f)}' for z, n, g, f in l[:9]), f'({len(l)})')
    # 4. places that make one, and put it into a panel
    first = {k: [x for x in l if x[0] < 0x100][:6] for k, l in news.items()}
    made = [x[2] for l in first.values() for x in l]
    who(made)
    hides = {start(i) for i in calls[SETVIS - va]}
    at = {start(i): f for f in put for i in calls[f]}
    both = {}
    for f in made:
        for i in calls[f]:
            g = start(i)
            if g in at or g in hides:
                both.setdefault(g, set()).add(f)
    both = sorted(both.items(), key=lambda x: (-(x[0] in at) - (x[0] in hides), end(x[0], 0x3000) - x[0]))
    for g, l in both[:8]:
        print(f'uses {h(g)}+{end(g, 0x3000) - g:x} of', some(list(l)), 'hides' if g in hides else '', f'puts {h(at[g])}' if g in at else '')
    # 5. how the kinds of shape draw: entry 69 of their tables, from the relocations
    draws = {}
    for t in TABLES:
        q = struct.pack('<QQ', t + 69 * 8, 8)
        i = m.find(q)
        if i >= 0:
            d = struct.unpack_from('<Q', m, i + 16)[0] - va
            if 0 <= d < sz:
                draws[d] = t
    draws = sorted(draws, key=lambda d: end(d, 0x3000) - d)
    print('draws', ' '.join(f'{h(d)}+{end(d, 0x3000) - d:x}' for d in draws))
    want = [(SETPATH - va, 0x300)]
    for k in ('shape', 'text'):
        for z, n, g, f in first.get(k, [])[:1]:
            want += [(g, 0x100), (f, 0x300)]
    want += [(f, 0x600) for f in put[:2]] + [(g, 0x500) for g, _ in both[:1]] + [(d, 0x500) for d in draws if end(d, 0x3000) - d > 0x60][:2] + [(f, 0x400) for f in put[2:4]]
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
