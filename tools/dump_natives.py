#!/usr/bin/env python3
"""Copy the code of the script functions find_natives.py looks for, and of what they call, out of a decrypted eboot.bin into
one text file to work from. Only reads the eboot. The output is game code: never put it in the repository.

  python3 dump_natives.py eboot.bin out.txt [autopilot]"""
import base64, mmap, os, re, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from find_natives import AUTOPILOT, IDS, parts

MOST, LONGEST, DEEPEST = 3 << 19, 0x2000, 3      # bytes in all, of one function, calls deep


def end(b, a):
    i = b.find(b'\xcc\xcc', a, a + LONGEST)
    return i if i > a else min(len(b), a + LONGEST)


def main():
    src, out = sys.argv[1:3]
    f = open(src, 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    va, off, sz, _ = next(p for p in parts(m) or sys.exit('not a readable ELF') if p[3])
    b = m[off:off + sz]                          # code, from RVA va
    todo, names = [], {}
    for name, v in (AUTOPILOT if 'autopilot' in sys.argv[3:] else IDS).items():
        i = b.find(struct.pack('<Q', v))
        a = i
        while a > max(0, i - LONGEST):           # back to the start of the function that holds the id
            a = b.rfind(b'\x55\x48\x89\xe5', 0, a)
            if a < 0 or a % 16 == 0:
                break
        if i < 0 or a < 0 or i - a > LONGEST:
            print(f'{name}: not found'); continue
        names[name] = va + a
        todo.append((a, 0))
        print(f'{name}: {va + a:08x}, {end(b, a) - a} bytes')
    done, total = {}, 0
    while todo and total < MOST:                 # nearest first
        a, deep = todo.pop(0)
        if a in done:
            continue
        code = b[a:end(b, a)]
        done[a] = code
        total += len(code)
        if deep == DEEPEST:
            continue
        for h in re.finditer(rb'(?=[\xe8\xe9])', code[:-4]):
            t = a + h.start() + 5 + struct.unpack_from('<i', code, h.start() + 1)[0]
            if 0 <= t < len(b) and t % 16 == 0 and t not in done:
                todo.append((t, deep + 1))
    raw = b''.join(struct.pack('<II', va + a, len(c)) + c for a, c in sorted(done.items()))
    with open(out, 'w') as o:
        o.write(' '.join(f'{k}={v:x}' for k, v in names.items()) + f'\n{zlib.crc32(raw):08x}\n')
        o.write(base64.encodebytes(zlib.compress(raw, 9)).decode())
    print(f'{len(done)} functions, {total} bytes -> {out} ({os.path.getsize(out) >> 10} KB)')


if __name__ == '__main__':
    main()
