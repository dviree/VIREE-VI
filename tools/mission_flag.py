"""Which byte does the game's SET_MISSION_FLAG write, and who reads it? Only reads the eboot.bin. Needs find_natives.py beside it."""
import sys, mmap, re, struct, zlib, base64; import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import find_natives as F
E = "/volume1/games/eboot gta/eboot-003/forge-output/eboot.bin"
R = re.compile(rb"\x80\x3d|\xc6\x05|\x88[\x05\x0d\x15\x1d\x35\x3d]|\x0f\xb6[\x05\x0d\x15\x1d\x35\x3d]|\x8a[\x05\x0d\x15\x1d]|\x38[\x05\x0d\x15\x1d]")
with open(E, "rb") as h, mmap.mmap(h.fileno(), 0, access=mmap.ACCESS_READ) as m:
    ps = F.parts(m); out = b""
    print("ratt version:", all(F.at(m, ps, a, len(b) // 2).hex() == b for a, b in F.NEWER))
    def refs(d, n): return [(n + q.end() + 4 + (1 if q[0] in (b"\x80\x3d", b"\xc6\x05") else 0) + struct.unpack_from("<i", d, q.end())[0], n + q.start()) for q in R.finditer(d) if q.end() + 4 <= len(d)]
    want = set()
    for va, off, sz, c in ps:
        i = m.find(struct.pack("<Q", 0xA57D0A7C46C570F5), off, off + sz)
        while i >= 0:
            a = va + i - off; d = m[max(off, i - 0x100):i + 0x200]; b = a - (i - max(off, i - 0x100))
            print("%s %08x" % ("kod" if c else "data", a)); out += struct.pack("<II", b, len(d)) + d
            if c:
                want |= {t for t, _ in refs(d, b)}
                for q in re.finditer(b"[\xe8\xe9]", d[0xc0:0x180]):
                    t = b + 0xc0 + q.end() + 4 + struct.unpack_from("<i", d, 0xc0 + q.end())[0]; e = F.at(m, ps, t, 0x100)
                    if len(e) == 0x100: out += struct.pack("<II", t, 0x100) + e; want |= {t2 for t2, _ in refs(e, t)}
            i = m.find(struct.pack("<Q", 0xA57D0A7C46C570F5), i + 1, off + sz)
    code = [(va, off, sz) for va, off, sz, c in ps if c]
    want = {t for t in want if any(va <= t < va + 0x8000000 for va, _, _, c in ps if not c) and not any(va <= t < va + sz for va, _, sz in code)}
    use = {t: [] for t in want}
    for va, off, sz in code:
        for q in R.finditer(m, off, off + sz - 9):
            t = va + q.end() - off + 4 + (1 if q[0] in (b"\x80\x3d", b"\xc6\x05") else 0) + struct.unpack_from("<i", m, q.end())[0]
            if t in use: use[t].append(va + q.start() - off)
    for t, l in sorted(use.items()):
        print("%08x: %d" % (t, len(l)), " ".join("%08x" % a for a in l[:40]))
        if len(l) <= 40:
            for a in l: e = F.at(m, ps, a - 0x30, 0x60); out += struct.pack("<II", a - 0x30, len(e)) + e
    print(base64.b64encode(zlib.compress(out, 9)).decode())
print("=== SLUT ===")
