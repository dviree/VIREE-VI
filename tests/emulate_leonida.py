"""payload/leonida_code.h in an emulator: Coke Baggie, the Manifesticks' answers and the one call of malloc.
No Yellow Tint runs for real in tests/payload_host.c: the emulator gets three-operand AVX wrong."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import json
import leonida as L
from unicorn import *
from unicorn.x86_const import *
B, ST, H = 0x100000000, 0x7000000000, 0x1000000000
fails = 0
def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what); fails += not ok
d = json.load(open(L.SRC))
RET = b'\xc3'
def mk(cave, code, hooks):
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(B, 0x10000000); u.mem_map(ST, 0x20000); u.mem_map(H, 0x200000)
    u.mem_write(B + cave, code)
    for a, _, b in hooks: u.mem_write(B + a, b)
    u.reg_write(UC_X86_REG_RSP, ST + 0x10008)
    return u
f32 = lambda x: struct.pack('<f', x)
u32 = lambda x: struct.pack('<I', x & 0xffffffff)
def rd32(u, a): return struct.unpack('<I', u.mem_read(a, 4))[0]

# --- Coke Baggie
bc, bcode, bh, bst, _ = L.move(d['baggie'])
BAG, KEY = 0x86c4f67d, 0x152d08a3
t = {h[0]: h[0] + 5 + struct.unpack('<i', h[2][1:5])[0] for h in bh}
ev = t[0x26bbcf5]
def event(ped, phase, item, used, opened, at=99000):
    u = mk(bc, bcode, bh)
    for a in (0x1040, 0xff0, 0x322bc0): u.mem_write(B + a, RET)
    u.mem_write(B + bst, struct.pack('<6I', KEY, 0, 0, 0, at, opened)); u.mem_write(B + 0xe6b5d30, u32(100000)); u.mem_write(B + 0xdbf8000, struct.pack('<Q', H + 0x5000))
    u.mem_write(H + 0x600, struct.pack('<8I', 0, 0, 0, 0, item, 0, used, 0))
    seen = []
    u.hook_add(UC_HOOK_CODE, lambda u, a, n, _: seen.append(u.reg_read(UC_X86_REG_RDI)) if a == B + 0x322bc0 else None)
    for r, v in ((UC_X86_REG_R15, ped), (UC_X86_REG_R13, phase), (UC_X86_REG_RBX, H + 0x600), (UC_X86_REG_RDI, 0x1234)): u.reg_write(r, v)
    sp = u.reg_read(UC_X86_REG_RSP); u.mem_write(sp, struct.pack('<Q', B + 0x500))
    u.emu_start(B + ev, B + 0x500, count=300)
    s = struct.unpack('<6I', u.mem_read(B + bst, 24))
    return rd32(u, H + 0x618), s[2], s[3], s[5], seen == [0x1234] and u.reg_read(UC_X86_REG_RSP) == sp + 8
me = H + 0x5000
check(event(me, 2, BAG, 1, 1) == (1, 1, 0, 0, True), 'baggie: the use is told to the script once')
check(event(me, 2, BAG, 1, 0) == (0, 0, 1, 0, True), 'baggie: a second report of the same one is kept from it')
check(event(me, 2, 0x111, 1, 0) == (1, 0, 0, 0, True) and event(me + 8, 2, BAG, 1, 0) == (1, 0, 0, 0, True), 'baggie: other items and other people are left alone')
u = mk(bc, bcode, bh)
for a in (0x1040, 0xff0): u.mem_write(B + a, RET)
locked = []; u.hook_add(UC_HOOK_CODE, lambda u, a, n, _: locked.append((a - B, u.reg_read(UC_X86_REG_RDI))) if a - B in (0x1040, 0xff0) else None)
u.mem_write(H + 0x100, struct.pack('<QQI', H + 0x200, H + 0x300, 0)); u.reg_write(UC_X86_REG_R15, H + 0x100); u.reg_write(UC_X86_REG_RDI, 0x4321)
sp = u.reg_read(UC_X86_REG_RSP); u.mem_write(sp, struct.pack('<Q', B + 0x500)); u.emu_start(B + t[0x6c4f8e6], B + 0x500, count=400)
check(locked == [(0x1040, 0x4321)] and struct.unpack('<Q', u.mem_read(B + bst + 0x18, 8))[0] == 0, 'baggie: the lock is still taken, a question about nothing is no baggie')
u.mem_write(B + bst, struct.pack('<6IQ', KEY, 0, 0, 0, 0, 0, H + 0x700)); u.mem_write(H + 0x700, struct.pack('<Q', 1)); u.mem_write(B + 0xe6b5d30, u32(100000))
u.reg_write(UC_X86_REG_RSP, sp); u.reg_write(UC_X86_REG_RDI, 0x4321); u.emu_start(B + t[0x6c5c858], B + 0x500, count=100)
check(locked[-1] == (0xff0, 0x4321) and struct.unpack('<6I', u.mem_read(B + bst, 24)) == (KEY, 1, 0, 0, 100000, 1), 'baggie: started is noted and the lock given back')

# --- the sticks
ask, mem, hooks, once = L.sticks()
def asks(site, item, price):
    u = mk(L.SK_ASK, ask, hooks); u.mem_write(B + L.SK_STATE + 0x20, struct.pack('<II', *price))
    for a in (0x3790290, 0x207df40): u.mem_write(B + a, b'\xb8' + u32(a) + RET)
    u.reg_write(UC_X86_REG_RSI, item); u.emu_start(B + site, B + site + 5, count=30); return u.reg_read(UC_X86_REG_RAX)
for site, own, _ in L.SK_HOOKS:
    check(asks(site, 0x06210773, (5, 0)) == 1 and asks(site, 0x38586be1, (0, 5)) == 1 and asks(site, 0x38586be1, (5, 0)) == own and asks(site, 0x06210773, (0, 5)) == own
          and asks(site, 0x111, (5, 5)) == own, f'sticks: {site:#x}: yes while on sale, else the game\'s own answer')
G = [getattr(sys.modules['unicorn.x86_const'], 'UC_X86_REG_' + r) for r in 'RAX RBX RCX RDX RSI RDI RBP R8 R9 R10 R11 R12 R13 R14 R15'.split()]
X = [getattr(sys.modules['unicorn.x86_const'], f'UC_X86_REG_XMM{i}') for i in range(1, 16)]
def memory(fn, off):
    u = mk(L.SK_MEM, mem, once); calls = []
    site = once[0][0]; u.mem_write(B + 0xd6b7e58, f32(.7)); u.mem_write(B + L.SK_STATE + 0x210, struct.pack('<Q', B + 0x9000 if fn else 0))
    # malloc: spoils everything it may
    u.mem_write(B + 0x9000, bytes.fromhex('0f57c9 0f57d2 0f57ff 4d31c0 4d31c9 4d31d2 4d31db 31f6 31d2'.replace(' ', '')) + b'\x48\xb8' + struct.pack('<Q', H + 0x1000) + b'\x31\xc9' + RET)
    u.hook_add(UC_HOOK_CODE, lambda u, a, n, _: calls.append((u.reg_read(UC_X86_REG_RDI), u.reg_read(UC_X86_REG_RSP) % 16)) if a == B + 0x9000 else None)
    for i, r in enumerate(G): u.reg_write(r, 0x1111111111 * (i + 1))
    for i, r in enumerate(X): u.reg_write(r, 0x1234567890abcdef1234567890 + i)
    sp = ST + 0x10000 + off; u.reg_write(UC_X86_REG_RSP, sp); u.reg_write(UC_X86_REG_EFLAGS, 0x8d7); u.mem_write(sp - 128, b'\x77' * 256); u.mem_write(H + 0x1000, b'\x99' * 0x1000)
    u.emu_start(B + site, B + site + 8)
    keep = all(u.reg_read(r) == 0x1111111111 * (i + 1) for i, r in enumerate(G)) and all(u.reg_read(r) == 0x1234567890abcdef1234567890 + i for i, r in enumerate(X))
    keep &= u.reg_read(UC_X86_REG_RSP) == sp and u.mem_read(sp - 128, 256) == b'\x77' * 256 and u.reg_read(UC_X86_REG_EFLAGS) & 0x8d5 == 0x8d5 and u.reg_read(UC_X86_REG_XMM0) == struct.unpack('<I', f32(.7))[0]
    return calls, keep, struct.unpack('<QQI', u.mem_read(B + L.SK_STATE + 0x210, 20)), bytes(u.mem_read(H + 0x1000, 0x1000)) == bytes(0x1000)
for off in (0, 8):
    c, keep, st, z = memory(1, off)
    check(c == [(L.SK_SIZE, 8)] and keep and st == (0, H + 0x1000, 1) and z, f'memory: asked for once, zeroed, every register, flag and the red zone kept (stack +{off})')
c, keep, st, z = memory(0, 8)
check(c == [] and keep and st == (0, 0, 0), 'memory: not asked: nothing but the game\'s own instruction')
print('FAILS:', fails); sys.exit(fails > 0)
