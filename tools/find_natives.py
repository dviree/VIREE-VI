#!/usr/bin/env python3
"""Find the game's script functions Vehicle Armour and Auto Drive need in a decrypted eboot.bin. Only reads.

  python3 find_natives.py [eboot.bin | folder to look in]
  python3 find_natives.py --npc-lod path/to/eboot.bin  # 003 candidates only, no game bytes printed

The functions are named by the 64-bit ids of the PC game (Kerosene, github.com/ACDevkit/Kerosene, MIT): whether this build
has the same ids is what this tells. A place in code is shown with the addresses its lea instructions load and the start of
what is there; a place in data with the relocations of the words around it."""
import mmap, os, re, struct, sys
IDS = {'part_fit': 0xF8D9720AB9633C40, 'part_remove': 0xBAF45734DD937C4E, 'part_get': 0x5F92584040AFFA8B,
       'veh_using': 0xE5D157829F6B52FE, 'in_any_veh': 0xE2DA35F466854298, 'player_ped': 0x6471F11FF69D8A77,
       'can_burst': 0xCAEF901A142F5B16, 'tank_damage': 0x5DFFE3EBA86A0418, 'tank_fires': 0xE64FB50048F67954,
       # Auto Drive
       'drive_wander': 0x62CC82FFB7FEBD6A, 'drive_coord': 0x9A6288581D5D55D0, 'drive_speed': 0x82CE26F7A3647B42,
       'drive_style': 0x827750982531E41C, 'drv_ability': 0xFBD03A3C4E6A0057, 'drv_aggr': 0x35EFB1C358CE09F7,
       'way_active': 0x3954A11BDFD4E440, 'way_coords': 0x3C0878C4D64CF2F8, 'near_node': 0x34DBCCABDC3002B3,
       'clear_tasks': 0xE9500D321E10C3ED, 'ent_coords': 0x6C660BB25792A0F9, 'ped_in_seat': 0x8F49AC9944BF22DD,
       'ent_speed': 0x5ACC207E04945AEF, 'temp_action': 0x4CC61ED63BD62311}
# RydeMe's own driving ("hurry up"): names from letilav0/VISE, most of them its guesses; distrlct1/kerosene-convoy's trace
AUTOPILOT = {'ap_to_coord': 0xB79C24D385DE0363, 'ap_mission_coord': 0x49303FCBD8C84B2C, 'ap_mission_ped': 0xA295A3E7493C5D63,
             'ap_state': 0xC6FC12853E50A12C, 'ap_drive_flag': 0x56E97964CDFBF2A6, 'ap_is_active': 0xBCC93DCE29E0A883,
             'ap_allow': 0x07E9C92EEC14D8A4, 'ap_get': 0xF15B520E5BC58EDA, 'ap_set': 0xBA00E44BE991C666,
             'veh_cruise': 0xCA3844AB49934A59, 'max_cruise': 0x460F48B9BFB5A556, 'drv_racing': 0xF15B4D68212A50A5,
             'is_racing': 0x8B9E8081D61EC556, 'clear_veh_tasks': 0x6C140CF048131153, 'clear_veh_now': 0x7283AAD6EBE439B3,
             'stop_halt': 0x0225E7D183F9CCF4, 'smooth_steer': 0x8604DA1A956F997C, 'rnd_wander': 0x92D2F165D48A28BA,
             'replan': 0xBC9EDC58F7E8F587, 'task_target': 0x4CA70A8B038A94FB, 'task_stuck': 0x3A8E5347150E48E1,
             'transport_flag': 0xD9CCAFF54577E7DE, 'veh_chase': 0xFC9C4CACC3F7571C}
NEWER = ((0x04a84d03, '80bbd800000001'), (0x063cd689, 'c5f810054f842e07'))   # bytes only the newer update has there


def parts(m):
    """[(rva, file offset, size, is code)] or None"""
    o, seg = 0, None
    if m[:4] in (b'\x4f\x15\x3d\x1d', b'\x54\x14\xf5\xee'):
        n = struct.unpack_from('<H', m, 0x18)[0]
        o, seg = 0x20 + n * 0x20, {}
        for i in range(n):
            p, off, _, _ = struct.unpack_from('<4Q', m, 0x20 + i * 0x20)
            if p & 0x800 and not p & 0xa:
                seg[p >> 20 & 0xfff] = off
    if m[o:o + 4] != b'\x7fELF':
        return None
    ph, out = struct.unpack_from('<Q', m, o + 0x20)[0], []
    for i in range(struct.unpack_from('<H', m, o + 0x38)[0]):
        t, fl, off, va, _, sz, _, _ = struct.unpack_from('<2I6Q', m, o + ph + i * 56)
        if t in (1, 0x61000010) and sz and (seg is None or i in seg):
            out.append((va, off if seg is None else seg[i], sz, fl & 1))
    return out


