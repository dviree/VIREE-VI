"""asm/eyes.s in an emulator: a list of questions, a wheel that is held, and what happens when nobody asks any more."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import calls as C, eyes as E
from unicorn import *
from unicorn.x86_const import *
B, ST, H = 0x100000000, 0x7000000000, 0x1000000000
fails = 0
def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what); fails += not ok
CODE, BLOCK = E.code()
q = lambda *v: struct.pack('<%dQ' % len(v), *v)
FN, PLAIN, KEEP, USES = 0x6001000, 0x6002000, 0x6003000, 0x6004000
def mk(block=H):
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(B, 0x10000000); u.mem_map(ST, 0x20000); u.mem_map(H, 0x10000)
    c = bytearray(CODE); c[BLOCK:BLOCK + 8] = q(block)
    u.mem_write(B + C.CAVE, C.code()); u.mem_write(B + E.CAVE, bytes(c))
    for p in {C.CAVE & ~0xfff, E.CAVE & ~0xfff}: u.mem_protect(B + p, 0x1000, UC_PROT_EXEC)   # as on the console: no reads
    for a in (C.UNLOCK, FN, PLAIN, KEEP, USES): u.mem_write(B + a, b'\xc3')
    return u
got = []; HOOK = {}
def run(u, at, regs={}):
    got.clear(); clean = [True]
    sp = ST + 0x10008 - 0x10
    u.reg_write(UC_X86_REG_RSP, sp); u.mem_write(sp, q(B + 0x500))
    keep = dict(zip((UC_X86_REG_RBX, UC_X86_REG_RBP, UC_X86_REG_R12, UC_X86_REG_R13, UC_X86_REG_R14, UC_X86_REG_R15), range(0x111, 0x117)))
    for r, v in {**keep, **regs}.items(): u.reg_write(r, v)
    def step(u, a, n, _):
        a -= B
        if a not in (C.UNLOCK, FN, PLAIN, KEEP, USES): return
        r = lambda x: u.reg_read(x)
        clean[0] &= r(UC_X86_REG_RSP) & 15 == 8
        x = {'fn': a, 'reg': (r(UC_X86_REG_RDI), r(UC_X86_REG_RSI), r(UC_X86_REG_RDX), r(UC_X86_REG_RCX), r(UC_X86_REG_XMM0) & 0xffffffff)}
        if a in (FN, KEEP, USES):
            p, ret, n = struct.unpack('<QQi', u.mem_read(r(UC_X86_REG_RDI), 20))
            x.update(args=struct.unpack('<12Q', u.mem_read(p, 96)), n=n, ret=ret)
            u.mem_write(ret, q(HOOK.get('keep', 0x77) if a == KEEP else 0xA1, 0xB2))
        elif a == PLAIN: u.reg_write(UC_X86_REG_RAX, HOOK.get('keep', 0x77))
        got.append(x)
    h = u.hook_add(UC_HOOK_CODE, step)
    u.emu_start(at, B + 0x500, count=60000)
    u.hook_del(h)
    return clean[0] and u.reg_read(UC_X86_REG_RSP) == sp + 8 and all(u.reg_read(r) == v for r, v in keep.items())
def head(u, state=0, n=0, left=0, hold=0, off=0, gap=0, busy=0):
    u.mem_write(H, struct.pack('<8I2Q', 0x4e574f56, busy, state, n, left, hold, off, gap, 0, 0))
def op(u, at, i, fn, flags, *a): u.mem_write(H + at + i * 0x100, struct.pack('<IIQQQ', fn, flags, 0, 0, 0) + q(*a) + bytes(96 - 8 * len(a)))
w = lambda u, at: struct.unpack('<I', u.mem_read(H + at, 4))[0]
fns = lambda: [g['fn'] for g in got if g['fn'] != C.UNLOCK]

u = mk(0); ok = run(u, B + E.CAVE); check(ok and [g['fn'] for g in got] == [C.UNLOCK], 'no block: only what the game did')
u = mk(); head(u); ok = run(u, B + E.CAVE, {UC_X86_REG_RDI: 0x1234}); check(ok and [g['fn'] for g in got] == [C.UNLOCK] and got[0]['reg'][0] == 0x1234, 'nothing asked: only what the game did')
u = mk(); head(u, state=1, n=3); op(u, 0x100, 0, FN, 0, *range(1, 13)); op(u, 0x100, 1, 0, 0); op(u, 0x100, 2, FN, 0, 21)
ok = run(u, B + E.CAVE)
check(ok and [g['fn'] for g in got] == [C.UNLOCK, FN, FN] and got[1]['args'] == tuple(range(1, 13)) and got[1]['n'] >= 0 and got[2]['args'][0] == 21, 'a list: the lock first, every argument at its place, an empty one left out')
check(w(u, 8) == 3 and w(u, 4) == 0 and u.mem_read(H + 0x110, 16) == q(0xA1, 0xB2) and u.mem_read(H + 0x310, 16) == q(0xA1, 0xB2), 'a list: the answers are there, and it is free again')
ok = run(u, B + E.CAVE); check(ok and not fns(), 'a list is run once')
u = mk(); head(u, state=1, n=1, busy=1); op(u, 0x100, 0, FN, 0); ok = run(u, B + E.CAVE); check(ok and not fns() and w(u, 8) == 1 and w(u, 4) == 1, 'a call that comes here itself: goes on')
for keep in (0x77, 0):
    HOOK['keep'] = keep; u = mk(); head(u, state=1, n=3); op(u, 0x100, 0, KEEP, 4, 5); op(u, 0x100, 1, USES, 2, 9, 8); op(u, 0x100, 2, PLAIN, 3, 9, 0x22, 100, 1, 0x3f000000); ok = run(u, B + E.CAVE)
    check(ok and (fns() == [KEEP, USES, PLAIN] and got[2]['args'][:2] == (0x77, 8) and got[3]['reg'] == (0x77, 0x22, 100, 1, 0x3f000000) if keep else fns() == [KEEP]) and w(u, 8) == 3, 'an answer goes to the next ones' if keep else 'without one those are left out')
HOOK.clear(); u = mk(); head(u, left=3, hold=2, off=1); op(u, 0x8000, 0, PLAIN, 5, 0x40007); op(u, 0x8000, 1, PLAIN, 3, 0, 1); op(u, 0x9000, 0, FN, 0, 7)
runs = []
for i in range(5): ok &= run(u, B + E.CAVE); runs.append(fns())
check(ok and runs == [[PLAIN] * 2, [PLAIN] * 2, [FN], [], []] and w(u, 0x10) == 0, 'the wheel is held as long as asked, let go once, and then left alone')
u = mk(); head(u, left=9, hold=1, gap=0xffffffff); op(u, 0x8000, 0, PLAIN, 1, 1); tsc = 0
runs = []
for i in range(3):
    ok &= run(u, B + E.CAVE); runs.append(len(fns()))
    u.mem_write(H + 0x20, q(struct.unpack('<Q', u.mem_read(H + 0x20, 8))[0]))
check(ok and runs[1:] == [0, 0] and w(u, 0x10) >= 8, 'not more often than asked')
u = mk(); u.mem_write(ST + 0x100, q(ST + 0x200, ST + 0x300)); u.mem_write(ST + 0x200, q(B + PLAIN, 0xa000)); HOOK['keep'] = 0x5550
ok = run(u, B + E.CAVE + E.MEMORY, {UC_X86_REG_RDI: ST + 0x100})
check(ok and [g['fn'] for g in got] == [PLAIN] and got[0]['reg'][0] == 0xa000 and u.mem_read(ST + 0x300, 8) == q(0x5550), "the game's malloc: asked for as much as wanted, the answer is back")
print('FAILS:', fails); sys.exit(bool(fails))
