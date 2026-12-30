#!/usr/bin/env python3
"""Look in a decrypted eboot.bin for the minimap's own text line (the aircraft's altimeter), for a speedometer beside the map.
Only reads; writes no file. Stands alone.

  python3 find_minimap.py <eboot.bin> [page]

On PC (nvianin/GTA-VI-Minimap-Speedometer, MIT) the minimap object has its viewport at +1c0, the altimeter's text at +2d0, a byte
"altimeter on" at +2f8, "shown" at +2fa and "write it again" at +2fe. The same five beside each other, all moved alike, are looked for."""
import base64, collections, lzma, mmap, re, struct, sys
PAGE, MOST = 9000, 3
HASH = {'pan_arrow': 0x20D9E1F5, 'PAN_Arrow': 0xD1258796}
BYTEOP = {0xc6, 0x80, 0x88, 0x8a, 0x38, 0x3a, 0xf6, 0xb6}


def joaat(s):
    h = 0
    for c in s.encode():
        h = (h + c) & 0xffffffff
        h = (h + (h << 10)) & 0xffffffff
        h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff
    h ^= h >> 11
    return (h + (h << 15)) & 0xffffffff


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

    def start(i):
        for x in range(i & ~15, max(0, i - 0x3000), -16):
            if c[x - 3:x] == b'\xcc\xcc\xcc' or c[x - 2:x] == b'\xc3\xcc' or c[x:x + 4] == b'\x55\x48\x89\xe5':
                return x
        return i & ~15

    def body(x, most):
        for e in re.finditer(rb'\xcc\xcc\xcc|\x55\x48\x89\xe5', c[x:x + most]):
            if e.start() >= 16 and (e[0][0] == 0xcc or not x + e.start() & 15):
                return c[x:x + e.start()]
        return c[x:x + most]

    for n in ('txt_altimeter', 'sp_altimeter_text', 'altimeter'):
        HASH[n] = joaat(n)
    print('RVA of code', hex(va), 'size', hex(sz))
    for n, h in HASH.items():
        b, i, got = struct.pack('<I', h), 0, []
        while len(got) < 6 and (i := m.find(b, i)) >= 0:
            got.append(hex(va + i - off) if off <= i < off + sz else f'data@{i:x}')
            i += 1
        print(f'{n} {h:08x}:', *got)

    # [register + 32 bits] with 280..340, by place
    use = collections.defaultdict(list)
    for x in re.finditer(rb'[\x80-\xbf](?=(?:[\x80-\xff]\x02|[\x00-\x4f]\x03)\0\0)', c):
        i = x.start()
        if c[i] & 7 == 4:
            continue
        d, op = struct.unpack_from('<I', c, i + 1)[0], c[i - 1]
        kind = 'p' if op == 0x8b and c[i - 2] & 0xf8 == 0x48 else 'b' if op in BYTEOP else 'a' if op == 0x8d else ''
        if kind:
            use[d, kind].append(i)
    best = {}
    for s in range(-0x40, 0x48, 8):
        near = {k: set(i >> 9 for i in use[k[0] + s, k[1]]) for k in ((0x2d0, 'p'), (0x2f8, 'b'), (0x2fa, 'a'), (0x2fa, 'b'))}
        for i in use[0x2fe + s, 'b']:
            q = i >> 9
            v = sum(any(j in b for j in range(q - 2, q + 3)) for b in near.values())
            if v >= 2:
                a = start(i)
                best[a] = max(best.get(a, (0, 0)), (v * 2 + (s == 0), s))
    top = sorted(best, key=lambda a: -best[a][0])
    print(len(top), 'functions fit; best:', *(f'{va + a:x}({best[a][0]},{best[a][1]:+x})' for a in top[:10]))
    for d in (0x19ab0,):
        r = [x.start() for x in re.finditer(rb'\x88[\x80-\xbf]' + re.escape(struct.pack('<I', d)), c)]
        print(f'+{d:x} written at', *(hex(va + i) for i in r[:6]))

    got = {}

    def take(a, deep, most):
        if a in got or len(got) > 60:
            return
        b = got[a] = body(a, most)
        for i in range(len(b) - 5 if deep else 0):
            if b[i] in (0xe8, 0xe9):
                t = a + i + 5 + struct.unpack_from('<i', b, i + 1)[0]
                if 0 <= t < sz and t % 16 == 0:
                    take(t, deep - 1, 0x200)

    for a in top[:MOST]:
        take(a, 1, 0x1400)
        for x in re.finditer(rb'[\xe8\xe9]', c[max(0, a - 0x4000):a + 0x4000]):     # who calls it: the tick is close by
            i = max(0, a - 0x4000) + x.start()
            if i + 5 + struct.unpack_from('<i', c, i + 1)[0] == a:
                print(f'{va + a:x} called at {va + i:x}')
                take(start(i), 0, 0x1000)
    raw = b''.join(struct.pack('<II', va + a, len(b)) + b for a, b in got.items())
    t = base64.b64encode(lzma.compress(raw, lzma.FORMAT_XZ, filters=[{'id': lzma.FILTER_X86}, {'id': lzma.FILTER_LZMA2, 'preset': 9}])).decode()
    n = max(1, -(-len(t) // PAGE))
    print(f'{len(got)} functions, {len(raw)} bytes. Page {page} of {n}:')
    print(t[(page - 1) * PAGE:page * PAGE])


if __name__ == '__main__':
    main()
