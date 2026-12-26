"""asm/focus.s in an emulator: what is called, with which arguments, alignment, and what the meter hook leaves behind."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import focus as F
from unicorn import *
from unicorn.x86_const import *
S = F.SYMS; C = F.CAVE; code = F.code(); fails = 0
B, ST, H = 0x100000000, 0x7000000000, 0x1000000000   # the game loads somewhere, not at 0
def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what); fails += not ok
def mk():
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(B, 0x10000000); u.mem_map(ST, 0x10000); u.mem_map(H, 0x10000)
    u.mem_write(B + C, code)
    return u
R = dict(rbx=UC_X86_REG_RBX, r12=UC_X86_REG_R12, r13=UC_X86_REG_R13, r14=UC_X86_REG_R14, r15=UC_X86_REG_R15, rbp=UC_X86_REG_RBP)
def once(ask):
    u = mk(); calls = []
    u.mem_write(B + S['REL'], b'\x48\xc7\xc0\x01\x00\x00\x00\xc3')
    u.mem_write(B + S['SKILL'], b'\x31\xc0\xc3'); u.mem_write(B + S['STAT'], b'\x31\xc0\xc3')
    u.mem_write(B + S['ASK'], struct.pack('<II', ask, 0))
    def hook(u, a, n, _):
        a -= B
        if a in (S['REL'], S['SKILL'], S['STAT']):
            sp = u.reg_read(UC_X86_REG_RSP); di = u.reg_read(UC_X86_REG_RDI)
            if a == S['REL']: calls.append(('rel', di, sp % 16)); return
            args, res, cnt = struct.unpack('<QQi', u.mem_read(di, 20))
            v = struct.unpack('<3Q', u.mem_read(args, 24)); u.mem_write(res, b'\xaa' * 8)
            calls.append(('skill', v, sp % 16, cnt) if a == S['SKILL'] else ('stat', struct.unpack('<4I', u.mem_read(v[0], 16)), v[1] & 0xffffffff, sp % 16, cnt))
    u.hook_add(UC_HOOK_CODE, hook)
    for i, r in enumerate(R.values()): u.reg_write(r, 0x1111 * (i + 1))
    sp = ST + 0x8008; u.reg_write(UC_X86_REG_RSP, sp); u.mem_write(sp, struct.pack('<Q', B + 0x500)); u.reg_write(UC_X86_REG_RDI, 0x77)
    u.emu_start(B + C, B + 0x500, count=1000)
    keep = all(u.reg_read(r) == 0x1111 * (i + 1) for i, r in enumerate(R.values())) and u.reg_read(UC_X86_REG_RSP) == sp + 8
    return calls, struct.unpack('<II', u.mem_read(B + S['ASK'], 8)), keep, u.reg_read(UC_X86_REG_RAX)
FOC = 0xe391e9e5
c, st, keep, ax = once(0)
check(c == [('rel', 0x77, 8)] and st == (0, 0) and keep and ax == 1, 'nothing asked: only the call that was there, its answer and all registers kept')
c, st, keep, ax = once(3)
check(c[1:] == [('skill', (0x072b3ff4, FOC, 3), 8, 0), ('skill', (0xd058819f, FOC, 3), 8, 0)] and st == (0, 1) and keep and ax == 1, 'both told: skill level 3 for Lucia and Jason, once')
c, st, keep, ax = once(2)
check(c[1:] == [('skill', (0xd058819f, FOC, 3), 8, 0)] and st == (0, 1), 'only Jason')
c, st, keep, ax = once(12)
check(c[1:] == [('stat', (0x29bf0dee, FOC, w, 0xffffffff), 3, 8, 0) for w in (0x25350e5c, 0xb3634b85)] and st == (0, 1) and keep and ax == 1, 'the statistic: 3 for both')
def meter(off, back, cls, own=H + 0x100):
    u = mk(); u.mem_write(H + 0x10, struct.pack('<Q', own)); u.mem_write(H + 0x100, struct.pack('<Q', cls))
    bp = ST + 0x8000; u.mem_write(bp - 0x288, struct.pack('<Q', 0x1234)); sp = ST + 0x7000
    for r, v in ((UC_X86_REG_RBP, bp), (UC_X86_REG_RSP, sp), (UC_X86_REG_R15, H), (UC_X86_REG_RAX, 5), (UC_X86_REG_RCX, 6)): u.reg_write(r, v)
    u.emu_start(B + C + off, B + back, count=100)
    ok = [u.reg_read(r) for r in (UC_X86_REG_RAX, UC_X86_REG_RCX, UC_X86_REG_R13, UC_X86_REG_RSP, UC_X86_REG_RIP)] == [5, 6, 0x1234, sp, B + back]
    return ok, struct.unpack('<Q', u.mem_read(B + S['METER'], 8))[0]
for off, back in ((0x180, S['BACK1']), (0x190, S['BACK2'])):
    check(meter(off, back, B + S['FCLASS']) == (True, H), f'meter hook {off:#x}: Focus is noted, the replaced instruction done')
    check(meter(off, back, B + S['FCLASS'] + 0x780) == (True, 0), f'meter hook {off:#x}: another ability is not')
check(meter(0x180, S['BACK1'], 0, 0) == (True, 0) and meter(0x180, S['BACK1'], 0, 0x13) == (True, 0), 'meter without an owner, or an odd one: left alone')
print('FAILS:', fails); sys.exit(bool(fails))
