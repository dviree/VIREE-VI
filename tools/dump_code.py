#!/usr/bin/env python3
"""Copy some functions' code out of a decrypted eboot.bin as text, in pages short enough for a phone's terminal. Only reads.

  python3 dump_code.py <eboot.bin> <out.txt> <address>[:depth[:size]] ...     (find_natives.py beside it)

depth: how far the functions that it calls are taken too. A function ends at the padding after it."""
import base64, lzma, mmap, re, struct, sys
import find_natives as F
KNOWN = {0xff0, 0x1040, 0x5c6ca0, 0x8ec89f0}
PAGE = 11000


def main():
    f = open(sys.argv[1], 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    ps = F.parts(m) or sys.exit('not a readable ELF')
    code = [p for p in ps if p[3]]
    got = {}

    def take(a, n, size):
        if a in got:
            return
        b = F.at(m, ps, a, size)
        for x in re.finditer(rb'\xcc\xcc\xcc|\x55\x48\x89\xe5', b):
            if x.start() >= 16 and (x[0][0] == 0xcc or not a + x.start() & 15):
                b = b[:x.start()]
                break
        got[a] = b
        for i in range(len(b) - 5 if n else 0):
            if b[i] in (0xe8, 0xe9):
                t = a + i + 5 + struct.unpack_from('<i', b, i + 1)[0]
                if t % 16 == 0 and t not in KNOWN and any(va <= t < va + sz for va, _, sz, _ in code):
                    take(t, n - 1, 0x400)

    for w in sys.argv[3:]:
        w = w.split(':') + ['0', '0x8000'][len(w.split(':')) - 1:]
        take(int(w[0], 16), int(w[1]), int(w[2], 0))
    raw = b''.join(struct.pack('<II', a, len(b)) + b for a, b in got.items())
    t = base64.b64encode(lzma.compress(raw, lzma.FORMAT_XZ, filters=[{'id': lzma.FILTER_X86}, {'id': lzma.FILTER_LZMA2, 'preset': 9 | lzma.PRESET_EXTREME}])).decode()
    open(sys.argv[2], 'w').write(''.join(t[i:i + PAGE] + '\n' for i in range(0, len(t), PAGE)))
    print(len(got), 'functions,', len(raw), 'bytes,', -(-len(t) // PAGE), 'pages:', ' '.join(f'{a:08x}:{len(b):x}' for a, b in got.items()))


if __name__ == '__main__':
    main()
