#!/usr/bin/env python3
"""The game's saving, in a decrypted eboot.bin of the newer game update: tells what the given addresses count from (the file or the code), checks them, and prints
that code as text for a phone's terminal. Only reads; writes no file. Stands alone. The output is game code: never put it in the repository.

  python3 find_saves.py <eboot.bin> [page=N]"""
import base64, lzma, mmap, re, struct, sys
PAGE = 10000
JOB, DISPATCH, HANDLER, MANUAL, MACHINE, META = 0x64ec0d0, 0x64ec267, 0x6c282b0, 0x5280f60, 0x64c61c0, 0x64cae30
SITES = ((0x64ec284, 15), (0x64ec28a, 15), (0x64ec294, 1), (0x64ec29b, 6), (0x64ec2cc, 15))
DATA = dict(operation=0xc305470, state=0xc002898, autosave=0xc00289c, slot=0xa8c61f8, slot2=0xa8c61b8, slots=0xbfecc90, our_state=0xbf9ff60)
F_SAVE, F_SLOT = 0x6489250, 0x6489d90  # what our autosave calls, RVA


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
    best = None
    for name, d in (('the code (RVA)', va), ('the file', off)):
        fit = [any(c[a - d + k:a - d + k + 4] == struct.pack('<I', v) for k in range(1, 11)) for a, v in SITES]
        pro = [c[a - d:a - d + 4] == b'\x55\x48\x89\xe5' for a in (JOB, HANDLER, MANUAL, MACHINE, META)]
        print(f'counted from {name}, 0x{d:x}: values {sum(fit)} of 5, function starts {sum(pro)} of 5')
        if best is None or sum(fit) + sum(pro) > best[0]:
            best = sum(fit) + sum(pro), d
    d = best[1]
    if not best[0]:
        print('neither fits')
    got = []

    def take(a, n):
        a, b = max(a, 0), min(a + n, sz)
        for x, y in sorted(got):
            if x <= a < y:
                a = y
            elif a < x < b:
                b = x
        if a < b:
            got.append((a, b))

    def calls(t):
        return [x.start() for x in re.finditer(rb'[\xe8\xe9]', c) if x.start() + 5 <= sz and x.start() + 5 + struct.unpack_from('<i', c, x.start() + 1)[0] == t]
    for a, n in ((JOB, 0x480), (HANDLER, 0x100), (MANUAL, 0x480), (MACHINE, 0x700), (META, 0x140)):
        take(a - d, n)
    take(F_SAVE - va, 0x140)
    take(F_SLOT - va, 0x60)
    for name, t in (('job', JOB - d), ('handler', HANDLER - d), ('manual', MANUAL - d), ('machine', MACHINE - d), ('meta', META - d), ('F_SAVE', F_SAVE - va)):
        r = calls(t)
        q = [x.start() for x in re.finditer(re.escape(struct.pack('<Q', va + t)), m)][:4]
        print(f'{name} {va + t:x}: called at', *(f'{va + i:x}' for i in r[:10]), '| in data at', *(f'{i:x}' for i in q))
        for i in r[:2]:
            take(i - 0x90, 0xd0)
    want = {v - va: k for k, v in DATA.items()}
    refs = {k: [] for k in DATA}
    for x in re.finditer(rb'(?s)(?=[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](...[\x00-\x0f]))', c):  # rip-relative; what follows is 0, 1 or 4 bytes more
        i = x.start()
        for more in (0, 1, 4):
            k = want.get(i + 5 + more + struct.unpack('<i', x[1])[0])
            if k and not (more and c[i - 1] not in (0x80, 0x83, 0xc6, 0xc7, 0x81)):
                refs[k].append((i, c[i - 1] in (0xc7, 0x89, 0xc6, 0x88)))
    for k, r in refs.items():
        print(f'{k} {DATA[k]:x}: {len(r)} places, written at', *(f'{va + i:x}' for i, w in r if w))
    for i, w in refs['operation'][:14]:
        take(i - 0x20, 0x40)
    raw = b''.join(struct.pack('<II', va + x, y - x) + c[x:y] for x, y in got)
    t = base64.b64encode(lzma.compress(raw, lzma.FORMAT_XZ, filters=[{'id': lzma.FILTER_X86}, {'id': lzma.FILTER_LZMA2, 'preset': 9 | lzma.PRESET_EXTREME}])).decode()
    n = max(1, -(-len(t) // PAGE))
    print(f'{len(got)} pieces, {len(raw)} bytes. Page {page} of {n}:')
    print(t[(page - 1) * PAGE:page * PAGE])


if __name__ == '__main__':
    main()
