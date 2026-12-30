"""Who makes the task that the others in a race drive with (type 0x1df)? Only reads the eboot.bin, writes no file."""
import sys, os, mmap, re, struct, lzma, base64, time
P = sys.argv[1] if len(sys.argv) > 1 else "/volume1/games/eboot gta/eboot-003/forge-output/eboot.bin"
VT, KIND, MOST = 0xa1d4648, 0x3f9df, 10400
said = 0
def say(t):
    global said
    if said < 4200: print(t[:700], flush=True); said += len(t[:700]) + 1
T0 = time.time()
h = open(P, "rb"); m = mmap.mmap(h.fileno(), 0, access=mmap.ACCESS_READ)
o, seg = 0, None
if m[:4] in (b"\x4f\x15\x3d\x1d", b"\x54\x14\xf5\xee"):
    n = struct.unpack_from("<H", m, 0x18)[0]; o, seg = 0x20 + n * 0x20, {}
    for i in range(n):
        p, off, _, _ = struct.unpack_from("<4Q", m, 0x20 + i * 0x20)
        if p & 0x800 and not p & 0xa: seg[p >> 20 & 0xfff] = off
if m[o:o + 4] != b"\x7fELF": sys.exit("not a readable ELF")
ph, code = struct.unpack_from("<Q", m, o + 0x20)[0], []
for i in range(struct.unpack_from("<H", m, o + 0x38)[0]):
    t, fl, off, va, _, sz, _, _ = struct.unpack_from("<2I6Q", m, o + ph + i * 56)
    if t in (1, 0x61000010) and sz and fl & 1 and (seg is None or i in seg): code.append((va, off if seg is None else seg[i], sz))
def at(a, n):
    for va, off, sz in code:
        if va <= a < va + sz: return m[off + a - va:off + min(sz, a - va + n)]
    return b""
print("newer update:", at(0x4a84d03, 7).hex() == "80bbd800000001", at(0x63cd689, 8).hex() == "c5f810054f842e07")
def start(a):
    b = at(max(a - 0x6000, code[0][0]), min(a - code[0][0], 0x6000)); z = a - len(b); i = len(b)
    while i > 0:
        i = max(b.rfind(b"\x55\x48\x89\xe5", 0, i), b.rfind(b"\xcc\xcc", 0, i) + 1 if b.rfind(b"\xcc\xcc", 0, i) >= 0 else -1)
        if i < 0: return a
        k = i + (b[i] == 0xcc)
        if (z + k) % 16 == 0: return z + k
    return a
def body(s, most):
    b = at(s, most)
    for x in re.finditer(rb"\xcc\xcc|\x55\x48\x89\xe5", b):
        if x.start() >= 16 and (x[0][0] == 0xcc or not s + x.start() & 15): return b[:x.start()]
    return b
def name(s):
    x = re.search(rb"\x48\xb9(.{8})\x48\x89\x08", body(s, 0x3000), re.S)
    return "native:%016x" % struct.unpack("<Q", x[1])[0] if x else ""
refs, calls = [], []
for va, off, sz in code:
    for q in re.finditer(rb"[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](?=(.{4}))", memoryview(m)[off:off + sz], re.S):
        if va + q.end() + 4 + struct.unpack("<i", q[1])[0] in (VT, VT - 16): refs.append(("vtable", va + q.start()))
    for q in re.finditer(re.escape(struct.pack("<I", KIND)), memoryview(m)[off:off + sz]): refs.append(("type", va + q.start()))
    # every call and jump whose target can start a function
    end, u = va + sz, struct.Struct("<i").unpack_from
    mv = memoryview(m)[off:off + sz]
    for q in re.finditer(rb"[\xe8\xe9]", mv):
        i = q.start()
        if i + 5 <= sz:
            t = va + i + 5 + u(mv, i + 1)[0]
            if not t & 15 and va <= t < end: calls.append(t << 32 | va + i)
say("refs: " + " ".join("%s@%08x" % r for r in refs[:40]))
todo, seen, order = sorted({start(a) for _, a in refs}), {}, []
for lvl in range(5):
    now = set(todo) - set(seen)
    for s in sorted(now): seen[s] = lvl; order.append(s)
    if lvl == 4 or not now: break
    by = {}
    for c in calls:
        if c >> 32 in now: by.setdefault(c >> 32, []).append(c & 0xffffffff)
    todo = set()
    for t in sorted(now):
        who = by.get(t, []); fs = sorted({start(a) for a in who})
        say("%d %08x+%x %s < %d: %s" % (lvl, t, len(body(t, 0x6000)), name(t), len(fs), " ".join("%08x" % f for f in fs[:14])))
        if len(fs) <= 14: todo |= set(fs)
    if len(todo) > 45: say("many: %d" % len(todo)); todo = set(sorted(todo)[:45])
say("top: " + " ".join("%08x%s" % (s, name(s)) for s in order if seen[s] == 4))
ROOM = MOST - said
raw, best, took = b"", "", []
def pack(r): return base64.b64encode(lzma.compress(r, lzma.FORMAT_XZ, filters=[{"id": lzma.FILTER_X86}, {"id": lzma.FILTER_LZMA2, "preset": 9 | lzma.PRESET_EXTREME, "dict_size": 1 << 20}])).decode()
for s in sorted(order, key=lambda s: (seen[s], len(body(s, 0x6000)))):
    b = body(s, (0x800, 0x1800, 0xc00, 0x400, 0x300)[seen[s]]); r = raw + struct.pack("<II", s, len(b)) + b; t = pack(r)
    if len(t) <= ROOM: raw, best = r, t; took.append(s)
print("code:", len(took), "of", len(order), "functions,", len(raw), "bytes, %.0f s" % (time.time() - T0))
print(best)
print("=== SLUT ===")
