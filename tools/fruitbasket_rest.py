#!/usr/bin/env python3
"""What fruitbasket_find.py could not settle. Only reads.   python3 fruitbasket_rest.py [older eboot.bin newer eboot.bin]

Needs match_builds.py beside it. All addresses are FruitBasket's own: RVA + 0x400000. Functions are looked for near where
their neighbours went; for data, the newer code that reaches it; and the few places as they stand, to be read by hand."""
import base64, json, os, re, struct, sys, time, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import match_builds as M
OLD = '/volume1/games/eboot gta/eboot-reference-002/ps5-reference-eboot.bin'
NEW = '/volume1/games/eboot gta/eboot-003/forge-output/eboot.bin'
V = 0x400000
# older function: how far its neighbours moved
FN = {0x46b780: 0x46b700 - 0x19666c0, 0x6f6b500: 0xde7c0, 0x6f6ea10: 0xde7c0, 0x6fb2990: 0xddfd0, 0x7033b20: 0xe2bd0, 0x70a8ce0: 0xe51f0,
      0x70a9020: 0xe51f0, 0x71528a0: 0xe4b60, 0x7152980: 0xe4b60, 0x71617c0: 0xe4b60, 0x139a650: 0x1c0c80, 0x1bade80: 0x349f60,
      0x70a8e00: 0xe51f0, 0x707c1d0: 0xe3320}   # the last two are known: a check
# newer data: the instructions that reach it
DATA = [0xa6f1688, 0xa6f4d40, 0xa713e10, 0xb0fcb50, 0xb1d2844, 0xc683360, 0xdff8000, 0xe008a10, 0xe37fcb0, 0xe37fce0, 0xe693250, 0xe693280,
        0xe694278, 0xe694280, 0xe696290, 0xea8b960, 0xeab5d30, 0xead7f80, 0xeaaeb50, 0xa441870, 0xa441750, 0xeaad8c8]
OLDDATA = [0xb38e960, 0xc71f9c0, 0xa4e5e90, 0xe776bd0, 0xeb92430]


def refs(d, want):
    """{address: [place of its rel32]}, only after an opcode that takes one"""
    out, w = {a: [] for a in want}, {}
    for a in want:
        for tail in (0, 1, 4):
            w.setdefault(a - V - tail, []).append((a, tail))
    pages, un = {x >> 12 for x in w}, struct.Struct('<i').unpack_from
    for x in re.finditer(rb'[\x89\x8b\x8d\x3b\x39\x03\x63\x83\xc7\xb6\xb7\x10\x11\x28\x29\x6f\x7f\xb1\xc1\x80\xc6\x0b\x23\x33\x81\xff\xaf](?=[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]....)', d, re.S):
        p = x.start() + 2
        t = p + 4 + un(d, p)[0]
        if t >> 12 in pages and t in w:
            for a, tail in w[t]:
                out[a].append((p, tail))
    return out


def near(a, b, r, delta):
    """the 16-byte places in the newer code most like the older function, bytes alike of 0xa0"""
    k, q0, best = a[r:r + 0xa0], r - delta, []
    for q in range(max(0, q0 - 0x4000) & ~15, q0 + 0x4000, 16):
        c = b[q:q + 0xa0]
        if c[:4] == k[:4]:
            best.append((sum(x == y for x, y in zip(k, c)), -abs(q - q0), q))
    return [(q, n) for n, _, q in sorted(best, reverse=True)[:3]]


def loads(path):
    """program headers: type, flags, address, size in the file, size in memory"""
    f = open(path, 'rb').read(0x4000)
    o = f.find(b'\x7fELF')
    if o < 0:
        return []
    ph, n = struct.unpack_from('<Q', f, o + 0x20)[0], struct.unpack_from('<H', f, o + 0x38)[0]
    return [struct.unpack_from('<2I', f, o + ph + i * 56) + struct.unpack_from('<Q', f, o + ph + i * 56 + 16) + struct.unpack_from('<2Q', f, o + ph + i * 56 + 32)
            for i in range(n) if o + ph + i * 56 + 56 <= len(f)]


def main():
    t0 = time.time()
    fa, fb = sys.argv[1:3] if len(sys.argv) > 2 else (OLD, NEW)
    a, b = M.text(fa, True)[0], M.text(fb, True)[0]
    out = {'fn': {}, 'data': {}, 'old': {}, 'loads': [loads(fa), loads(fb)]}
    for r, d in FN.items():
        c = near(a, b, r - V, d)
        out['fn']['%x' % r] = [a[r - V:r - V + 0x60].hex(), [['%x' % (q + V), n, b[q:q + 0x60].hex()] for q, n in c]]
        print('%x: %s' % (r, ' '.join('%x (%d)' % (q + V, n) for q, n in c)), flush=True)
    for name, d, want in (('data', b, DATA), ('old', a, OLDDATA)):
        for x, ps in refs(d, want).items():
            many = 6 if name == 'old' or x in (0xc683360, 0xa441870, 0xa441750, 0xe693250, 0xeaaeb50) else 2
            size = (0x50, 0x50) if many > 2 else (4, 18)
            out[name]['%x' % x] = [len(ps), [['%x' % (p + V), t, d[p - size[0]:p + size[1]].hex()] for p, t in ps[:many]]]
        print('%s: %d s' % (name, time.time() - t0), flush=True)
    print(base64.b64encode(zlib.compress(json.dumps(out, separators=(',', ':')).encode(), 9)).decode())
    print('=== SLUT ===')


if __name__ == '__main__':
    main()
