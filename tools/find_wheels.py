#!/usr/bin/env python3
"""Look in a decrypted eboot.bin for what a fast helper inside the game needs: where each wheel keeps its speed, slip and grip, and
which places in the code are free. Only reads.

  python3 find_wheels.py <eboot.bin>          (find_natives.py beside it)

Known: a car's wheels block has their number at +94 and their list at +98; a wheel has its state at +1190 (from bdc and 10b0 on PC too).
A function that works on a wheel is one that uses these and many decimal numbers from the same thousands of bytes."""
import base64, mmap, re, struct, sys, zlib
import find_natives as F
OWN = (0x1190, 0x1194, 0xbdc, 0x10b0, 0x1154)       # places only a wheel is known to have
CALLS = {'traction': (0x44D7211106D733B8, 3), 'steer': (0xE96DF8FD94B93678, 1), 'reduce': (0x119635536CC86D8E, 1), 'broken': (0xD1B461FC37233075, 1)}
KEYS = {'grip': 0x6FAD1258, 'brake force': 0x16AA4AD2, 'traction bias': 0x5AE5DD39, 'drive record': 0xEDF48412, 'low speed loss': 0xC2D58F77}
KNOWN = {0xff0, 0x1040, 0x5c6ca0, 0x8ec89f0}
MOST = 70000
# a decimal number read (10, 58, 59, 5c, 5e, 2e ...) or written (11) at [register + 32 bits]
FLOAT = re.compile(rb'(?:\xc5[\x00-\xff]|\xc4[\x00-\xff]{2})([\x10\x11\x12\x13\x28\x29\x2e\x2f\x51\x58\x59\x5c-\x5f\x99\x9d\xa9\xad\xb9\xbd])([\x80-\xbf])(\x24?)([\x00-\xff]{2}\0\0)', re.S)


