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
check(c[1:] == [('skill', (0x072b3ff4, FOC, 3), 8, 0), ('skill', (0xd058819f, FOC, 3), 8, 0)] and st == (0, 1) and keep and ax == 1, 'both told: skill level 3 for Jason and Lucia, once')
c, st, keep, ax = once(2)
check(c[1:] == [('skill', (0xd058819f, FOC, 3), 8, 0)] and st == (0, 1), 'only Lucia')
c, st, keep, ax = once(12)
check(c[1:] == [('stat', (0x29bf0dee, FOC, w, 0xffffffff), 3, 8, 0) for w in (0x25350e5c, 0xb3634b85)] and st == (0, 1) and keep and ax == 1, 'the statistic: 3 for both')
# attribute 33 of the two characters, through a table built like the game's; the setter itself is the game's (FOCUS_SETTER = a file with its bytes)
real = open(os.environ['FOCUS_SETTER'], 'rb').read() if os.environ.get('FOCUS_SETTER') else None
def attrs(ask, v0, v1, ident=33, there=(1, 1), table=1, start=(53, 75), limit=100, shifted=False):
    u = mk(); got = []; T, E, ST2 = H + 0x100, H + 0x200, 0x400
    u.mem_write(B + S['REL'], b'\x48\xc7\xc0\x01\x00\x00\x00\xc3')
    u.mem_write(B + S['SETATTR'], real or b'\x89\x77\x2c\xc3')
    u.mem_write(B + S['CHARTAB'], struct.pack('<Q', T if table else 0)); u.mem_write(T, struct.pack('<QI', E, ST2))
    u.mem_write(H + 0x3000, struct.pack('<101I', *range(101))); u.mem_write(H + 0x2000, struct.pack('<QQH', 0, H + 0x3000, 101))
    u.mem_write(H + 0x2100, struct.pack('<QQQI', 0, 0, H + 0x2000, ident))
    u.mem_write(H + 0x4000, bytes(0x700))
    if real: u.mem_write(B + 0xA346098, struct.pack('<Q', H + 0x4800))
    for w in (0, 1):
        o = H + 0x1000 + w * 0x100
        u.mem_write(E + w * ST2 + 8, struct.pack('<Q', there[w])); u.mem_write(E + w * ST2 + 0x130, struct.pack('<Q', o))
        if shifted:
            u.mem_write(E + w * ST2 + 0x130, struct.pack('<QQ', H+0x2300, o))
            u.mem_write(H+0x2310, struct.pack('<Q', H+0x2400))
            u.mem_write(H+0x2418, struct.pack('<I', 32))
        u.mem_write(o, struct.pack('<QQQiiiiiiii', 0, H + 0x4000, H + 0x2100, start[w], 0, 0, 0, limit, start[w], start[w], start[w] + 1))
    def hook(u, a, n, _):
        if a == B + S['SETATTR']: got.append((u.reg_read(UC_X86_REG_RDI) - H, u.reg_read(UC_X86_REG_RSI) & 0xffffffff, u.reg_read(UC_X86_REG_RSP) % 16))
    u.hook_add(UC_HOOK_CODE, hook); u.mem_write(B + S['ASK'], struct.pack('<4I', ask, 0, v0, v1))
    for i, r in enumerate(R.values()): u.reg_write(r, 0x1111 * (i + 1))
    sp = ST + 0x8008; u.reg_write(UC_X86_REG_RSP, sp); u.mem_write(sp, struct.pack('<Q', B + 0x500))
    u.emu_start(B + C, B + 0x500, count=20000)
    keep = all(u.reg_read(r) == 0x1111 * (i + 1) for i, r in enumerate(R.values())) and u.reg_read(UC_X86_REG_RSP) == sp + 8 and u.reg_read(UC_X86_REG_RAX) == 1
    ob = [struct.unpack('<6i', u.mem_read(H + 0x1018 + w * 0x100, 24)) for w in (0, 1)]
    return got, [(o[0], o[5]) for o in ob], keep, struct.unpack('<II', u.mem_read(B + S['ASK'], 8))
g, o, k, st = attrs(48, 100, 100, shifted=True)
check(g == [(0x1000, 100, 8), (0x1100, 100, 8)] and k, '32 then 33: only the second pointer is used')
for other in (32, 34):
    g, o, k, st = attrs(48, 100, 100, shifted=True, ident=other)
    check(not g and k, '32 then wrong ID: no call')
g, o, k, st = attrs(48, 100, 100)
check(g == [(0x1000, 100, 8), (0x1100, 100, 8)] and [x[1] for x in o] == [100, 100] and k and st == (0, 1), 'attribute 33: both to 100, all registers kept')
g, o, k, st = attrs(32, 0, 75, start=(53, 100)); check(g == [(0x1100, 75, 8)] and [x[1] for x in o] == [53, 75] and k and st == (0, 1), 'attribute 33: only the second one, back to its own 75')
for n, a in (('another attribute there', dict(ident=35)), ('no characters', dict(there=(0, 0))), ('no table', dict(table=0))):
    g, o, k, st = attrs(48, 100, 100, **a); check(not g and k and st == (0, 1), 'attribute 33: ' + n + ': nothing called')
if real:
    import re
    look = re.findall(r'FM_SETATTR \+ (\w+?)u, \{ ([^}]*)\}', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'payload', 'focus_meter.h')).read())
    check(len(look) == 2 and all(real[int(o, 0):][:12] == bytes(int(v, 16) for v in x.split(',')) for o, x in look), "the bytes the ELF looks for are in the game's own setter, at that place")
    g, o, k, st = attrs(48, 100, 250); check(o == [(100, 100), (100, 100)] and k, "the game's own setter: points and rank 100, more is clamped to the limit")
    g, o, k, st = attrs(48, 100, 100, limit=75, start=(53, 60)); check(o == [(75, 75), (75, 75)] and k, "the game's own setter: a limit of 75 stays 75")
def meter(off, back, cls, own=H + 0x100):
    u = mk(); u.mem_write(H + 0x10, struct.pack('<Q', own)); u.mem_write(H + 0x100, struct.pack('<Q', cls))
    bp = ST + 0x8000; u.mem_write(bp - 0x288, struct.pack('<Q', 0x1234)); sp = ST + 0x7000
    for r, v in ((UC_X86_REG_RBP, bp), (UC_X86_REG_RSP, sp), (UC_X86_REG_R15, H), (UC_X86_REG_RAX, 5), (UC_X86_REG_RCX, 6)): u.reg_write(r, v)
    u.emu_start(B + C + off, B + back, count=100)
    ok = [u.reg_read(r) for r in (UC_X86_REG_RAX, UC_X86_REG_RCX, UC_X86_REG_R13, UC_X86_REG_RSP, UC_X86_REG_RIP)] == [5, 6, 0x1234, sp, B + back]
    return ok, struct.unpack('<Q', u.mem_read(B + S['METER'], 8))[0]
for off, back in ((0x1c0, S['BACK1']), (0x1d0, S['BACK2'])):
    check(meter(off, back, B + S['FCLASS']) == (True, H), f'meter hook {off:#x}: Focus is noted, the replaced instruction done')
    check(meter(off, back, B + S['FCLASS'] + 0x780) == (True, 0), f'meter hook {off:#x}: another ability is not')
check(meter(0x1c0, S['BACK1'], 0, 0) == (True, 0) and meter(0x1c0, S['BACK1'], 0, 0x13) == (True, 0), 'meter without an owner, or an odd one: left alone')
print('FAILS:', fails); sys.exit(bool(fails))
