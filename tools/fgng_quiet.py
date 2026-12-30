#!/usr/bin/env python3
"""FGNG Community v1.0.0-lsfg4 (GPL-3.0-or-later; Swordpdf, bsk193, jamesst20, johnnybarroso) without its logo and its name on the
screen. What it does with the frames is not touched.

  python3 fgng_quiet.py <the released ELF> <out.elf>

Source of the ELF: https://github.com/johnnybarroso/ps5-fgng-gta6-ppsa01547 (tag v1.0.0-lsfg4). The changes, all of them:
  core/text.c frame_draft:       ti_intro_step gets on = 0, as with the debug build's intro=0: no logo after the loading screens
  core/textinfo.c ti_banner_step: the banner "PS5 FGNG ... FRAME GEN ON" at the start is never due; what went wrong is still shown
  loader/life.c ng_note:         notifications of the kind INFO are not sent, as with intro=0; what went wrong still is
  both:                          "PS5 FGNG" at the head of what is left reads "FrameGen"
Its tabs, the logo on the pause menu and the QR code are settings of its own (game_menu, web_qr): payload/fg.h, fg_hide."""
import hashlib, sys
WANT = '317e7404c04c028a64cbbafd2622be723bc7840c0940fca128adf61184682b97'
CORE = 0xb0880 + 0x4000         # ng_core_img in the file
EDITS = [                       # place in the file, old, new
    (CORE + 0x160dd, '41b901000000', '41b900000000'),
    (CORE + 0x1bd3e, '83e2fe', '83e2fc'),
    (0xfcae + 0x4000, '0f8585010000', 'e98601000090'),
    (0x13cbd, b'PS5 FGNG', b'FrameGen'),
    (0xced82, b'PS5 FGNG', b'FrameGen'),
]


def quiet(b):
    if hashlib.sha256(b).hexdigest() != WANT:
        sys.exit('not FGNG Community v1.0.0-lsfg4')
    b = bytearray(b)
    for at, old, new in EDITS:
        if isinstance(old, str):
            old, new = bytes.fromhex(old), bytes.fromhex(new)
        if len(old) != len(new) or bytes(b[at:at + len(old)]) != old:
            sys.exit(f'{at:#x}: not the bytes expected')
        b[at:at + len(old)] = new
    return bytes(b)


if __name__ == '__main__':
    out = quiet(open(sys.argv[1], 'rb').read())
    open(sys.argv[2], 'wb').write(out)
    print(sys.argv[2], hashlib.sha256(out).hexdigest())
