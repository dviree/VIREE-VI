"""asm/calls.s in an emulator: the way to the game's script functions, and the look at the controller."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import calls as C
from unicorn import *
from unicorn.x86_const import *
B, ST, H = 0x100000000, 0x7000000000, 0x1000000000
fails = 0
def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what); fails += not ok
CODE = C.code()
q = lambda *v: struct.pack('<%dQ' % len(v), *v)
def mk():
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(B, 0x10000000); u.mem_map(ST, 0x20000); u.mem_map(H, 0x10000)
    u.mem_write(B + C.CAVE, CODE); u.mem_protect(B + C.CAVE & ~0xfff, 0x1000, UC_PROT_EXEC)   # as on the console: no reads
    for a in (C.UNLOCK, 0x1040, 0x5c6ca0, 0x60ff90, 0x6001000): u.mem_write(B + a, b'\xc3')
    return u
def run(u, at, regs={}):
    seen = []
    sp = ST + 0x10008 - 0x10
    u.reg_write(UC_X86_REG_RSP, sp); u.mem_write(sp, q(B + 0x500))
    keep = dict(zip((UC_X86_REG_RBX, UC_X86_REG_RBP, UC_X86_REG_R12, UC_X86_REG_R13, UC_X86_REG_R14, UC_X86_REG_R15), range(0x111, 0x117)))
    for r, v in {**keep, **regs}.items(): u.reg_write(r, v)
    def step(u, a, n, _):
        a -= B
        if a in (C.UNLOCK, 0x1040, 0x5c6ca0, 0x60ff90, 0x6001000):
            seen.append((a, u.reg_read(UC_X86_REG_RDI), u.reg_read(UC_X86_REG_RSP) & 15))
            HOOKS.get(a, lambda u: None)(u)
    h = u.hook_add(UC_HOOK_CODE, step)
    u.emu_start(at, B + 0x500, count=400)
    u.hook_del(h)
    ok = u.reg_read(UC_X86_REG_RSP) == sp + 8 and all(u.reg_read(r) == v for r, v in keep.items() if r not in regs)
    return seen, ok
HOOKS = {}
G = B + 0x0e5d3610
def ask(u, fn, args, tail, state=1):
    u.mem_write(B + C.ARGS, args); u.mem_write(B + C.TAIL, struct.pack('<4I', *tail)); u.mem_write(B + C.CTL, struct.pack('<HHI', state, 0, fn))
state = lambda u: struct.unpack('<H', u.mem_read(B + C.CTL, 2))[0]

u = mk(); seen, ok = run(u, B + C.CAVE, {UC_X86_REG_RDI: G})
check(ok and seen == [(C.UNLOCK, G, 8)] and state(u) == 0, 'nothing asked: only what the game did')
for s in (2, 3):
    u = mk(); ask(u, 0x6001000, bytes(48), (0, 0, 0, 0), s); seen, ok = run(u, B + C.CAVE, {UC_X86_REG_RDI: G})
    check(ok and len(seen) == 1 and state(u) == s, f'state {s}: only what the game did')

got = {}
def handler(u):
    ctx = u.reg_read(UC_X86_REG_RDI); a, r, n = struct.unpack('<QQi', u.mem_read(ctx, 20))
    got.update(args=struct.unpack('<12Q', u.mem_read(a, 96)), n=n, busy=state(u), zero=bytes(u.mem_read(r, 16)))
    u.mem_write(r, q(0xAAA1, 0xBBB2))
HOOKS = {0x6001000: handler}
u = mk(); ask(u, 0x6001000, q(1, 2, 3, 4, 5, 6), (7, 0xffffffff, 9, 10)); seen, ok = run(u, B + C.CAVE, {UC_X86_REG_RDI: G})
check(ok and [s[0] for s in seen] == [C.UNLOCK, 0x6001000] and all(s[2] == 8 for s in seen), "a call: the game's own unlock first, the stack as the game wants it")
check(got['args'] == (1, 2, 3, 4, 5, 6, 7, 0xffffffff, 9, 10, 0x40f00000, 0xbf800000) and got['n'] >= 0 and got['busy'] == 2, 'a call: every argument at its place')
u2 = mk(); ask(u2, 0x6001000, q(1, 2, 3, 4, 5, 6), (8, 0x42f00000, 0x18033c, 0x47c35000)); seen2, ok2 = run(u2, B + C.CAVE, {UC_X86_REG_RDI: G})
check(ok2 and got['args'] == (1, 2, 3, 4, 5, 6, 8, 0x42f00000, 0x18033c, 0x47c35000, 0xbf800000, 1), 'the mission flee: no straight line, against the traffic too')
u3 = mk(); ask(u3, 0x6001000, q(1, 2, 3, 4, 5, 6), (0x42480000, 0x104083, 1, 0x41200000)); seen3, ok3 = run(u3, B + C.CAVE, {UC_X86_REG_RDI: G})
check(ok3 and got['args'] == (1, 2, 3, 4, 5, 6, 0x42480000, 0x104083, 1, 0x41200000, 0x41200000, 0) and got['zero'] == bytes(16), "Leonida Menu's drive: its 13 arguments")
u = mk(); ask(u, 0x6001000, q(1, 2, 3, 4, 5, 6), (7, 0xffffffff, 9, 10)); seen, ok = run(u, B + C.CAVE, {UC_X86_REG_RDI: G})
check(got['zero'] == bytes(16) and state(u) == 3 and u.mem_read(B + C.ARGS, 16) == q(0xAAA1, 0xBBB2), 'a call: the answer is back')

HOOKS = {0x5c6ca0: lambda u: u.reg_write(UC_X86_REG_RAX, H), 0x60ff90: lambda u: u.reg_write(UC_X86_REG_RAX, 0x5555)}
u = mk(); u.mem_write(H + 0x9c, struct.pack('<I', 0x40123)); ask(u, 0, q(0xE1, 0xE2, 0, 0, 0, 0), (0,) * 4); seen, ok = run(u, B + C.CAVE, {UC_X86_REG_RDI: G})
check(ok and [s[:2] for s in seen if s[0] != 0x5c6ca0] == [(C.UNLOCK, G), (0x1040, G), (0x60ff90, 0x40123), (C.UNLOCK, G)] and all(s[2] == 8 for s in seen)
      and state(u) == 3 and u.mem_read(B + C.ARGS, 8) == q(0x5555), 'the part list of a vehicle: found, under the lock')
HOOKS = {0x5c6ca0: lambda u: u.reg_write(UC_X86_REG_RAX, 0)}
u = mk(); ask(u, 0, bytes(48), (0,) * 4); seen, ok = run(u, B + C.CAVE, {UC_X86_REG_RDI: G})
check(ok and 0x60ff90 not in [s[0] for s in seen] and u.mem_read(B + C.ARGS, 8) == q(0) and state(u) == 3, 'the part list of nothing: 0')

PU = mk()
def pad(lx, ly, l2, r2, ret=0, b=0x0002, blk=0):
    global HOOKS
    u = PU; u.mem_write(B + C.CTL, bytes(8) + q(B + 0x6001000)); u.mem_write(H, struct.pack('<I6B', b, lx, ly, 1, 255, l2, r2)); u.mem_write(B + C.PADBLK, struct.pack('<I', blk))
    HOOKS = {0x6001000: lambda u: u.reg_write(UC_X86_REG_RAX, ret)}
    before = bytearray(u.mem_read(H, 64)); before[:4] = struct.pack('<I', b if ret else b & ~blk)
    seen, ok = run(u, B + C.CAVE + C.PADR, {UC_X86_REG_RSI: H, UC_X86_REG_RDI: 7})
    assert ok and seen == [(0x6001000, 7, 8)] and u.reg_read(UC_X86_REG_RAX) & 0xffffffff == ret and bytes(u.mem_read(H, 64)) == before
    return struct.unpack('<H', u.mem_read(B + C.CTL + 2, 2))[0]
check(all(pad(v, 128, 0, 0) == 3 * (not 64 <= v < 192) and pad(128, v, 0, 0) == 3 * (not 64 <= v < 192) for v in range(256)) and pad(0, 128, 255, 255) == 3, 'controller: every place of the left stick')
check(all(pad(128, 128, v, 0) == (v >= 64) and pad(128, 128, 0, v) == (v >= 64) for v in range(256)), 'controller: every place of L2 and R2')
check(all(pad(128, 128, 0, 0, b=1 << i) == (1 << i & 0x73f4) for i in range(32)), 'controller: R3, the D-pad, L2, R2, circle, triangle and cross, no other button')
check(all(pad(128, 128, 0, 0, b=0xffffffff, blk=1 << i) == 0x73f4 for i in range(32)) and pad(0, 128, 0, 0, b=0xf0f0, blk=0xe0f0) == 0x70f3, 'controller: what the menu keeps for itself does not reach the game, but is seen')
check(pad(0, 0, 0, 0, ret=0x80920007, b=0x40, blk=0x40) == 0, 'controller: a failed read is left as it is')
check(pad(0, 128, 0, 0, b=0x40) == 0x43, 'controller: a button and the stick at once')
check(pad(0, 0, 255, 255, 0x80920007) == 0, 'controller: a failed read is no press')
print('FAILS:', fails); sys.exit(bool(fails))
