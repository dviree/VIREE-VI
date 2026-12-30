#!/usr/bin/env python3
"""Look in a decrypted eboot.bin for the minimap's own text line (the aircraft's altimeter), for a speedometer beside the map.
Only reads; writes no file. Stands alone.

  python3 find_minimap.py <eboot.bin> [page]

On PC (nvianin/GTA-VI-Minimap-Speedometer, MIT) one small function sets "altimeter hidden" at +19ab0 of the minimap's viewport, and the
rest of the minimap's functions lie around it. The one place that writes there is looked for here; what lies around it and what calls
it is given, and the game's function "metric?", found by its script id."""
import base64, lzma, mmap, re, struct, sys
PAGE, MOST = 10500, 26000
HIDDEN, METRIC = 0x19AB0, 0x45ADEEF5A743238A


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
    page = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    f = open(sys.argv[1], 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    va, off, sz, _ = max((p for p in parts(m) if p[3]), key=lambda p: p[2])
    c = m[off:off + sz]
    got = []                                     # (start, end) in the code, never one byte twice

    def take(a, b):
        for x, y in sorted(got):
            if x <= a < y:
                a = y
            elif a < x < b:
                b = x
        if a < b and sum(y - x for x, y in got) + b - a <= MOST:
            got.append((a, b))

    def start(i):
        a = i
        while (a := c.rfind(b'\x55\x48\x89\xe5', max(0, i - 0x4000), a)) >= 0:
            if a % 16 == 0:
                return a
        return max(0, i - 0x200)

    use = [x.start() for x in re.finditer(re.escape(struct.pack('<I', HIDDEN)), c)]
    print(f'+{HIDDEN:x} used at', *(f'{va + i:x}:{c[i - 4:i + 5].hex()}' for i in use[:12]))
    put = [i for i in use if c[i - 2] in (0x88, 0xc6) and 0x80 <= c[i - 1] < 0xc0] or use[:1]
    if not put:
        sys.exit('nothing writes there')
    p = put[0]
    take(max(0, p - 0x1400), min(sz, p + 0x1000))
    calls = []
    for x in re.finditer(rb'[\xe8\xe9]', c):    # calls of what begins close by it
        i = x.start()
        if i + 5 <= sz:
            t = i + 5 + struct.unpack_from('<i', c, i + 1)[0]
            if p - 0x40 <= t <= p and t % 16 == 0:
                calls.append(i)
    print('called at', *(f'{va + i:x}->{va + i + 5 + struct.unpack_from("<i", c, i + 1)[0]:x}' for i in calls[:12]))
    for i in calls[:4]:
        a = start(i)
        take(max(a, i - 0xa00), min(sz, i + 0x600))
    b, i = struct.pack('<Q', METRIC), 0
    while (i := m.find(b, i)) >= 0:
        q = i - off
        print('metric id at', f'{va + q:x}' if 0 <= q < sz else f'data@{i:x}')
        if 0 <= q < sz:
            for x in re.finditer(rb'[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x35\x3d]', c[max(0, q - 0x30):q + 0x30]):
                w = max(0, q - 0x30) + x.start()
                t = w + 7 + struct.unpack_from('<i', c, w + 3)[0]
                if 0 <= t < sz:
                    print(f'  lea {va + t:x}')
                    take(t, min(sz, t + 0x100))
            take(max(0, q - 0x40), min(sz, q + 0x40))
        i += 1
    raw = b''.join(struct.pack('<II', va + x, y - x) + c[x:y] for x, y in got)
    t = base64.b64encode(lzma.compress(raw, lzma.FORMAT_XZ, filters=[{'id': lzma.FILTER_X86}, {'id': lzma.FILTER_LZMA2, 'preset': 9 | lzma.PRESET_EXTREME}])).decode()
    n = max(1, -(-len(t) // PAGE))
    print(f'{len(got)} pieces, {len(raw)} bytes. Page {page} of {n}:')
    print(t[(page - 1) * PAGE:page * PAGE])


if __name__ == '__main__':
    main()
