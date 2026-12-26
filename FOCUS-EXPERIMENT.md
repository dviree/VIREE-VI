# Focus experiment for 003

Normal builds are unchanged. The experimental build adds one pass after the
existing story skill and statistic calls through max_focus_save. Pouya's
GTAVI_CustomPatch 2.0.0 stat setter uses 75 for two objects per character.
The older VIREE VI feature removed in v2.0.10 used the same logic and was
reported ineffective alone. The code here uses the existing game-thread call
site. It leaves the old cave at 0x08ecb200 alone.

GronedWaffel/Caminos-GTA-6-Mod-Menu resident/ingame_menu.c action_max_stats
uses base rank 100 on the active player. This experiment takes slots 3, 27,
28 and 33 from its Focus group. Slot semantics remain unverified on 003.
It leaves out shooting (35), other skills, XP threshold and cooldown edits.
It does not refill the meter. The existing capacity fallback remains at 26.
Regeneration behaviour can change with rank. The rank pass only affects
the active player at dispatch. Changing character alone does not retrigger it.

Run sh tests/focus_extra.sh on Linux x86-64. With the PS5 payload SDK set,
run the following from the root using local absolute paths.

    make -C payload focus-matched OLD=/path/to/002.bin NEW=/path/to/003.bin

OLD may be the code dump or original readable executable. NEW must be a
readable executable supported by tools/match_builds.py. The build compares
function neighborhoods, control locations and character table references.
The payload checks the matched entry bytes again before installing the
meter hooks. These checks cannot establish meaning or compatibility by
themselves. Review the mappings for each build. No 003 console validation yet.

Use an independent save backup for testing. The existing backup covers the
story skill only. It cannot restore native attributes or stat objects.
Check both characters, meter depletion, regeneration, switching and reload.
