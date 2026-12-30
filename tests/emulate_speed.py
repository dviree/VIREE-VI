"""asm/speed.s in an emulator, entered through its hook: what it shows, when it leaves the altimeter to the game, and what it keeps."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import speed as F
from unicorn import *
from unicorn.x86_const import *
S = F.SYMS; code = F.code(); fails = 0
B, ST, H = 0x100000000, 0x7000000000, 0x1000000000
MAP, BOX, CAR, TXT, PAR, LST, ARR = (H + 0x1000 * i for i in range(1, 8))
def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what); fails += not ok
KEEP = [UC_X86_REG_R13, UC_X86_REG_R15]
def run(left=9, no=1, shown=0, lst=0x170, kind=0, car=1, txt=1, flying=0, par=1, name=0x20d9e1f5):
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(B, 0x10000000); u.mem_map(ST, 0x10000); u.mem_map(H, 0x10000)
    c = bytearray(code); c[2:10] = struct.pack('<Q', BOX); u.mem_write(B + F.CAVE, bytes(c))
    u.mem_write(B + F.HOOK, b'\xe9' + struct.pack('<i', F.CAVE - F.HOOK - 5) + b'\x90\x90')
    q = lambda a, v: u.mem_write(a, struct.pack('<Q', v))
    # what the game's two functions may do to the registers that are not theirs to keep
    spoil = b''.join(bytes([0x48, 0xc7, 0xc0 + r]) + b'\x99\x00\x00\x00' for r in (0, 1, 2)) + b'\x31\xf6\x31\xff\xc3'
    u.mem_write(B + S['SETTEXT'], spoil); u.mem_write(B + S['SETVIS'], spoil)
    u.mem_write(BOX, struct.pack('<8I', left, no, shown, lst, 1, 0x134, 0x20d9e1f5, 0) + b'87 km/h\0')
    q(B + S['VEHICLE'], CAR if car else 0); u.mem_write(CAR + 0xfa, bytes([kind]))
    q(MAP + 0x2d8, TXT if txt else 0); u.mem_write(MAP + 0x300, bytes([flying])); q(TXT + 0x70, PAR if par else 0)
    q(PAR + 0x170, LST); q(LST, TXT); q(LST + 8, ARR); u.mem_write(ARR + 0x134, struct.pack('<I', name))
    sp = ST + 0x8000; bp = sp + 0x800; u.reg_write(UC_X86_REG_RSP, sp); u.reg_write(UC_X86_REG_RBP, bp); u.reg_write(UC_X86_REG_RBX, MAP)
    u.mem_write(bp - 0x80, struct.pack('<I', 0x4321)); u.reg_write(UC_X86_REG_RDX, 0x4321)
    for i, r in enumerate(KEEP): u.reg_write(r, 0x1111 * (i + 1))
    calls, end = [], []
    def hook(u, a, n, _):
        a -= B
        for k in ('SETTEXT', 'SETVIS'):
            if a == S[k]: calls.append((k, u.reg_read(UC_X86_REG_RDI), u.reg_read(UC_X86_REG_RSI) & (0xff if k == 'SETVIS' else (1 << 64) - 1), u.reg_read(UC_X86_REG_RSP) % 16))
        for k in ('SHOW', 'BACK', 'OFF'):
            if a == S[k]: end.append(k); u.emu_stop()
    u.hook_add(UC_HOOK_CODE, hook); u.emu_start(B + F.HOOK, B + 0x500, count=500)
    keep = u.reg_read(UC_X86_REG_RSP) == sp and u.reg_read(UC_X86_REG_RBP) == bp and u.reg_read(UC_X86_REG_RBX) == MAP and u.reg_read(UC_X86_REG_RDX) == 0x4321 and all(u.reg_read(r) == 0x1111 * (i + 1) for i, r in enumerate(KEEP))
    b = struct.unpack('<3I', u.mem_read(BOX, 12)); seen = struct.unpack('<Q', u.mem_read(BOX + 0x30, 8))[0]
    return calls, end, keep and seen == MAP, b, u.reg_read(UC_X86_REG_R14), u.mem_read(MAP + 0x306, 1)[0]
T, HIDE, UNHIDE = ('SETTEXT', TXT, BOX + 0x20, 8), ('SETVIS', ARR, 0, 8), ('SETVIS', ARR, 1, 8)
c, e, k, b, r14, d = run()
check(c == [T, HIDE] and e == ['SHOW'] and k and b == (8, 1, 1) and r14 == 1, 'a new text: written, the arrow away, shown; the registers kept')
c, e, k, b, r14, d = run(no=5, shown=5)
check(c == [HIDE] and e == ['SHOW'] and b == (8, 5, 5) and k, 'the same text: not written again')
c, e, k, b, r14, d = run(lst=0)
check(c == [T] and e == ['SHOW'] and k, 'where the arrow is is not known: only the text')
check(run(name=7)[0] == [T] and run(par=0)[0] == [T], 'something else stands there, or nothing: left alone')
for kind in (1, 5, 6):
    c, e, k, b, r14, d = run(kind=kind, flying=1); check(c == [] and e == ['BACK'] and k and not d, f'an aircraft (kind {kind}): the game\'s altimeter')
c, e, k, b, r14, d = run(kind=13); check(e == ['SHOW'], 'a boat: shown')
c, e, k, b, r14, d = run(kind=1, flying=1, shown=4)
check(c == [UNHIDE] and e == ['BACK'] and k and b[2] == 0 and d == 1, 'from a car into an aircraft: the arrow back, the height written anew')
c, e, k, b, r14, d = run(left=0, shown=4); check(c == [UNHIDE] and e == ['OFF'] and k and b == (0, 1, 0) and d == 1, 'the ELF says nothing more: handed back')
c, e, k, b, r14, d = run(left=0); check(c == [] and e == ['OFF'] and k and b == (0, 1, 0) and not d, 'handed back once')
c, e, k, b, r14, d = run(car=0); check(c == [] and e == ['OFF'] and k, 'on foot: nothing')
c, e, k, b, r14, d = run(txt=0); check(c == [] and e == ['OFF'] and k, 'no such text in the minimap: nothing')
print('FAILS:', fails); sys.exit(fails != 0)
