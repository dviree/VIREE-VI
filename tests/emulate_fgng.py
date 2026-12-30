#!/usr/bin/env python3
"""FGNG without its logo and name (tools/fgng_quiet.py): its own code run before and after. python3 emulate_fgng.py <released ELF>"""
import os, struct, sys
from unicorn import *
from unicorn.x86_const import *
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import fgng_quiet as Q
old = open(sys.argv[1], 'rb').read()
new = Q.quiet(old)
bad = 0


def ok(c, t):
    global bad
    bad += not c
    print('ok  ' if c else 'FAIL', t)


def machine(b):
    u = Uc(UC_ARCH_X86, UC_MODE_64)
    u.mem_map(0x100000, 0x100000); u.mem_write(0x100000, b[Q.CORE:Q.CORE + 0x8fb90])   # the core
    u.mem_map(0x400000, 0x300000); u.mem_write(0x400000, b[0x4000:0x4000 + 0x173a40])  # the loader
    u.mem_map(0x800000, 0x20000); u.mem_map(0x900000, 0x1000)
    u.mem_write(0x900000, b'\xf4')
    return u


R = [UC_X86_REG_RDI, UC_X86_REG_RSI, UC_X86_REG_RDX, UC_X86_REG_RCX, UC_X86_REG_R8, UC_X86_REG_R9]


def call(u, f, a, stack=()):
    sp = 0x818000 - 8
    u.mem_write(sp, struct.pack('<Q', 0x900000) + b''.join(struct.pack('<q', x) for x in stack))
    for r, v in zip(R, a):
        u.reg_write(r, v & (1 << 64) - 1)
    u.reg_write(UC_X86_REG_RSP, sp)
    u.emu_start(f, 0x900000, count=20000)
    return u.reg_read(UC_X86_REG_RAX) & 0xffffffff


def logo(b):
    """a start: loading screens (a picture), then black. `on` is what the call in frame_draft gives. The brightest logo, its last state"""
    u, on = machine(b), struct.unpack('<I', b[Q.CORE + 0x160df:Q.CORE + 0x160e3])[0]
    top = 0
    for i in range(600):
        top = max(top, call(u, 0x100000 + 0x1ba20, [0x800000, 1000 + i * 33, 1, 0, 0, on], [1, 1 if i < 200 else 0]))
    return top, struct.unpack('<I', u.mem_read(0x800000, 4))[0]


def banner(b, want):
    u = machine(b)
    return call(u, 0x100000 + 0x1bd20, [0x800000, 1000, want, 0, 0x800100])


def note(b, kind):
    """does ng_note get past its test (1) or return at once (0)?"""
    u, got = machine(b), []
    u.mem_write(0x400000 + 0x18ab18, struct.pack('<Q', 0x800000))
    u.hook_add(UC_HOOK_CODE, lambda u, a, n, _: (got.append(a), u.emu_stop()), begin=0x40fcb4, end=0x40fcb4)
    call(u, 0x40fc33, [kind, 0x800000])
    return len(got)


ok(logo(old) == (255, 2), 'as released: the logo comes on the black after the loading screens')
ok(logo(new) == (0, 4), 'ours: never')
ok(banner(old, 2) == 1 and banner(new, 2) == 0, 'the name at the start: shown as released, not in ours')
ok(all(banner(old, 1 << k) == banner(new, 1 << k) == k for k in range(2, 10)), 'what went wrong is still shown, as released')
ok(banner(new, 2 | 1 << 8) == 8, 'also when both are due')
ok(note(old, 0) == 1 and note(new, 0) == 0, 'notifications: its news are not sent')
ok(note(old, 1) == note(new, 1) == 1, 'what went wrong is')
ok(len(old) == len(new) and sum(a != b for a, b in zip(old, new)) < 30 and b'PS5 FGNG' not in new, 'nothing else is changed')
print('FAILS:', bad)
sys.exit(bad != 0)