def main():
    f = open(sys.argv[1], 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    ps = F.parts(m) or sys.exit('not a readable ELF')
    code = [p for p in ps if p[3]]
    out, seen = b'', set()

    def places(b):
        for va, off, sz, _ in code:
            i = m.find(b, off, off + sz)
            while i >= 0:
                yield va + i - off
                i = m.find(b, i + 1, off + sz)

    def start(a, most=0x6000):
        """the function's beginning: on 16, after padding or with push rbp; mov rbp, rsp"""
        n = min(most, max(a - va for va, _, sz, _ in code if va <= a < va + sz))
        b = F.at(m, ps, a - n, n)
        lo = a - len(b)
        for x in range(a & ~15, lo + 15, -16):
            i = x - lo
            if b[i - 3:i] == b'\xcc\xcc\xcc' or b[i - 2:i] == b'\xc3\xcc' or b[i:i + 4] == b'\x55\x48\x89\xe5':
                return x

    def body(a, size):
        b = F.at(m, ps, a, size)
        for x in re.finditer(rb'\xcc\xcc\xcc|\x55\x48\x89\xe5', b):
            if x.start() >= 16 and (x[0][0] == 0xcc or not a + x.start() & 15):
                return b[:x.start()]
        return b

    def floats(b):
        r = {}
        for x in FLOAT.finditer(b):
            if (x[2][0] & 7 == 4) != (x[3] == b'\x24'):
                continue
            d = struct.unpack('<I', x[4])[0]
            if 0x80 <= d < 0x1400 and not d & 3:
                r.setdefault(d, set()).add('w' if x[1] in b'\x11\x13\x29' else 'r')
        return r

    def take(name, a, b):
        nonlocal out
        if a in seen or not b or len(out) + len(b) > MOST:
            return
        seen.add(a)
        out += struct.pack('<8sII', name.encode()[:8], a, len(b)) + b

    def deep(name, a, size, n):
        b = body(a, size)
        take(name, a, b)
        for i in range(len(b) - 5 if n else 0):
            if b[i] in (0xe8, 0xe9):
                t = a + i + 5 + struct.unpack_from('<i', b, i + 1)[0]
                if t % 16 == 0 and t not in KNOWN and t not in seen and any(va <= t < va + sz for va, _, sz, _ in code):
                    deep(name, t, 0x300, n - 1)

    print('right version:', all(F.at(m, ps, a, len(b) // 2).hex() == b for a, b in F.NEWER), flush=True)
    # the script functions first: they are small
    for name, (x, n) in CALLS.items():
        r = list(places(struct.pack('<Q', x)))
        s = start(r[0], 0x400) if r else None
        print(name + ':', ' '.join(f'{a:08x}' for a in r[:6]) or 'not found', f'from {s:08x}' if s else '', flush=True)
        if s:
            deep(name, s, 0x400, n)
    # functions that use a wheel's own places
    score = {}
    for d in OWN:
        for a in places(struct.pack('<I', d)):
            if F.at(m, ps, a - 1, 1)[0:1] and not (0x80 <= F.at(m, ps, a - 1, 1)[0] < 0xc0 or F.at(m, ps, a - 1, 1) == b'\x24'):
                continue
            s = start(a)
            if s is not None and a - s < len(body(s, 0x6000)):
                score.setdefault(s, set()).add(d)
    # and those that go through the list of wheels
    walks = set()
    for a in places(b'\x98\0\0\0'):
        q = F.at(m, ps, a - 3, 3)
        if q[:1] in (b'\x48', b'\x49', b'\x4c', b'\x4d') and q[1:2] == b'\x8b' and 0x80 <= q[2] < 0xc0 and q[2] & 7 != 4 and b'\x94\0\0\0' in F.at(m, ps, a - 0x60, 0xc0):
            s = start(a)
            if s is not None and a - s < 0x6000:
                walks.add(s)
    rows, use = [], {}
    for s in set(score) | walks:
        b = body(s, 0x6000)
        fl = floats(b)
        own = len(score.get(s, ()))
        if len(fl) < 3 or (not own and len([d for d in fl if d >= 0x200]) < 3):
            continue
        rows.append((len(fl) + 40 * (own > 1) + 15 * (own == 1) + 15 * (s in walks), s, len(b), own, fl))
        if own or s in walks:
            for d, how in fl.items():
                n = use.setdefault(d, [0, 0])
                n['w' in how] += 1
    rows.sort(key=lambda t: -t[0])
    print('wheel functions:', len(rows), len(walks), ' '.join(f'{s:08x}:{n}:{z:x}:{o}' for n, s, z, o, _ in rows[:50]), flush=True)
    print('places used (read, written):', ' '.join(f'{d:x}:{r}:{w}' for d, (r, w) in sorted(use.items()) if r + w > 2)[:6000], flush=True)
    for n, s, z, o, fl in rows[:8]:
        print(f'{s:08x}:', ' '.join(f'{d:x}{"".join(sorted(h))}' for d, h in sorted(fl.items()))[:900])
    for _, s, z, _, _ in sorted(rows[:40], key=lambda t: (t[2] > 0x2400, -t[0])):
        take('wheel', s, body(s, 0x2400))
    # the handling record
    for name, x in KEYS.items():
        r = [(va + i.start() - off, c) for va, off, sz, c in ps for i in re.finditer(re.escape(struct.pack('<I', x)), memoryview(m)[off:off + sz])][:12]
        print(name + ':', ' '.join(f'{a:08x}{"c" if c else ""}' for a, c in r) or 'not found', flush=True)
    # free places: filled up with cc or 0 between functions, and what is left of each part's last page
    room = []
    for va, off, sz, _ in code:
        for x in re.finditer(rb'\xcc{48,}|\0{48,}', memoryview(m)[off:off + sz]):
            room.append((x.end() - x.start(), va + x.start(), 'c' if x.group()[:1] == b'\xcc' else '0'))
        print(f'part {va:08x}..{va + sz:08x}, {-(va + sz) % 0x4000:x} left of its last page')
    room.sort(reverse=True)
    print('free:', len(room), sum(r[0] for r in room), ' '.join(f'{a:08x}:{n:x}{c}' for n, a, c in room[:90]), flush=True)
    print(len(out), base64.b64encode(zlib.compress(out, 9)).decode())
    print('=== SLUT ===')


if __name__ == '__main__':
    main()
