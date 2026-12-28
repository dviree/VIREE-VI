"""asm/eyes.s in an emulator: a list of questions, in the two small pieces that there is room for."""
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
PLAIN_CODE, CODE, BLOCK, MEM = E.code()
q = lambda *v: struct.pack('<%dQ' % len(v), *v)
FN, PLAIN, KEEP, USES = 0x6001000, 0x6002000, 0x6003000, 0x6004000
def mk(block=H, main=CODE):
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(B, 0x10000000); u.mem_map(ST, 0x20000); u.mem_map(H, 0x10000)
    c = bytearray(main)
    if main is CODE: c[BLOCK:BLOCK + 8] = q(block)
    u.mem_write(B + C.CAVE, C.code()); u.mem_write(B + E.CAVE, bytes(c)); u.mem_write(B + E.PLAIN, PLAIN_CODE)
    for p in {x & ~0xfff for x in (C.CAVE, E.CAVE, E.PLAIN)}: u.mem_protect(B + p, 0x1000, UC_PROT_EXEC)   # as on the console: no reads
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
def head(u, state=0, n=0): u.mem_write(H, struct.pack('<16I', 0x4e574f56, 0, state, n, *([0] * 12)))
def op(u, i, fn, flags, *a):
    at = H + 0x100 + i * 0x100
    u.mem_write(at, struct.pack('<II', fn, flags) + q(at + 0x20, at + 0x120 if flags & 4 else at + 0xc0, 12, *a) + bytes(224 - 8 * len(a)))
w = lambda u, at: struct.unpack('<I', u.mem_read(H + at, 4))[0]
fns = lambda: [g['fn'] for g in got if g['fn'] != C.UNLOCK]

u = mk(); head(u); ok = run(u, B + E.CAVE, {UC_X86_REG_RDI: 0x1234}); check(ok and [g['fn'] for g in got] == [C.UNLOCK] and got[0]['reg'][0] == 0x1234, 'nothing asked: only what the game did')
u = mk(); head(u, 1, 3); op(u, 0, FN, 0, *range(1, 13)); op(u, 1, 0, 0); op(u, 2, FN, 0, 21)
ok = run(u, B + E.CAVE)
check(ok and [g['fn'] for g in got] == [C.UNLOCK, FN, FN] and got[1]['args'] == tuple(range(1, 13)) and got[1]['n'] == 12 and got[2]['args'][0] == 21, 'a list: the lock first, every argument at its place, an empty one left out')
check(w(u, 8) == 3 and u.mem_read(H + 0x1c0, 16) == q(0xA1, 0xB2) and u.mem_read(H + 0x3c0, 16) == q(0xA1, 0xB2), 'a list: the answers are there')
ok = run(u, B + E.CAVE); check(ok and not fns() and w(u, 8) == 3, 'a list is run once')
for st in (2, 3): u = mk(); head(u, st, 1); op(u, 0, FN, 0); ok = run(u, B + E.CAVE); check(ok and not fns() and w(u, 8) == st, f'state {st}: only what the game did')
for keep in (0x77, 0):
    HOOK['keep'] = keep; u = mk(); head(u, 1, 3); op(u, 0, PLAIN, 5, 0x40007); op(u, 1, PLAIN, 1, 0, 0x22, 100, 1, 0x3f000000); op(u, 2, FN, 0, 9); ok = run(u, B + E.CAVE)
    check(ok and fns() == ([PLAIN, PLAIN, FN] if keep else [PLAIN, FN]) and got[1]['reg'][0] == 0x40007 and w(u, 8) == 3 and (not keep or got[2]['reg'] == (0x77, 0x22, 100, 1, 0x3f000000)), 'plain ones: the answer goes to the next' if keep else 'without an answer the next is left out')
HOOK['keep'] = 0x77; u = mk(); head(u, 1, 2); op(u, 0, KEEP, 4, 5); op(u, 1, USES, 0, 0, 8); 
ok = run(u, B + E.CAVE); check(ok and fns() == [KEEP, USES] and got[2]['args'][0] == 0x77 and w(u, 8) == 3, "a script's: the answer goes to the next")
u = mk(); head(u, 1, 128)
for i in range(128): op(u, i, FN if i % 2 else PLAIN, 1 - i % 2, i + 1)
ok = run(u, B + E.CAVE); check(ok and len(fns()) == 128 and w(u, 8) == 3, 'as many as it can hold')
u = mk(main=MEM); u.mem_write(ST + 0x100, q(ST + 0x200, ST + 0x300)); u.mem_write(ST + 0x200, q(B + PLAIN, 0x9000)); HOOK['keep'] = 0x5550
ok = run(u, B + E.CAVE, {UC_X86_REG_RDI: ST + 0x100})
check(ok and [g['fn'] for g in got] == [PLAIN] and got[0]['reg'][0] == 0x9000 and u.mem_read(ST + 0x300, 8) == q(0x5550), "the game's malloc: asked for as much as wanted, the answer is back")
u = mk(); u.mem_write(B + E.ASK, E.ask()); u.mem_protect(B + (E.ASK & ~0xfff), 0x1000, UC_PROT_EXEC)
u.mem_write(ST + 0x100, q(ST + 0x200, ST + 0x300)); u.mem_write(ST + 0x200, q(B + PLAIN, 0x11, 0x22, 0x33)); HOOK['keep'] = 0x5551
ok = run(u, B + E.ASK, {UC_X86_REG_RDI: ST + 0x100})
check(ok and [g['fn'] for g in got] == [PLAIN] and got[0]['reg'][:3] == (0x11, 0x22, 0x33) and u.mem_read(ST + 0x300, 8) == q(0x5551), 'a plain function asked for like a script function')
print('FAILS:', fails); sys.exit(bool(fails))
