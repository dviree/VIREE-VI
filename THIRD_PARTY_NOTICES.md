# Third-party notices

VIREE VI's own code is under the [GNU General Public License, version 3](LICENSE): GPL-3.0-only, as one of the files it is built with
(`payload/core/ptwalk.c`) is. The parts below come from, or follow, other people's work. Each keeps its own licence and copyright.

## Under the GPL-3.0

The text is in [LICENSE](LICENSE).

| What | From | Where |
|---|---|---|
| Writing into the game's memory | [ps5debug-NG](https://github.com/OpenSourcereR-dev/ps5debug-NG) by OpenSourcereR, through GTAVI CustomPatch | `payload/core/ptwalk.c`, `ptwalk.h` |
| Racing lines | [Formula GTA](https://github.com/pancakeofwallst/formulagta) by pancakeofwallst (or later) | `payload/own/race_lines.h`, `course.h` |
| Driving Overhaul | [gta6-driving-overhaul](https://github.com/atef1995/gta6-driving-overhaul) by atef1995 (or later) | `payload/overhaul.h` |
| Water Sun Fix | [GTA6-Water-Sun-Fix](https://github.com/Diner0l/GTA6-Water-Sun-Fix) by Diner0l (or later) | `payload/water_sun.h` |
| Parts of Real Snow | [Dynamic Weather & Seasons](https://github.com/kGierek/dynamic-weather-seasons) by kGierek (or later), after larp-weather-fix by sov87 | `payload/snow.h` |
| Weather addresses | [ViceTuner](https://github.com/HSgod/ViceTuner) by HSgod | `blobs/b3.json`, `asm/weather_mailbox.s` |
| Weather fix, older build's addresses | [ps5-gta6-weather](https://github.com/lowbit/ps5-gta6-weather) by lowbit | `payload/stuck.h` |
| `FGNG_quiet.elf` in the releases | [FGNG](https://github.com/Swordpdf/ps5-fgng) by Swordpdf, [FGNG Community](https://github.com/johnnybarroso/ps5-fgng-gta6-ppsa01547) by johnnybarroso, bsk193, jamesst20 (or later); changed by `tools/fgng_quiet.py` | releases |
| Start-up code and libc of the ELF | [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) (or later) | linked into the ELF |

Ideas only, no code taken: [No Rubberbanding](https://github.com/viper-mods/mod-no-rubberbanding) (`payload/rubber.h`),
[Caminos](https://github.com/GronedWaffel/Caminos-GTA-6-Mod-Menu) by GronedWaffel (Max Focus), [LPDFR](https://github.com/lpdfrmod/lpdfr) (`payload/siren.h`).

## Under the MIT licence

| What | From | Licence text |
|---|---|---|
| Own driver, Skip Trip, auto drive in the cinematic camera | [AutoDriveUnlocked](https://github.com/EraSoftware/AutoDriveUnlocked) 2.0 by Polaris | [payload/own/LICENSE.txt](payload/own/LICENSE.txt) |
| Driving helps, races | [better-driving](https://github.com/sephirods/better-driving) by mirrox1337 and sephirods | [better-driving-LICENSE.txt](payload/third_party/better-driving-LICENSE.txt) |
| Races: who is in the way | [Coil FSD](https://github.com/sephirods/coil-fsd) by sephirods | [coil-fsd.txt](LICENSES/coil-fsd.txt) |
| Menu in the game's phone | [gta6-phone-menu](https://github.com/gabeparra/gta6-phone-menu) by gabeparra | [LICENSE](payload/third_party/gta6-phone-menu/LICENSE) |
| Add Money, the phone's addresses | [OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu) by James St-Pierre | [LICENSE](payload/third_party/open-leonida-menu/LICENSE) |
| Run indoors, hotels | [Sprint Indoors & Hotel Fast Travel](https://gitlab.com/Derksniff/gta6-sprint-indoors-hotel-fast-travel) by Derksniff | [LICENSE.txt](payload/third_party/sprint-indoors-hotel-fast-travel-LICENSE.txt) |
| Vehicle armour, Auto Drive, cheats | [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit | [Kerosene.txt](LICENSES/Kerosene.txt) |
| Driving flags | [kerosene-convoy](https://github.com/distrlct1/kerosene-convoy) by distrlct1 | [kerosene-convoy.txt](LICENSES/kerosene-convoy.txt) |
| Traffic makes way | [Make Way](https://github.com/nilszh/make-way) by nilszh, [SirenMod](https://github.com/Doffo-1/SirenMod) by Doffo-1 | [MakeWay.txt](LICENSES/MakeWay.txt), [SirenMod.txt](LICENSES/SirenMod.txt) |
| Memory layouts, run indoors | [VISE](https://github.com/letilav0/VISE) by letilav0 | [VISE.txt](LICENSES/VISE.txt) |
| Speedometer | [gta-vi-minimap-speedometer](https://github.com/nvianin/gta-vi-minimap-speedometer) by nvianin | [gta-vi-minimap-speedometer.txt](LICENSES/gta-vi-minimap-speedometer.txt) |
| Smooth steering | [GTA6-Car-Smooth-Control](https://github.com/Diner0l/GTA6-Car-Smooth-Control) by Diner0l | [GTA6-Car-Smooth-Control.txt](LICENSES/GTA6-Car-Smooth-Control.txt) |
| Decoders in the radio player | [dr_libs](https://github.com/mackron/dr_libs) by David Reid, [stb](https://github.com/nothings/stb) by Sean Barrett | [vi-radio-decoders.txt](LICENSES/vi-radio-decoders.txt) |

## No licence stated by the author

These projects have no licence file of their own that we could find (looked at on 2027-01-01). Their work belongs to them, is credited here,
and is **not** covered by this repository's licence: ask its author before you use it elsewhere. Are you one of them, and want something
changed or taken out? Open an issue.

| What | From | Where |
|---|---|---|
| Radio station in the car, rain fix, heavier thunder rain, Coke Baggie, Manifesticks, hot-wiring fix, parts of the newer build's table | [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) by lowbit | `asm/station.c`, `payload/station.h`, `rain.h`, `stuck.h`, `extras.h`, `sticks.h`, `leonida_code.h`, `blobs/leonida.json`, `asm/stick_*.s`, `asm/smooth_steer.s`, `blobs/b3.json` |
| Mandy replaces Lucia, No clothing, First person, 181-day cycle, several patches, the radio player | [VI-Patch](https://github.com/ZiZc3/VI-Patch) by ZiZc3 (player with lowbit) | `src/PPSA38500.xml`, `payload/third_party/vi_radio_elf.h` |
| Weather fix, sky fix, Real Snow, process and log helpers | [GTAVI CustomPatch](https://github.com/Pouyatalebian/GTAVI_CustomPatch) by Pouyatalebian; its `ptwalk.c` is GPL-3.0 | `src/PPSA38500.xml`, `payload/snow.h`, `payload/core/ps5_sys.c` |
| Autosave place, No clothing (Nearby NPCs) | [Miami Complete Edition](https://github.com/deFIATer/ps-patch-miami-complete-edition) by deFIATer, with exploitizm's autosave | `src/PPSA38500.xml`, `asm/autosave.s`, `asm/npc_filter.s` |
| Regional censorship, autosave | exploitizm | `asm/censorship.s`, `asm/autosave.s` |
| Close game fix and visual patches | [Eizovoid](https://github.com/Eizovoid/gta-vi-ps5-patches), OverkillLabs3 | `src/PPSA38500.xml` |
| PSSR sky flash fix | [gta6-sky-fix-pssr](https://github.com/Maksio2019/gta6-sky-fix-pssr) by Maksio2019 | `src/PPSA38500.xml` |
| Newer build's Mandy, No clothing and Weather fix | [HEN Cheats Collection](https://github.com/TeeKay87/HEN-Cheats-Collection) (k4k0gh0st, TeeKay87) | `blobs/b3.json` |
| Max Relationship, Max Criminal Profile | GTA6-PS5-Web-Trainer, [z777za](https://github.com/z777za/GTA6-PPSA01547-01.003.001-SHN) | `blobs/` |
| Remote Play vibration fix | brianbri6, VibePorter | `src/PPSA38500.xml` |
| How cars make way (notes only) | [PartnerDrive](https://github.com/kazby/PartnerDrive) by kazby | `payload/give_way.h` |

Grand Theft Auto VI, its code and its data belong to Rockstar Games and Take-Two Interactive. Nothing here is from or approved by them, or by Sony.
