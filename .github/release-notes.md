Patches for **Grand Theft Auto VI** on PS5 and PS5 Pro (`PPSA38500`).

## New
- **The VIREE VI app in the PS5's Media tab** is installed again when an earlier try failed; the web UI's Log page (Logg) has a button for it too.
- **The web UI moved to port 4206** (Dump Forge uses 8095 too): `http://<PS5 IP>:4206/`. Make a phone bookmark again.
- Auto Drive: the stick, triggers and the stop button work while the car brakes too, and stopping while the game is paused takes effect.
- **Vehicle armour**: bulletproof glass, tyre armour, body armour and a protected tank on the vehicle you sit in.
- **Auto Drive**: to the waypoint or around the city. Calm, fast, aggressive or off-road, 30 to 200 km/h. The left stick, L2 or R2 takes over.

Both are on the page **Bil** of the web UI (port 4206), for the newer game update. Nothing goes into the game before you press a button. Not confirmed on a console yet.

Everything older: [CHANGELOG.md](https://github.com/dviree/VIREE-VI/blob/main/CHANGELOG.md).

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
| Vehicle armour, Auto Drive (ELF only) | | ACDevkit ([Kerosene](https://github.com/ACDevkit/Kerosene), MIT) and its contributors akarakalp, D-E-N-U |
| Real Snow (ELF only) | | Pouyatalebian ([GTAVI CustomPatch](https://github.com/Pouyapn/GTAVI_CustomPatch)) |
| Water Sun Fix (ELF only, off by default) | | Diner0l ([GTA6-Water-Sun-Fix](https://github.com/Diner0l/GTA6-Water-Sun-Fix), GPL-3.0-or-later) |
| Radio station in the car (ELF only) | | lowbit ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)), built on ZiZc3's [VI-Patch](https://github.com/ZiZc3/VI-Patch) |
| 120 Hz output (ELF only) | | HSgod ([ViceTuner](https://github.com/HSgod/ViceTuner)) |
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
