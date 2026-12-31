"""asm/saves.s in an emulator, entered through its hook in the autosave job: an autosave stays one, ours goes to its slot once and never over a save."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import saves as F
from unicorn import *
from unicorn.x86_const import *
S = F.SYMS; code = F.code(); fails = 0
B, ST, BOX = 0x100000000, 0x7000000000, 0x1000000000
def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what); fails += not ok
def run(want=0, full=(), times=1):
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(B, 0x10000000); u.mem_map(ST, 0x10000); u.mem_map(BOX, 0x1000)
    c = bytearray(code); c[2:10] = struct.pack('<Q', BOX); u.mem_write(B + F.CAVE, bytes(c))
    u.mem_write(B + F.HOOK, b'\xe9' + struct.pack('<i', F.CAVE - F.HOOK - 5) + b'\x90')
    # what the game's two functions may do to the registers that are not theirs to keep
    spoil = b''.join(bytes([0x48, 0xc7, 0xc0 + r]) + b'\x99\x00\x00\x00' for r in (0, 1, 2)) + b'\x31\xf6\x31\xff\x4d\x31\xc0\x4d\x31\xc9\x4d\x31\xd2\x4d\x31\xdb\xc3'
    for k in ('PRINT', 'SELECT'): u.mem_write(B + S[k], spoil)
    for k in ('SLOT', 'AUTOFLAG', 'OPERATION', 'TITLE', 'C1', 'C2', 'C3', 'NAME'): u.mem_write(B + S[k], b'\x77' * (1 if k in ('AUTOFLAG', 'C3', 'NAME') else 4))
    for s in full: u.mem_write(B + S['FILES'] + s * 0x138 + 0x108, b'S')
    u.mem_write(BOX, struct.pack('<2I', want, 0)); calls, end = [], []
    keep = [UC_X86_REG_RBX, UC_X86_REG_RBP, UC_X86_REG_R12, UC_X86_REG_R13, UC_X86_REG_R14, UC_X86_REG_R15]
    def hook(u, a, n, _):
        for k in ('PRINT', 'SELECT'):
            if a - B == S[k]: calls.append((k, *(u.reg_read(r) for r in ((UC_X86_REG_RDI, UC_X86_REG_RSI, UC_X86_REG_RDX, UC_X86_REG_RCX, UC_X86_REG_R8D, UC_X86_REG_EAX) if k == 'PRINT' else (UC_X86_REG_EDI,))), u.reg_read(UC_X86_REG_RSP) % 16))
        for k in ('GO', 'BACK'):
            if a - B == S[k]: end.append(k); u.emu_stop()
    u.hook_add(UC_HOOK_CODE, hook); same = True
    for _ in range(times):
        for i, r in enumerate(keep): u.reg_write(r, 0x1111 * (i + 1))
        u.reg_write(UC_X86_REG_RSP, ST + 0x8000); regs = {UC_X86_REG_RDI: B + S['NAME'], UC_X86_REG_RSI: 0x16, UC_X86_REG_RDX: 0xd00d, UC_X86_REG_RCX: 0xcafe, UC_X86_REG_RAX: 0x1234}
        for r, v in regs.items(): u.reg_write(r, v)
        u.emu_start(B + F.HOOK, B + 0x500, count=400)
        same &= all(u.reg_read(r) == 0x1111 * (i + 1) for i, r in enumerate(keep)) and u.reg_read(UC_X86_REG_RSP) == ST + 0x8000
        if end[-1] == 'BACK': same &= all(u.reg_read(r) == v for r, v in regs.items()) and u.reg_read(UC_X86_REG_R8D) == 15
    g = lambda k, n=4: int.from_bytes(u.mem_read(B + S[k], n), 'little')
    return calls, end, same, struct.unpack('<2I', u.mem_read(BOX, 8)), [g('SLOT'), g('AUTOFLAG', 1), g('OPERATION'), g('TITLE'), g('C1'), g('C2'), g('C3', 1), g('NAME', 1)], u.reg_read(UC_X86_REG_EAX)
OLD = [0x77777777, 0x77, 0x77777777, 0x77777777, 0x77777777, 0x77777777, 0x77, 0x77]
c, e, k, b, m, a = run(); check(c == [] and e == ['BACK'] and k and b == (0, 0) and m == OLD, "no wish: the game's autosave, every register as it was, slot 15")
for s in (12, 13, 14):
    c, e, k, b, m, a = run(s, full=(0, 11, 15))
    check(c == [('PRINT', B + S['NAME'], 0x16, 0xd00d, 0xcafe, s, 0, 8), ('SELECT', s, 8)] and e == ['GO'] and k and b == (0, s) and m == [s, 0, 5, 0x1234, 0, 0, 0, 0] and a == s, f'slot {s}: as the menu does it, the wish is gone')
    c, e, k, b, m, a = run(s, full=(s,)); check(c == [] and e == ['BACK'] and k and b == (0, 0xff) and m == OLD, f'slot {s} has a save: an autosave instead')
for s in (1, 11, 15, 16, 0xffffffff):
    c, e, k, b, m, a = run(s); check(c == [] and e == ['BACK'] and k and m == OLD, f'slot {s}: not ours to write')
c, e, k, b, m, a = run(12, times=2); check(e == ['GO', 'BACK'] and k and len(c) == 2, "the next one is the game's autosave again")
print('FAILS:', fails); sys.exit(fails != 0)
