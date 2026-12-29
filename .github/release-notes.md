Patches for **Grand Theft Auto VI** on PS5 and PS5 Pro (`PPSA38500`).

## New
- **Faster reversing** (page Car, Driving help, off until you turn it on): hold L2 and the car pulls harder backwards, up to about 60 or 90 km/h. Not confirmed on a console yet.
- **Drive the race: a proper start**: where the grid is beside the course (Beach Blast), our driver thought that it was stuck, crept and sometimes backed up. Now it drives straight into the course. Not confirmed on a console yet.
- **Race Assist helps from the grid too**, not only once you are on the course. Not confirmed on a console yet.
- **Race Assist** (page Race, off until you turn it on): in a race you only steer. Gas and brakes are done for you, by the bends of the course, the grip and how your car brakes. Press L2 and it lets go at once. Four modes, and live numbers on the page. Not confirmed on a console yet.
- **Race Advantage** (page Race, off until you turn it on): only in races, engine x1.25, brakes x1.5, traction and stability control. Your own settings are back after the race. Not confirmed on a console yet.
- **Brake strength**: x1.25 to x3 can now be told apart. The steps were nearly the same at speed before. Not confirmed on a console yet.
- **Speed it up (Jason) uses nitrous** in cars that have it, on straights and to get past others (after AutoDriveUnlocked 2.0, MIT). Can be turned off on the page Race; rests near the waypoint. Not confirmed on a console yet.

What came in earlier releases: [CHANGELOG.md](https://github.com/dviree/VIREE-VI/blob/main/CHANGELOG.md).

## Download
Use **one** of them, not both:
- **`VIREE_VI.elf`**: everything, with a web UI on port 4206. Load it **before** you start the game; with FGNG: FGNG first, then VIREE VI, then the game. Settings in `/data/viree_vi/config.txt`, log in `/data/viree_vi/viree_vi.log`.
- **`PPSA38500.xml`**: the patches for [PS Patch System](https://github.com/illusionyy/ps-patch-system). Copy it to `/data/user/patches/xml_prospero/` and turn on what you want there.

## Patches
| Patch | Version | By |
|---|---|---|
| Weather fix (3.0.0) and Rain fix (3.1.0), ELF only | | lowbit ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)) |
| Full weather fix (181 days) | 1.2.1 | Pouyatalebian ([GTAVI CustomPatch](https://github.com/Pouyapn/GTAVI_CustomPatch)), cycle by ZiZc3 |
| Remove Regional Censorship | 1.3 | exploitizm |
| Autosave Every 5 Minutes | 1.3 | exploitizm, based on [deFIATer](https://github.com/deFIATer/ps-patch-miami-complete-edition)'s relocation; preserves the hooked function's registers |
| Mandy replaces Lucia | 1.1 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| No clothing (Nearby NPCs, D-pad Left + R3) | 2.1 | [Miami Complete Edition](https://github.com/deFIATer/ps-patch-miami-complete-edition), deFIATer / ZiZc3 |
| No clothing (D-pad Down + R3) | 2.2 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| First person (R3 + D-pad Right) | 1.0 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| Smooth steering | 1.1 | Diner0l ([GTA6-Car-Smooth-Control](https://github.com/Diner0l/GTA6-Car-Smooth-Control), MIT), hot-wiring fix by lowbit ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)) |
| Max Relationship | 1.0 | GTA6-PS5-Web-Trainer (relocated) |
| Max Criminal Profile | 1.0 | GTA6-PS5-Web-Trainer (relocated) |
| Sky and side-lighting fix | 1.2.1 | Pouyatalebian ([GTAVI CustomPatch](https://github.com/Pouyapn/GTAVI_CustomPatch)) |
| No Dark Edges | 1.0 | OverkillLabs3 |
| No Vignette | 1.0 | ZiZc3 |
| PSSR sky flash fix (PS5 Pro) | 1.0 | Maksio2019 |
| No Motion Blur / No depth of field / No lens flare | 1.0 | ZiZc3 |
| Skip intro logos | 1.0 | ZiZc3 |
| Close game fix | 1.0 | Eizovoid |
| Remote Play vibration fix | 1.0 | brianbri6, VibePorter ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)) |
| Heavier thunder rain, Coke Baggie, Manifesticks (3.1.0, ELF only) | | lowbit ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)) |
| Traction, stability and launch control, brake strength, driving times (ELF only) | | atef1995 ([Driving Overhaul](https://github.com/atef1995/gta6-driving-overhaul), GPL-3.0-or-later) |
| Racing lines in Auto Drive (ELF only) | | pancakeofwallst ([Formula GTA](https://github.com/pancakeofwallst/formulagta), GPL-3.0-or-later) |
| Vehicle armour, Auto Drive (ELF only) | | ACDevkit ([Kerosene](https://github.com/ACDevkit/Kerosene), MIT) and its contributors akarakalp, D-E-N-U |
| Real Snow (ELF only) | | Pouyatalebian ([GTAVI CustomPatch](https://github.com/Pouyapn/GTAVI_CustomPatch)) |
| Water Sun Fix (ELF only, off by default) | | Diner0l ([GTA6-Water-Sun-Fix](https://github.com/Diner0l/GTA6-Water-Sun-Fix), GPL-3.0-or-later) |
| Radio station in the car (ELF only) | | lowbit ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)), built on ZiZc3's [VI-Patch](https://github.com/ZiZc3/VI-Patch) |
| Max Focus (ELF only, off by default) | | this project; level in the save found by [GronedWaffel](https://github.com/GronedWaffel/Caminos-GTA-6-Mod-Menu) |

## Don't combine
- **Full weather fix (181 days)** *or* one of VI-Patch's weather fixes, not both.
- **Remove Regional Censorship** *or* VI-Patch's *Uncensored*.
- **Mandy replaces Lucia** *or* VI-Patch's *Vicky replaces Lucia*.
- **Sky and side-lighting fix** *or* **No Dark Edges**, not both.
- **No lens flare** *or* VI-Patch's *No Bloom*.
- The code caves don't overlap VI-Patch (XML or payload, per its `caves.map`), Eizovoid's or ViralDoom's collections or the HEN Cheats Collection, but **do** collide with deFIATer's Miami Complete Edition pack. Don't merge with that one.

## Notes
- Turn off **Weather fix** when ViceTuner's Weather Fix is on (same hook).
- After a game update, wait until the patches are updated.
- Not every patch is confirmed on a console. Keep a copy of your save and try one patch at a time.
