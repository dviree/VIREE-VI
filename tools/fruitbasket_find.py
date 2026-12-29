#!/usr/bin/env python3
"""Where are the game addresses FruitBasket (github.com/hadobedo/FruitBasket, GPL-3.0) uses, in the newer update? Only reads.

  python3 fruitbasket_find.py [older eboot.bin newer eboot.bin]

Needs match_builds.py beside it. All addresses are FruitBasket's own: RVA + 0x400000. Code is found by its bytes, data by the
instructions that reach it. Each answer has its votes, and for code how many of its first bytes differ although no address
in it explains that."""
import base64, collections, json, multiprocessing, os, re, struct, sys, time, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import match_builds as M
OLD = '/volume1/games/eboot gta/eboot-reference-002/ps5-reference-eboot.bin'
NEW = '/volume1/games/eboot gta/eboot-003/forge-output/eboot.bin'
V = 0x400000
CODE = [int(x, 16) - V for x in """
401000 401050 411550 46b700 46b780 561a70 7a4ca0 7a4e36 7b1c20 7b60d0 7b6320 978e40 ad6ac0 cd8240 1082613 10842e9 138f96b 139a650 139aa30 139ff70
13ac190 14178cf 152d512 16c1650 16c16dd 19b1f90 1bac2f0 1bade80 1f482b0 209de30 212b6b0 236b340 25ca0e0 25ca33c 25cb1bf 25cb1c4 25cb1cb 25cb1e8
25cb260 25cc430 25cc510 25cc710 25cc76e 25cc77b 25cc7a1 25cc8a0 25cc8a5 25cc8bb 25cc903 25cca58 25fe9b0 2917fa0 29360f0 2936232 29363dd 2d17d39
2d17e57 33ae110 3647a00 3649680 3768970 3d74988 3d74b8e 3d74bbb 3d74c3b 3d74c42 3d74cfe 3d74eea 3d74f2c 40179e0 41b2e60 48cdf20 48ce060 4cfc1e0
5873f90 5f266b0 5f27881 5f27958 5f2795f 5f27960 5f27964 6993601 6993cc7 6a9fc39 6a9fd55 6af2560 6af6d4d 6b129df 6ecfe20 6ecfe65 6f5d2e0 6f5eaf0
6f6b500 6f6ea10 6f8a550 6facbf0 6fad9a0 6fadd30 6faeea0 6faefa0 6faf1d0 6fb1940 6fb2990 7020730 7021270 7033b20 707c1d0 707c8d0 70a8ce0 70a8e00
70a8f10 70a9020 71528a0 7152980 71604f0 7160b50 71617c0 7161ad0 71717ca 71ee4d6 8790a20 8812650 881265d 88e06a0 8fcdba0 8fcdbb0 8fcdbe0 9367420
9367430 9367440 9367460""".split()]
DATA = [int(x, 16) - V for x in """
b38e960 c4710b0 c71ecc0 e0f41c0 e0f41d0 e463660 e776bd0 e776bf0 e777bf8 e7bec30 e9607f0 eab69a0 eab6f10 eb911a8 eb923bc eb923e8 eb923f0 eb92428
eb92430 eb92438 eb92440 ebc5210 ebc5280 ebc5290""".split()]
SITE = {int(x.split('@')[0], 16) - V: int(x.split('@')[1], 16) - V for x in """
a316360@ad3fe0 a4e36d0@24dbad3 a4e5d70@25cb1cc a4e5e90@25cb1c5 a4fb3d0@24dbaa2 a6ad150@139f06e a6ee5a8@3ae341f a731468@ad4012 a750d40@48cff7e
a750fa0@4dbb79c a795598@ad8485 a7959a0@eda696 a798c50@ec3813 a7b7d20@8fc5ce5 afc28b8@14178d0 b194e20@66e5bf b1a5e90@1313570 b1b71ac@e78c08
b1d4c00@44b2b1d b2767b8@e0233d b27a094@68fd70 b27a0a8@68fda1 c71f9c0@25cc12f e0db644@146dfd9 e0dbc74@400164 e0dbc80@40016c e0dbc90@400182
e0dbcb0@48dd94 e0ec6c0@673a84 e133f80@a0329c e1548d0@5900a7 e179e00@493f1d e1b0408@113726e e463630@73545c0 e776c00@a92232 e777c00@a921b9
e779c10@a9219d eb688e0@33adc6b eb6b208@6c4180 eb6b20c@236b587 eb6b238@8fe9b6b eb6b240@8fe9b7a eb6b244@8fe9b42 eb6b258@8fe9b4f eb6b2f8@6c3d52
eb6b314@6c4206 eb6b318@6c4298 eb6f230@4ade63 eb6f510@57537f eb99610@478561 eb99768@31dd604 ebbb860@4939ae""".split()}
HOOK = [x - V for x in (0x209de30, 0x33ae110, 0x25ca33c, 0x71604f0, 0x6f5d2e0, 0x8812650)]   # a checksum is asked of these
SIG = [x - V for x in (0x25cc76e, 0x25cc77b, 0x25cc7a1, 0x25cc8a0, 0x25cc8bb, 0x25cca58, 0x25cb1bf, 0x25cb1cb, 0x5f27958, 0x5f27880)]
A = B = None
REF = {}


