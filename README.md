# DS2 SotFS: Guard Parry

The first frames of raising a guard parry, as in my Guard Parry for DS3, DSR and Elden Ring, with Elden Ring's guard
recovery: a DLL for Dark Souls II: Scholar of the First Sin, loaded by Mod Engine, that replaces no game files. For
offline play.

Status (2026-12-01): 1.0 built; 1.0-rc9, the same code under its release-candidate name and with the setting then
called `windows`, was tested in game with every kind of raise. Not yet published.

## How it works

Mod Engine 1 (0.1.16) loads `DS2_GuardParry.dll` through its `chainDInput8DLLPath`. It changes the game only if the
exe is the Steam build with PE timestamp 0x6322ef1d and the code it hooks is that build's own; otherwise it logs why
and changes nothing.

- **The window.** On the frame the player's guard stance goes up (in `PlayerActionCtrl`'s update), the game has
  already picked the guard animation, and the character's guard ID names it: on 65 of 65 raises tested in game
  (2026-11-28) it was the raise animation that played. The DLL raises the game's own parry counter
  (`[chr+0xb8]+0x550`) on that frame and lowers it once the raise animation's frames (`parry_window`) have passed in
  real time, or earlier if another action is pressed or the guard is broken. The game's own parry code does the rest.
- **Guard recovery.** For 533 ms after a raise, the action that raised the guard reads as held: the guard action, or
  the right hand's action for a shield in the right hand or held in both hands. It is forced in the player's mapped
  actions just after the pad manipulator maps the frame's input through the key bindings, so it covers controller
  and keyboard and any binding. Another action pressed ends it in that same frame.
- **The game's own quirk.** If an attack is pressed with guard held and guard is let go during it, the game raises
  the guard stance for one frame as the attack ends. That rise gets neither a window nor guard recovery.

## Source and tests

The DLL is C++20, in `src/`:

- `guardparry.cpp`: the start-up (settings, log, build checks) and the two hooks;
- `rules.hpp`: when a window opens and closes and when guard recovery holds the guard, called by the hooks;
- `game.hpp`: the game build's addresses, the character fields read, and the code expected where it hooks;
- `modkit/`: a copy of modkit, the code DLL mods share (MIT, its own `LICENSE`), written by modkit's sync tool and
  never edited here.

Beside it, `DS2_GuardParry.ini` is the settings file the release ships.

    python3 tests/run.py <llvm-mingw 20261117 x86_64-w64-mingw32-clang++> [--wine <wine>] [--exe <DarkSoulsII.exe>]

builds `DS2_GuardParry.dll` into `build/` and runs the tests, one named case each: the rules with made-up frames;
the build checks against a made-up image of the game's memory, and against the game's own exe with `--exe`; and the
built DLL loaded in another program under Wine, where it must log its settings and change nothing, once with the
shipped `DS2_GuardParry.ini`. 1.0 passed all 54 cases on 2026-12-01 (DLL sha256 `78165041acf56197…`).

## Build

    python3 release.py <llvm-mingw 20261117 x86_64-w64-mingw32-clang++> <out dir>

builds the DLL with the tests' flags, checks it by checksum against the build tested in game, and writes
`DS2_GuardParry_1.0.zip` (the version set in `release.py`): the mod folder `DS2_GuardParry/` (the DLL and
`DS2_GuardParry.ini`), `DS2_GuardParry_README.txt` (from `README-release.txt`), `LICENSE.txt`, and
`THIRD-PARTY.md`, whose notices, for the runtime code the compiler links into the DLL, it checks against the
toolchain's own files. The archive is read back. Another compiler version gives another checksum, so it needs a test
in game before the pin in `release.py` changes.

## History

### 1.0 with a TAE (2026-11-27, not published)

The first 1.0 had two parts: the player TAE (`timeact/chr/c000100_pl.tae`), the game's own plus event 1220 (in a 1220
event group) over 0-1/3 s in each of the 11 raise animations, its parameters (0, window frames at 30 fps, 1,
0x47505259) marking it as Guard Parry's; and a DLL that, for marked events, raised the parry counter on the raise's
first frame and lowered it after the event's frame count. The game's own handler for 1220
(`ChrMorphemeTimeActTrackParryCtrl`) would raise it only for the last part of the event, sized by the right-hand
weapon. The DLL-only build (from 2026-11-28) takes the frames from the raise animation's ID instead, so it replaces no
game files and can't conflict with TAE mods.

### The 2024 attempt (read 2026-11-26)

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

## Tested (2026-11-26 to 11-27)

Tests 1-12 changed only game data (the TAE's windows, regulation rows, the animation network). They parried only
some of the time, because the game's handler opens the window late and sizes it by weapon. From test 13 a DLL: tests
13-17 built and measured its window (the counter up 199-201 ms for 6 frames). Tests 18-21 built guard recovery: an
XInput lock first, then the mapped guard action, working on keyboard and controller (tested in game 2026-11-27).
Release candidate 1, Standard (2026-11-27): all worked as expected.

## Tested in game, 2026-11-28

The first DLL-only build: on 65 of 65 raises, with shields of all three sizes and 14 weapon classes, the character's
guard ID at the raise named the raise animation that played. The caestus and whip raised with the sword raise
(29330010), not the family 20 raise that WeaponTypeParam gives fists, claws and whips; no weapon has been seen playing
a family 20 raise.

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
