# DS2 SotFS: Guard Parry

Goal: as in my Guard Parry for DS3, DSR and Elden Ring, the first frames of raising a guard parry.

Status (2026-11-30): 1.0-rc9 tested in game with every kind of raise; publishing held for the release rework
(`RELEASE.md`, Held).

## The 2024 attempt (read 2026-11-26)

ModEngine 1 with an override folder holding the player TAE (`timeact/chr/c000100_pl.tae`, Player Enhancements'
version plus event 1220, parameters 0,0,1,0, from 0 s in five animations) and a re-saved morpheme network
(`morpheme4/chr/c0001.anibnd.dcx`, about 7% of `c0001.nmb` different throughout: "probably just tinkering"). It
"worked, but only some percentage of the time".

- **Event 1220** is the game's own event on its shield and weapon parry animations (the `…0290` ones, parameters all
  0, windows 0.17–0.67 s). DSAnimStudio's SotFS template doesn't name it.
- **Coverage:** the player has 11 guard-raise animations (`XX32/33/34 0010`, then hold `…0020` and lower `…0030`):
  20320010, 20330010, 25330010, 29330010, 36330010, 44320010, 44340010, 45320010, 45340010, 46320010, 46340010. The
  attempt had 5. Categories by their parry animations: 44 and 45 have shield parries, 46 none (likely greatshields).
- **File defects** written by the DSAnimStudio of the time: stray values (0x30001, 0x30002) in the field every one of
  the game's 5,493 events leaves at 0, and three event groups whose type block points at the start of the file.

## How 1.0 works

Two parts, loaded by Mod Engine 1 (0.1.16): the mod folder holds the player TAE and `guardparry.dll`, which
`modengine.ini` chains (`chainDInput8DLLPath`).

- **The TAE** (`timeact/chr/c000100_pl.tae`): the game's own, plus event 1220 (in a 1220 event group) over 0-1/3 s in
  each of the 11 raise animations, parameters (0, window frames at 30 fps, 1, 0x47505259). The last marks the event as
  Guard Parry's. Standard: families 20/29/44 6 frames, 25 5, 36 4, 45 4, 46 0; Extended: 7 everywhere. A weapon's
  family is WeaponTypeParam +0x0C (AABBCC, AA the family); family 21 (axes, hammers, chimes, torches) has no raise
  animation of its own (the Mace plays the family-29 raise). Thirteen weapons use another class's family (`release.py`'s table).
- **The DLL** (then `src/guardparry.c`, for the exe with PE timestamp 0x6322ef1d; anything else: no change):
  - *The window:* the game's handler for 1220 (`ChrMorphemeTimeActTrackParryCtrl`) would raise the parry counter
    (`[chr+0xb8]+0x550`) only for the last part of the event, sized by the right-hand weapon. For marked events the DLL
    raises it on the raise's first frame and lowers it after the event's frame count, one window per raise. The
    player's per-frame update closes a window that outlives its event (the raise clip hands off to the hold at about
    183 ms).
  - *Guard recovery:* for 533 ms after the player's guard stance rises, the guard action (mapped action bit 1) reads
    as held. It is forced right after the pad manipulator maps the frame's input, through the key bindings (its one
    call to the mapping function is redirected), so controller and keyboard alike, any binding. A raise during the
    lowering skips the raise animation: it gets the lock and a window of the last full raise's length.

## Source and tests

The DLL is C++20, in `src/`:

- `guardparry.cpp`: the start-up (settings, log, build checks) and the two hooks;
- `rules.hpp`: when a window opens and closes and when guard recovery holds the guard, called by the hooks;
- `game.hpp`: the game build's addresses, the character fields read, and the code expected where it hooks;
- `modkit/`: a copy of modkit, the code DLL mods share (MIT, its own `LICENSE`), written by modkit's sync tool and
  never edited here.

    python3 tests/run.py <llvm-mingw 20261117 x86_64-w64-mingw32-clang++> [--wine <wine>] [--exe <DarkSoulsII.exe>]

builds `DS2_GuardParry.dll` into `build/` and runs the tests, one named case each: the rules with made-up frames;
the build checks against a made-up image of the game's memory, and against the game's own exe with `--exe`; and the
built DLL loaded in another program under Wine, where it must log its settings and change nothing. 1.0-rc9, which
gives guard recovery to a shield raised with the right hand's action, passed all 53 cases on 2026-11-30 (DLL sha256
`5eb561316ca1a529…`).

## Build (1.0 with the TAE, as first built)

`release.py` still builds that version, from `src/guardparry.c` as it was then; it is to be reworked for the
DLL-only build.

    release.py <the game's c000100_pl.tae (UXM unpack)> <llvm-mingw 20261117 x86_64-w64-mingw32-clang> <out dir>

It checks the game's TAE by checksum, adds the events with `tools/tae_addevent.py`, sets their end time and
parameters, and checks both TAEs and the DLL against the tested builds. `RELEASE.md` has what to upload and the
checks.

## Tested (2026-11-26 to 11-27)

Tests 1-12 changed only game data (the TAE's windows, regulation rows, the animation network). They parried only
some of the time, because the game's handler opens the window late and sizes it by weapon. From test 13 a DLL: tests
13-17 built and measured its window (the counter up 199-201 ms for 6 frames). Tests 18-21 built guard recovery: an
XInput lock first, then the mapped guard action, working on keyboard and controller (tested in game 2026-11-27).
Release candidate 1, Standard (2026-11-27): all worked as expected.

## Tested in game, 2026-11-30

1.0-rc8, with a save holding the raises not tried before. Raises with the guard action behaved as in earlier
candidates: 4-frame windows closed at 127-136 ms and 6-frame ones at 199-200 ms, guard recovery ran its 533 ms, an
attack out of a raise ended it and the guard stayed down, and the game's own one-frame guard rise got nothing. Two
claws and the pyromancy flame guarded and parried with the sword raise (29330010, 6 frames), as the caestus and whip
did. A medium shield in the right hand raised with the right-hand shield raise (45340010, 4 frames). Those raises, and
those of a shield held in both hands, came with the right hand's action instead of the guard action: each got its
window, but no guard recovery. 1.0-rc9 adds it.

1.0-rc9, the same day: with a shield held in both hands and with one in the right hand, every raise got its 4-frame
window and guard recovery on the right hand's action. Quick taps kept the guard up for its 533 ms, and an attack out
of a raise ended recovery at once and dropped the guard.