def moved(p, before=48, after=144):
    """[(new place, votes, votes of the next best)], near first, then anywhere"""
    for span, step, most in ((0x300000, 3, 4), (len(B), 6, 3)):
        v = collections.Counter()
        for q in range(max(0, p - before), min(len(A) - 10, p + after), step):
            k = A[q:q + 10]
            if len(set(k)) < 6:
                continue
            lo, hi, seen = max(0, q - span), min(len(B), q + span), []
            i = B.find(k, lo, hi)
            while i >= 0 and len(seen) < most:
                seen.append(i)
                i = B.find(k, i + 1, hi)
            if len(seen) < most:
                for i in seen:
                    v[i - q] += 3 if q >= p else 1    # what lies before may be another function
        t = v.most_common(2)
        if t and t[0][1] >= 12 and (len(t) < 2 or t[0][1] >= 2 * t[1][1]):
            return p + t[0][0], t[0][1], t[1][1] if len(t) > 1 else 0
    return None


def strange(p, q, n):
    """bytes that differ and are no part of an address (rel32) that moved as code or data does"""
    a, b, bad, i = A[p:p + n], B[q:q + n], 0, 0
    while i < n:
        if a[i] == b[i]:
            i += 1
            continue
        for s in range(i, max(-1, i - 4), -1):
            if s + 4 <= n and i > 0 and a[:0] == b[:0]:
                x, y = struct.unpack_from('<i', a, s)[0], struct.unpack_from('<i', b, s)[0]
                far = abs(x - y) < 0x2000000 and abs(x) > 0x200 and 0 < p + s + 4 + x < 0xf000000 and 0 < q + s + 4 + y < 0xf000000
                if far:
                    i = s + 4
                    break
        else:
            bad += 1
            i += 1
    return bad


def target(d, p, tail):
    return p + 4 + tail + struct.unpack_from('<i', d, p)[0]


