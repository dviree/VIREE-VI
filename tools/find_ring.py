#!/usr/bin/env python3
"""Look in a decrypted eboot.bin (newer game update) for what a ring beside the map needs: how the game makes its own shape and text
widgets, puts them into a panel and paints a shape. Only reads; writes no file. Stands alone.

  python3 find_ring.py <eboot.bin>

After UriFuentes/gta6-speedometer (MIT), which does it on PC. A widget is laid out the same there and here (+14c what is to be done
anew, +154 visible, +155 shown, +168/16c/170 its children), and that is what is looked for."""
import base64, lzma, mmap, re, struct, sys
SETVIS, SETTEXT, DIRTY = 0x23A44D0, 0x23A1F00, 0x1B02210
MOST = 9300                                      # letters of the last line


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

    calls, leas = {}, {}                         # target -> the places; only for what is asked for

    def who(want):
        want = {w for w in want if w not in calls}
        if want:
            for w in want:
                calls[w] = []
            for x in re.finditer(rb'[\xe8\xe9]', c):
                i = x.start()
                if i + 5 <= sz and (t := i + 5 + i32(i + 1)) in want:
                    calls[t].append(i)

    def points(want):                            # lea of an address (RVA - va)
        want = {w for w in want if w not in leas}
        if want:
            for w in want:
                leas[w] = []
            for x in re.finditer(rb'[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]', c):
                i = x.start()
                if i + 7 <= sz and (t := i + 7 + i32(i + 3)) in want:
                    leas[t].append(i)
    h = lambda i: f'{i + va:x}'
    some = lambda l, n=8: ' '.join(h(i) for i in l[:n]) + (f' (+{len(l) - n})' if len(l) > n else '')

    # 1. functions that paint: "is it shown" and "is the shape to be made anew" close together
    paint = {}
    for x in re.finditer(rb'\x55\x01\x00\x00\x01', c):
        i = x.start()
        s = c[max(0, i - 0x60):i + 0x60]
        if (b'\x4d\x01\x00\x00\x02' in s or b'\x4c\x01\x00\x00' in s and (b'\x00\x02\x00\x00' in s or b'\xf6\xc4\x02' in s)):
            paint.setdefault(start(i), i)
    print('painters', some(list(paint), 24))

    # 2. the class tables they stand in (filled in at load: the relocations say with what)
    table, at = {}, {}
    for p in paint:
        b, i = struct.pack('<Q', p + va), 0
        while (i := m.find(b, i)) >= 0:
            if i >= 16 and m[i - 8:i] == b'\x08\0\0\0\0\0\0\0':
                at.setdefault(p, []).append(struct.unpack_from('<Q', m, i - 16)[0])
            i += 8
    for p, l in at.items():
        for a in l:
            for k in range(28, 38):
                table[a - k * 8 - va] = (p, k)
    points(table)
    made = {}                                    # a maker of a class: function -> (table, painter, slot, its place)
    for t, (p, k) in sorted(table.items()):
        for i in leas[t]:
            made.setdefault(start(i), (t, p, k, i))
    for f, (t, p, k, i) in list(made.items())[:30]:
        print(f'class {h(t)} painter {h(p)} slot {k} made in {h(f)}')

    # 3. who asks for memory of a widget's size, and makes it
    news = {}
    for n in range(0x160, 0x218, 8):
        for x in re.finditer(re.escape(b'\xbf' + struct.pack('<I', n) + b'\xbe\x08\0\0\0'), c):
            i = x.start() + 10
            if c[i:i + 1] == b'\xe8' or b'\xe8' in c[i:i + 12]:
                news.setdefault(n, []).append(x.start())
    near = {}
    for n, l in news.items():
        for i in l:
            f = start(i)
            hit = [t for t in made if any(c[j:j + 1] == b'\xe8' and j + 5 + i32(j + 1) == t for j in range(i, min(sz - 5, i + 0x60)))]
            own = f in made
            if hit or own or n in (0x178, 0x1e8):
                near.setdefault(n, []).append((f, i, hit[0] if hit else f if own else None))
    for n, l in near.items():
        print(f'size {n:x}:', ' '.join(f'{h(f)}' + (f'>{h(t)}' if t is not None else '') for f, i, t in l[:14]), f'({len(l)})')
    small = [(n, f, t) for n in near for f, i, t in near[n] if end(f, 0x400) - f < 0x120]
    shape = [x for x in small if x[0] == 0x178 and x[2] is not None] or [x for x in small if x[2] is not None and x[0] < 0x1a0]
    text = [x for x in small if x[0] == 0x1e8]
    print('new shape?', some([x[1] for x in shape]), '| new text?', some([x[1] for x in text]))

    # 4. where the game makes them, hides them and puts them into a panel
    makers = [x[1] for x in shape[:4] + text[:4]]
    who(makers + [SETVIS - va, SETTEXT - va])
    vis = {start(i) for i in calls[SETVIS - va]}
    into, count = {}, {}
    for f in makers:
        for i in calls[f]:
            into.setdefault(start(i), set()).add(f)
    for f in into:
        e = end(f, 0x3000)
        for x in re.finditer(rb'(?:\xba\xff\xff\xff\xff|\x83\xca\xff)', c[f:e]):
            for j in range(f + x.end(), f + x.end() + 16):
                if c[j] == 0xe8:
                    t = j + 5 + i32(j + 1)
                    if 0 <= t < sz:
                        count[t] = count.get(t, 0) + 1
                    break
    for f, l in sorted(into.items(), key=lambda x: end(x[0], 0x3000) - x[0])[:12]:
        print(f'makes in {h(f)} +{end(f, 0x3000) - f:x} of', some(list(l)), 'hides' if f in vis else '')
    top = sorted(count, key=lambda t: -count[t])[:6]
    print('called with -1:', ' '.join(f'{h(t)}*{count[t]}' for t in top))

    # 5. "lay it out anew": a00 told to the parent
    lay = []
    for x in re.finditer(rb'\xbe\x00\x0a\x00\x00', c):
        i = x.start()
        if re.search(rb'[\x48-\x4f]\x8b[\x40-\x7f]\x70', c[max(0, i - 0x30):i + 0x10]):
            lay.append(start(i))
    lay = sorted(set(lay), key=lambda f: end(f, 0x400) - f)
    print('lay out', some(lay, 10))
    free = sorted(((x.end() - x.start(), x.start()) for x in re.finditer(rb'\xcc{256,}|\x00{256,}', c)), reverse=True)[:10]
    print('free', ' '.join(f'{h(a)}+{n:x}' for n, a in free))

    # 6. the code itself, the most needed first, as much as fits
    want = []
    for n, f, t in shape[:2]:
        want += [(f, 0x120), (t, 0x200), (made[t][1], 0x700)]
    both = sorted((f for f in into if f in vis), key=lambda f: end(f, 0x3000) - f)
    want += [(f, 0x120) for n, f, t in text[:2]] + [(f, 0x500) for f in both[:1]] + [(t, 0x500) for t in top[:2]] + [(f, 0x100) for f in lay[:2]]
    want += [(f, 0x500) for f in both[1:2]] + [(p, 0x500) for p in paint if at.get(p)][:3]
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
