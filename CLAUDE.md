# CLAUDE.md

VIREE VI (was GTAVI XML Patch): PS Patch System XML patches for GTA VI on PS5 (`PPSA38500`). Output: `src/PPSA38500.xml`.

## Working with the user
- The user writes Swedish, is terse and gets irritated when intent is misread. Answer in Swedish, short and concrete. Every text in the product (phone menu, web page, notifications) is in English.
- Do exactly what was asked. Do not add other VI-Patch patches on your own ("vi ska inte ha alla hans patches").
- NAS commands: print the result straight in the terminal, all at once, so that the user copies it in one go into the chat (2026-12-31). No txt file, unless it is longer than the window keeps (about 11 000 characters). Nothing is left behind on the NAS.
- Never claim something works on hardware unless the user confirmed it. Emulator tests are not hardware.

## Hard rules
- **Every patch uses `AppVer="mask"`.** Never write a game version (01.002.001 etc.) in the XML, release title or notes.
- Develop and push only on `claude/blissful-euler-cdn784`. No PR unless the user asks (they have asked before: "Gör det åt mig").
- Commit trailers: `Co-Authored-By` and `Claude-Session` lines from the session reminder. No model ids in commits, PRs or code.
- Releases: creating, editing, deleting releases and pushing tags is refused (HTTP 403) from this session. Use the workflow instead:
  `gh api repos/dviree/VIREE-VI/actions/workflows/build.yml/dispatches -X POST --input - <<<'{"ref":"main","inputs":{"version":"vX.Y.Z"}}'`
  The version **must start with `v`**. The workflow only exists on `main`, so merge the branch first.

## Build and test
- `src/PPSA38500.xml` is partly generated. Do not hand-edit generated caves: change `asm/*.s`, `blobs/*.json` or the table in `tools/build.py`, then run `python3 tools/build.py`.
- `python3 tools/build.py --check` fails when the XML is stale. CI runs it.
- Payload ELF (`payload/`): after any XML change run `python3 tools/gen_payload.py` (CI runs `--check`). The newer game update's table: edit `blobs/b3.json`, run `python3 tools/b3.py` (CI runs `--check`); the ELF picks the table by build at attach. The radio station's code in the game: edit `asm/station.c`, run `python3 tools/station.py` (CI runs `--check`). Max Focus' code in the game: edit `asm/focus.s`, run `python3 tools/focus.py` (CI runs `--check`; test `tests/emulate_focus.py`). Speedometer beside the minimap: `asm/speed.s`, run `python3 tools/speed.py` (CI runs `--check`; test `tests/emulate_speed.py`), logic `payload/speedo.h`. A save into a manual slot: `asm/saves.s`, run `python3 tools/saves.py` (CI runs `--check`; test `tests/emulate_saves.py`), logic `payload/saves.h`. FGNG without its logo: `tools/fgng_quiet.py` (test `tests/emulate_fgng.py`). Leonida's Coke Baggie and Manifesticks code: `blobs/leonida.json`, `asm/stick_*.s`, run `python3 tools/leonida.py` (CI runs `--check`; test `tests/emulate_leonida.py`). Vehicle Armour and Auto Drive: `asm/calls.s`, run `python3 tools/calls.py` (CI runs `--check`; test `tests/emulate_calls.py`), logic in `payload/calls.h`; driving helps (belt, steadying, power, indicators) `payload/helps.h`, braking for bends `payload/bends.h`, hotels and Skip Trip `payload/trip.h`. Driving type Leonida and Unlimited Nitrous `payload/leon.h`. Steering lock and slide grip `payload/handling.h`. Stick to ground `payload/own/stick.h`. Own driver: `asm/eyes.s`, run `python3 tools/eyes.py` (CI runs `--check`; test `tests/emulate_eyes.py`), way into the game `payload/eyes.h`, money `payload/money.h`, driver `payload/own/driver.cpp` (C++; test `tests/own_host.cpp`, parts 0-34; bends learned, crests, duels: `payload/own/racecraft.h`, test `tests/racecraft_host.cpp`; how the wheels turn: `payload/own/wheels.h`, test `tests/wheels_host.cpp`; courses learned: `payload/own/learned.h`, `learn.cpp`, the rivals' way `ghost.h`, test `tests/learned_host.cpp`; who drives a race: `RP` in `payload/calls.h`, `payload/racers.h`; racing lines: `python3 tools/race_lines.py <clone of formulagta>`; second argument = log). Jason's nitrous: `payload/own/nitro.cpp`, told from `payload/helps.h` hs_thread, setting `RA_CFG` in main.c (test `tests/nitro_host.cpp`). Menu in the game's phone: `asm/phone.s`, run `python3 tools/phone.py` (CI runs `--check`; test `tests/emulate_phone.py`), logic `payload/phone.h` (host test alone: `XP_PHONE=1 /tmp/xp_host`). Tests: `python3 tests/emulate_payload.py`, `python3 tests/emulate_station.py`, `gcc -w -Ipayload -Ipayload/core tests/payload_host.c -o /tmp/xp_host -lpthread && /tmp/xp_host`. All of them at once: `bash tests/all.sh` (CI runs this). Build: `make -C payload PS5_PAYLOAD_SDK=<sdk>`.
- `python3 tests/emulate.py src/PPSA38500.xml` (Unicorn + Capstone, `pip install unicorn capstone`). Must print `FAILS: 0`.
- A new patch needs: XML entry (copy the `<Metadata>` header from the source pack, set `AppVer="mask"` and `Title="VIREE VI"`), a row in `tools/build.py` if it is generated, README line, `.github/release-notes.md` row (keep that text short: only the latest news; the history goes in `CHANGELOG.md`), and ideally an emulator test.
- Licence: our own code is GPL-3.0-only (`LICENSE`). Anything taken from somebody else gets a row in `THIRD_PARTY_NOTICES.md` and, when it is MIT, its text in `LICENSES/`. Look the licence up in the source repo, never guess it.

## Address facts
- XML address = RVA + 0x400000. Free code-cave area: `0x093692DC`-`0x0936C000` (page padding after .text).
- Caves must not overlap each other. `tools/build.py` checks this. Compare against VI-Patch `src/caves.map` before choosing a spot.
- No absolute addresses inside caves: use rip-relative (`abs2rip` in build.py converts `mov r64, imm32` to `lea`).
- One `kernel_copyin` writes at most 4 KB (`core/ptwalk.c`, test `tests/ptwalk_host.c`): more can hang or panic the console.
- Every SDK `kernel_*` / `mdbg_*` call in the ELF stands between `kmem_lock()` and `kmem_unlock()` (`core/ptwalk.h`): they share one pipe, and two threads at once mix up addresses (v2.0.65). `rd`/`wr` do it already.
- The game's code memory on the console is execute-only: a cave must not read constants out of itself (crashed v2.0.25). Put them in immediates or data.
- Never keep state in 0x0e6e3000-0x0e6e4000 (RVA, newer game update): it is FGNG's block, only +0xf00..+0xf90 is left to patches (crashed v2.0.24).
- Source repos are cloned under `/home/user/ext3/` (ZiZc3 VI-Patch, Eizovoid, ViralDoom, deFIATer Miami pack in `miami/`). They may be gone in a new container.

## Memory files
Update `BACKLOG.md` and `SNAPSHOT.md` at the end of every task: move finished items out, add new bugs, keep the RESUME HERE block current.