def one(r):
    """(old, new or 0, votes, how, strange bytes)"""
    votes, how = collections.Counter(), ''
    if r < len(A):
        m = moved(r)
        if m and (r & 15 or not m[0] & 15 or A[r - 1] not in b'\xcc\xc3\x90'):
            return r, m[0], m[1], 'c', strange(r, m[0], 0x60)
    s = SITE.get(r)
    ps = REF.get(r, [])
    if s:
        ps = [(s + i, t) for i in range(1, 12) for t in (0, 1, 2, 4) if target(A, s + i, t) == r] + ps
    tried = 0
    for p, t in ps[:3] + ps[3::max(1, len(ps) // 8)]:
        m = moved(p, 40, 56)
        if m and A[p - 2:p] == B[m[0] - 2:m[0]] or m and A[p - 1] in b'\xe8\xe9' and A[p - 1] == B[m[0] - 1]:
            votes[target(B, m[0], t)] += 1
        tried += 1
        if tried >= 14 or votes and votes.most_common(1)[0][1] >= 4:
            break
    t = votes.most_common(2)
    if not t:
        return r, 0, 0, 'n%d' % len(ps), 0
    q = t[0][0]
    return r, q, t[0][1] * 100 + (t[1][1] if len(t) > 1 else 0), 'r', strange(r, q, 0x60) if r < len(A) and 0 < q < len(B) - 0x60 else 0


def crc32c(b):
    c = 0xffffffff
    for x in b:
        c ^= x
        for _ in range(8):
            c = c >> 1 ^ 0x82f63b78 if c & 1 else c >> 1
    return c ^ 0xffffffff


def refs(want):
    out, pages = {}, set()
    w = {}
    for r in want:
        for t in (0, 1, 2, 4):
            w.setdefault(r - t, []).append((r, t))
    pages = {x >> 12 for x in w}
    un = struct.Struct('<i').unpack_from
    for x in re.finditer(rb'(?=[\x05\x0d\x15\x1d\x25\x2d\x35\x3d\xe8\xe9])', A):
        p = x.start() + 1
        if p + 4 > len(A):
            break
        t = p + 4 + un(A, p)[0]
        if t >> 12 in pages and t in w:
            for r, tail in w[t]:
                if tail and A[p - 1] in b'\xe8\xe9':
                    continue
                out.setdefault(r, []).append((p, tail))
    return out


def main():
    global A, B, REF
    t0 = time.time()
    A, B = (M.text(f, True)[0] for f in (sys.argv[1:3] if len(sys.argv) > 2 else (OLD, NEW)))
    print('older code %#x, newer code %#x' % (len(A), len(B)), flush=True)
    al = sorted(set(CODE) | set(DATA) | set(SITE))
    REF = refs(al)
    print('references: %d s' % (time.time() - t0), flush=True)
    todo = al + sorted(set(SITE.values()) - set(al))
    with multiprocessing.get_context('fork').Pool(min(4, os.cpu_count() or 1)) as pool:
        res = pool.map(one, todo, 2)
    got = {r: q for r, q, *_ in res}
    out = {'a': [[r, q, v, h, s] for r, q, v, h, s in res], 'len': [len(A), len(B)]}
    out['sig'] = [B[got[r]:got[r] + 16].hex() if got.get(r) else '' for r in sorted(set(SITE.values()) | set(CODE)) if r not in HOOK]
    out['sigof'] = 'sorted(sites|code) - hooks'
    out['hook'] = {'%x' % r: [A[r:r + 8].hex(), '%08x' % crc32c(A[r + 8:r + 72]), B[got[r]:got[r] + 24].hex(), '%08x' % crc32c(B[got[r] + 8:got[r] + 72])] for r in HOOK if got.get(r)}
    out['odd'] = {'%x' % r: [A[r:r + 0x60].hex(), B[q:q + 0x60].hex()] for r, q, v, h, s in res if s and q and r < len(A)}
    out['none'] = {'%x' % r: A[r:r + 0x40].hex() for r, q, *_ in res if not q and r < len(A)}
    out['fixed'] = {'%x' % r: B[got[r]:got[r] + 16].hex() for r in SIG if got.get(r)}
    if len(sys.argv) < 3:    # is the system module whose free end FruitBasket's code goes in among the files here?
        mod = []
        for d, _, fs in os.walk('/volume1/games'):
            mod += [[os.path.join(d, f)[-90:], os.path.getsize(os.path.join(d, f))] for f in fs if 'NpCppWebApi' in f]
        out['module'] = mod[:6]
    print('found %d of %d, odd %d, %d s' % (sum(1 for x in res if x[1]), len(res), len(out['odd']), time.time() - t0))
    print('not found:', ' '.join('%x' % (x[0] + V) for x in res if not x[1]))
    print(base64.b64encode(zlib.compress(json.dumps(out, separators=(',', ':')).encode(), 9)).decode())
    print('=== SLUT ===')


if __name__ == '__main__':
    main()