def at(m, ps, rva, n):
    for va, off, sz, _ in ps:
        if va <= rva < va + sz:
            return m[off + rva - va:off + min(sz, rva - va + n)]
    return b''


def pick(where):
    if os.path.isfile(where):
        return where
    for d, sub, files in os.walk(where):
        if d[len(where):].count(os.sep) > 4:
            sub[:] = []
        for f in files:
            p = os.path.join(d, f)
            if not f.lower().endswith('.bin') or os.path.getsize(p) < 100 << 20:
                continue
            try:
                with open(p, 'rb') as h, mmap.mmap(h.fileno(), 0, access=mmap.ACCESS_READ) as m:
                    ps = parts(m)
                    if ps and all(at(m, ps, a, len(b) // 2).hex() == b for a, b in NEWER):
                        return p
            except (OSError, ValueError, struct.error):
                pass
    sys.exit('No readable eboot.bin of the newer update under ' + where)


# ACDevkit/Kerosene sdk/vicehook/inc/natives.h and letilav0/VISE.
# Entity draw distance may have no effect on a ped's mesh selection.
def npc_lod(m, ps):
    if not all(at(m, ps, a, len(b) // 2).hex() == b for a, b in NEWER):
        sys.exit('Unrecognized build: expected 003')
    for name, value in [('player_control', IDS['player_ped']), ('get_entity_lod_dist', 0xD56B797C20DBF2F3),
                        ('set_entity_lod_dist', 0x58378840A04BF80F)]:
        key = struct.pack('<Q', value)
        hits = []
        for va, off, size, code in ps:
            if not code:
                continue
            if off + size > len(m):
                sys.exit('Truncated code segment')
            pos = m.find(key, off, off + size)
            while pos >= 0:
                x = m.rfind(bytes.fromhex('554889e5'), max(off, pos - 8192), pos)
                while x >= 0 and (va + x - off) % 16:
                    x = m.rfind(bytes.fromhex('554889e5'), max(off, pos - 8192), x)
                hits.append((va + pos - off, va + x - off if x >= 0 else None))
                pos = m.find(key, pos + 1, off + size)
        print(name, 'code hits:', len(hits))
        for pos, entry in hits[:4]:
            print(f'  id RVA {pos:08x}, candidate entry', hex(entry) if entry is not None else 'unknown')
        if name == 'player_control' and (len(hits) != 1 or hits[0][1] != 0x06b98eb0):
            print('WARNING: player control differs from calls.h')
    print('Candidates only. NPC mesh selection and argument types unverified.')


def main():
    if sys.argv[1:2] == ['--npc-lod']:
        if len(sys.argv) != 3:
            sys.exit('Expected --npc-lod path/to/eboot.bin')
        with open(pick(sys.argv[2]), 'rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
            return npc_lod(m, parts(m) or sys.exit('not a readable ELF'))
    path = pick(sys.argv[1] if len(sys.argv) > 1 else '/volume1/games')
    print('file:', path)
    f = open(path, 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    ps = parts(m) or sys.exit('not a readable ELF')
    print('parts:', ' '.join(f'{va:x}+{sz:x}{"x" if x else ""}' for va, _, sz, x in ps))
    # one pass for every id, whole file
    hits = {}
    for h in re.finditer(b'|'.join(re.escape(struct.pack('<Q', v)) for v in IDS.values()), m):
        hits.setdefault(struct.unpack('<Q', h[0])[0], []).append(h.start())
    want = {}                                   # relocations of the words around a place in data
    for name, v in IDS.items():
        places = hits.get(v, [])
        print(f'== {name}: {len(places)} place(s)')
        for f in places[:3]:
            p = next((p for p in ps if p[1] <= f < p[1] + p[2]), None)
            if not p:
                print(f'  file {f:x}'); continue
            rva = p[0] + f - p[1]
            print(f'  {"code" if p[3] else "data"} {rva:08x}: {m[max(0, f - 24):f + 40].hex()}')
            if not p[3]:
                for d in (-16, -8, 8, 16):
                    want[struct.pack('<Q', rva + d)] = (name, d)
                continue
            for q in re.finditer(rb'[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]', m[f - 24:f + 40]):
                t = f - 24 + q.start()
                to = rva - 24 + q.start() + 7 + struct.unpack_from('<i', m, t + 3)[0]
                print(f'    lea {to:08x}: {at(m, ps, to, 96).hex()}')
    if want:
        for h in re.finditer(b'|'.join(map(re.escape, want)), m):
            if h.start() % 8:
                continue
            info, add = struct.unpack_from('<2Q', m, h.start() + 8)
            if info & 0xffffffff in (1, 6, 7, 8):
                name, d = want[h[0]]
                print(f'  reloc {name}{d:+d}: type {info & 0xffffffff} to {add:x}: {at(m, ps, add, 96).hex()}')
    print('=== SLUT ===')


if __name__ == '__main__':
    main()
