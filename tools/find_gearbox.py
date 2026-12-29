#!/usr/bin/env python3
"""Look in a decrypted eboot.bin for what the rest of Driving Overhaul's functions need: the gearbox update, the engine behind the
speed function, the wheels (each one's speed, grip and what it stands on), the car's handling record and the camera functions. Only reads.

  python3 find_gearbox.py <eboot.bin>          (find_natives.py beside it)

The gearbox is known on PC by whole numbers at +c4 (gear), +cc (wanted), +d4 (how many), +d8 (highest), +dc (lowest), +e4 (reverse),
+e8 (first): any function that uses most of these, all moved by the same distance, from one register, with whole-number instructions."""
import base64, mmap, re, struct, sys, zlib
import find_natives as F
REL = (0, 2, 4, 5, 6, 8, 9)     # those places in words from +c4
LOW = 0x80                      # the first place that is looked at
CALLS = {'wheels on': (0xD69AB11FF2A2EE6A, 2), 'wheels n': (0x3FFEBA819F9FD60A, 1), 'wheels rs': (0x2D591A002FDD2F1D, 2), 'tyre off': (0xF6EEA69D3C3FC26A, 1), 'gears n': (0x5480F51BCA4DD119, 1), 'gears set': (0xAD1695F626AD9EE8, 1), 'ground': (0x004F7197441A49C1, 1),
         'rpm': (0xC69FD0AC27EBDCDC, 3), 'engine on': (0xD33613CFE552CF8A, 1), 'cam create': (0x15B993B9A8320786, 2), 'cam active': (0x9EC7FF3778D6A435, 1), 'cam coord': (0x611B6219061182BE, 1),
         'cam rot': (0xF52878E69C20597E, 0), 'cam attach': (0x904F5A6D023F2080, 1), 'cam render': (0x1B6BD1B0CCD7EE98, 1), 'cam renders': (0x3AC92C60BBEA0759, 0), 'cam destroy': (0x2802AEBAB1981F49, 1)}
KEYS = {'brake force': 0x16AA4AD2, 'brake bias': 0xDE308644, 'low speed loss': 0x320358FF}
KNOWN = {0xff0, 0x1040, 0x5c6ca0, 0x8ec89f0}


def main():
    f = open(sys.argv[1], 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    ps = F.parts(m) or sys.exit('not a readable ELF')
    code = [p for p in ps if p[3]]
    out, seen = b'', set()

    def start(a, most=0x4000):
        """the function's beginning, sure or not: push rbp; mov rbp, rsp, or what comes after padding"""
        for k in range(a & 15, most, 16):
            b = F.at(m, ps, a - k - 1, 5)
            if b[1:] == b'\x55\x48\x89\xe5':
                return a - k

    def take(name, a, size):
        nonlocal out
        if a in seen or len(out) > 80000:
            return b''
        seen.add(a)
        b = F.at(m, ps, a, size)
        e = b.find(b'\xcc\xcc\xcc', 16)
        b = b[:e] if e > 0 else b
        out += struct.pack('<8sII', name.encode()[:8], a, len(b)) + b
        return b

    def deep(name, a, size, n):
        b = take(name, a, size)
        for i in range(len(b) - 5 if n else 0):
            if b[i] in (0xe8, 0xe9):
                t = a + i + 5 + struct.unpack_from('<i', b, i + 1)[0]
                if t % 16 == 0 and t not in KNOWN and any(va <= t < va + sz for va, _, sz, _ in code):
                    deep(name, t, 0x300, n - 1)

    print('right version:', all(F.at(m, ps, a, len(b) // 2).hex() == b for a, b in F.NEWER), flush=True)
    # the gearbox
    best = {}
    for va, off, sz, _ in code:
        last = [[] for _ in range(16)]
        with memoryview(m)[off:off + sz] as v:
            for x in re.finditer(rb'[\x03\x2b\x39\x3b\x63\x83\x89\x8b\x8d][\x80-\xbf][\x80-\xff]\0\0\0|[\x03\x2b\x39\x3b\x63\x83\x89\x8b\x8d][\x80-\xbf][\0-\x6f]\x01\0\0', v):
                b = x.group(); i = x.start()
                r = b[1] & 7
                if r in (4, 5) or b[2] & 3 or v[i - 1] in (0x0f, 0xc5):
                    continue
                r |= (v[i - 1] & 1) << 3 if v[i - 1] & 0xf0 == 0x40 else 0
                q = last[r]
                q.append((i, 1 << ((b[2] | b[3] << 8) - LOW >> 2)))
                while q[0][0] < i - 0xa00:
                    q.pop(0)
                k = 0
                for _, w in q:
                    k |= w
                was, main.k = getattr(main, 'k', 0), k
                if k == was or bin(k).count('1') < 6:
                    continue
                h = [k >> n for n in REL]
                for miss in range(len(REL)):
                    y = -1
                    for n, w in enumerate(h):
                        if n != miss:
                            y &= w
                    if y:
                        s = start(va + i)
                        if s is None:
                            continue
                        body = F.at(m, ps, s, 0x900)
                        more = 30 * bool(re.search(rb'[\x48-\x4d]\x8b[\x40-\x7f]\x28', body)) + 20 * (body[:0x140].count(b'\xc5') > 3)   # the ratios' table; speeds as arguments
                        for d in range(y.bit_length()):
                            if y >> d & 1:
                                n = (700 if h[miss] >> d & 1 else 600) + more - abs(LOW + d * 4 - 0xc4)
                                best[s] = max(best.get(s, (0, 0)), (n, LOW + d * 4))
    top = sorted(best.items(), key=lambda t: -t[1][0])
    print('gearbox:', len(top), ' '.join(f'{a:08x}:{n}:{d:x}' for a, (n, d) in top[:40]), flush=True)
    for a, _ in top[:9]:
        take('gear', a, 0xb00)
    # the script functions
    for name, (x, n) in CALLS.items():
        b, r = struct.pack('<Q', x), []
        for va, off, sz, _ in code:
            i = m.find(b, off, off + sz)
            while i >= 0:
                r.append(va + i - off)
                i = m.find(b, i + 1, off + sz)
        s = start(r[0], 0x400) if r else None
        print(name + ':', ' '.join(f'{a:08x}' for a in r) or 'not found', f'from {s:08x}' if s else '', flush=True)
        if s:
            deep(name, s, 0x400, n)
    # the handling record: its members are described by the hashes of their names
    for name, x in KEYS.items():
        r = []
        for va, off, sz, c in ps:
            i = m.find(struct.pack('<I', x), off, off + sz)
            while i >= 0 and len(r) < 12:
                r.append((va + i - off, c))
                i = m.find(struct.pack('<I', x), i + 1, off + sz)
        print(name + ':', ' '.join(f'{a:08x}{"c" if c else ""}' for a, c in r) or 'not found', flush=True)
        for a, _ in r[:4]:
            take(name, a - 0x60, 0xe0)
    print(base64.b64encode(zlib.compress(out, 9)).decode())
    print('=== SLUT ===')


if __name__ == '__main__':
    main()
