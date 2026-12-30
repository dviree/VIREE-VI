#!/usr/bin/env python3
"""Print pieces of a decrypted eboot.bin's code as text, in pages short enough for a phone's terminal. Only reads; writes no file.
Stands alone. The output is game code: never put it in the repository.

  python3 show_code.py <eboot.bin> <what> ... [page=N]

what: 23a0400:1000   that many bytes from there (hex)
      @23a3270       what calls it: around each call, four at most
      w2d8,2e0       where 64-bit values are stored at both of these offsets, within 100 bytes: around each, four at most"""
import base64, lzma, mmap, re, struct, sys
PAGE = 10500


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
    page, what = 1, []
    for a in sys.argv[2:]:
        if a.startswith('page='):
            page = int(a[5:])
        else:
            what.append(a)
    f = open(sys.argv[1], 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    va, off, sz, _ = max((p for p in parts(m) if p[3]), key=lambda p: p[2])
    c = m[off:off + sz]
    got = []

    def take(a, b):
        a, b = max(a, 0), min(b, sz)
        for x, y in sorted(got):
            if x <= a < y:
                a = y
            elif a < x < b:
                b = x
        if a < b:
            got.append((a, b))

    def start(i):
        a = i
        while (a := c.rfind(b'\x55\x48\x89\xe5', max(0, i - 0x4000), a)) >= 0:
            if a % 16 == 0:
                return a
        return i

    def store(d):
        return [x.start() for x in re.finditer(rb'[\x48\x4c]\x89[\x80-\xbf]' + re.escape(struct.pack('<I', d)), c)]

    for w in what:
        if w[0] == '@':
            t, r = int(w[1:], 16) - va, []
            for x in re.finditer(rb'[\xe8\xe9]', c):
                i = x.start()
                if i + 5 <= sz and i + 5 + struct.unpack_from('<i', c, i + 1)[0] == t:
                    r.append(i)
            q = [x.start() for x in re.finditer(re.escape(struct.pack('<Q', va + t)), m)]
            print(w, 'called at', *(f'{va + i:x}' for i in r[:20]), '| in data at', *(f'{i:x}' for i in q[:6]))
        elif w[0] == 'w':
            x, y = (store(int(d, 16)) for d in w[1:].split(','))
            r = [i for i in x if any(abs(i - j) < 0x100 for j in y)]
            print(w, 'stored at', *(f'{va + i:x}' for i in r[:20]))
        else:
            a, n = (int(x, 16) for x in w.split(':'))
            take(a - va, a - va + n)
            continue
        for i in r[:4]:
            take(max(start(i), i - 0x500), i + 0x300)
    raw = b''.join(struct.pack('<II', va + x, y - x) + c[x:y] for x, y in got)
    t = base64.b64encode(lzma.compress(raw, lzma.FORMAT_XZ, filters=[{'id': lzma.FILTER_X86}, {'id': lzma.FILTER_LZMA2, 'preset': 9 | lzma.PRESET_EXTREME}])).decode()
    n = max(1, -(-len(t) // PAGE))
    print(f'{len(got)} pieces, {len(raw)} bytes. Page {page} of {n}:')
    print(t[(page - 1) * PAGE:page * PAGE])


if __name__ == '__main__':
    main()
