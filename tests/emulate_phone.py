"""asm/phone.s in an emulator: a list of the game's drawing calls, for the phone's movie only."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import phone as P
from unicorn import *
from unicorn.x86_const import *
B, ST, H = 0x100000000, 0x7000000000, 0x1000000000
OBJ, DESC, MOVIE, CELLS = H + 0x18000, H + 0x18400, 0x1234567890, H + 0x10000
FN, FN2 = B + 0x6001000, B + 0x6002000
q = lambda *v: struct.pack('<%dQ' % len(v), *v)
fails = 0
def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what); fails += not ok
CODE, BLOCK = P.code()
REGS = (UC_X86_REG_RDI, UC_X86_REG_RSI, UC_X86_REG_RDX, UC_X86_REG_RCX, UC_X86_REG_R8, UC_X86_REG_R9)
def run(obj=OBJ, want=OBJ, movie=MOVIE, desc=DESC, n=3, null=None, again=False):
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(B, 0x10000000); u.mem_map(ST, 0x20000); u.mem_map(H, 0x20000)
    c = bytearray(CODE); c[BLOCK:BLOCK + 8] = q(H); u.mem_write(B + P.CAVE, bytes(c))
    u.mem_protect(B + (P.CAVE & ~0xfff), 0x1000, UC_PROT_EXEC)      # as on the console: no reads
    for a in (B + P.ROUTINE, FN, FN2): u.mem_write(a, b'\xc3')
    u.mem_write(H, q(want, movie) + struct.pack('<II', n, 7) + q(B + P.ROUTINE) + struct.pack('<I', n))
    u.mem_write(OBJ + 0xc0, q(desc)); u.mem_write(DESC + 0x18, q(MOVIE))
    for i in range(n):
        u.mem_write(CELLS + 8 * i, q(0 if i == null else 0xA000 + i))
        u.mem_write(H + 0x40 + 0x40 * i, q(FN if i % 2 else FN2, MOVIE, CELLS + 8 * i, 3 + i, 4, 5, 6))
    seen, clean = [], [True]
    def step(u, a, size, _):
        if a not in (B + P.ROUTINE, FN, FN2): return
        clean[0] &= u.reg_read(UC_X86_REG_RSP) & 15 == 8
        seen.append((a, *(u.reg_read(r) for r in REGS)))
        if a != B + P.ROUTINE:
            for r in (*REGS, UC_X86_REG_RAX, UC_X86_REG_R10, UC_X86_REG_R11): u.reg_write(r, 0xdead)   # the callee may
    u.hook_add(UC_HOOK_CODE, step)
    sp = ST + 0x10008; keep = dict(zip((UC_X86_REG_RBX, UC_X86_REG_RBP, UC_X86_REG_R12, UC_X86_REG_R13, UC_X86_REG_R14, UC_X86_REG_R15), range(0x111, 0x117)))
    for _ in range(1 + again):
        u.reg_write(UC_X86_REG_RSP, sp); u.mem_write(sp, q(B + 0x500)); u.reg_write(UC_X86_REG_RDI, obj)
        for r, v in keep.items(): u.reg_write(r, v)
        u.emu_start(B + P.CAVE, B + 0x500, count=200000)
        clean[0] &= u.reg_read(UC_X86_REG_RSP) == sp + 8 and all(u.reg_read(r) == v for r, v in keep.items())
    left, done = struct.unpack('<II', u.mem_read(H + 0x10, 8))
    return seen, clean[0], left, done
seen, ok, left, done = run()
check(ok and [s[0] for s in seen] == [B + P.ROUTINE, FN2, FN, FN2] and seen[0][1] == OBJ, "the game's own first, then the list")
check(seen[1:] == [(FN if i % 2 else FN2, MOVIE, 0xA000 + i, 3 + i, 4, 5, 6) for i in range(3)] and (left, done) == (0, 8), 'every argument at its place; the list is taken and counted')
seen, ok, left, done = run(again=True); check(ok and len(seen) == 5 and done == 8, 'a list is run once')
seen, ok, left, done = run(null=1); check(ok and [s[0] for s in seen] == [B + P.ROUTINE, FN2, FN2] and done == 8, 'on an object that was not made nothing is called')
only = [B + P.ROUTINE]
for kw, what in ((dict(want=0), 'no phone'), (dict(want=OBJ + 16), 'another movie'), (dict(movie=1), 'the holder has another movie now'), (dict(desc=0), 'the holder is empty'), (dict(n=0), 'nothing asked')):
    seen, ok, left, done = run(**kw); check(ok and [s[0] for s in seen] == only and done == 7 and left == kw.get('n', 3), what + ": only the game's own")
seen, ok, left, done = run(n=560); check(ok and len(seen) == 561 and done == 8, 'as many as it can hold')
print('FAILS:', fails); sys.exit(bool(fails))
