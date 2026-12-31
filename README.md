# DS2 SotFS: Guard Parry

Guard Parry for Dark Souls II: Scholar of the First Sin, as in my Guard Parry for DS3, DSR and Elden Ring: a DLL loaded
by Mod Engine that replaces no game files. For offline play.

- **Parry window.** The first frames of raising your guard are a parry window: block an attack you could parry just as
  your guard comes up and you parry it instead. An attack you can't parry is still blocked once your guard is up.
  Letting go of block early still gives the full window; attacking, rolling or a guard break ends it.
- **Guard recovery.** Once you raise your guard, it stays up for 0.533 seconds even if you let go, so tapping block can
  no longer fish for parries; attacking, rolling or anything else but moving still takes over at once. It works on
  controller and keyboard, with any key binding, and with a shield in either hand or held in both hands.
- **Plus and Minus** (`mode`, off by default), as in Guard Parry Plus and Minus for DS3 and DSR. With `mode=plus`, a
  hit you block in the parry window costs no stamina, none of its physical damage and a quarter of its elemental
  damage. `mode=minus` gives the same blocks, but the window doesn't parry. Either way, a hit in the window that your
  guard would block is blocked from the raise's first frame, before the game's own guard is up.

## Requirements

- Dark Souls II: Scholar of the First Sin, the current Steam version (exe timestamp `0x6322ef1d`). On any other
  version the DLL changes nothing and says so in its log.
- Windows, or Linux and Steam Deck under Proton.
- Mod Engine 1 (katalash, 0.1.16), which loads the DLL, with `blockNetworkAccess=1` to keep the game offline.

## Install and remove

From the release zip, `DS2_GuardParry_1.1.zip`:

1. Install Mod Engine: put its `dinput8.dll` and `modengine.ini` in the game's `Game` folder, beside
   `DarkSoulsII.exe`.
2. Put the `DS2_GuardParry` folder in the same `Game` folder.
3. In `modengine.ini`, set `chainDInput8DLLPath="\DS2_GuardParry\DS2_GuardParry.dll"`. Leave
   `useModOverrideDirectory` and `modOverrideDirectory` as they are: other mods may need them. Then add these two lines
   at the end of the file, which Mod Engine's own copy doesn't have (if the file already has an `[online]` section, set
   `blockNetworkAccess=1` there instead):

       [online]
       blockNetworkAccess=1

4. Start the game. `DS2_GuardParry\DS2_GuardParry.log` should end with "parry window on; guard recovery on".

Under Proton, also set the game's launch options to `WINEDLLOVERRIDES="dinput8=n,b" %command%`.

To remove it, delete the `DS2_GuardParry` folder and the `chainDInput8DLLPath` line, or remove Mod Engine's
`dinput8.dll` to turn all mods off.

## Settings

`DS2_GuardParry.ini`, beside the DLL, read when the game starts; a missing line uses its default:

| Setting | Default | |
| --- | --- | --- |
| `parry_window` | standard | `standard`: by shield or weapon class, below; `extended`: 7 frames (0.233 s) for every raise, greatshields included |
| `lock` | 1 | 1 = guard recovery: your guard stays up for 533 ms (16 frames at 30 fps) after you raise it; 0 = the game's own behavior |
| `mode` | standard | `standard`: the parry window only; `plus`: a hit blocked in the window also takes no stamina, none of its physical damage and a quarter of each element's, and the window blocks from the raise's first frame, where the game's own guard takes hits from 4 or 5 frames in; `minus`: the same, but the window doesn't parry. The effects last as long as the window, so a raise with no window (a greatshield with `parry_window=standard`) gets none |
| `log` | 1 | `DS2_GuardParry.log` beside the DLL, rewritten at each launch: 0 = none; 1 = start-up and problems; 2 = also every parry window, guard recovery and hit in a window that isn't parried |

Standard windows, in frames at 30 fps from the first frame of the raise (6 frames = 0.2 s):

- Small shields and the Sanctum Shield: 6. Medium shields: 4. Greatshields: none.
- Daggers, straight swords, curved swords, katanas, thrusting swords: 6.
- Fists, claws, whips, axes, hammers, chimes, torches, pyromancy flames: 6.
- Spears, halberds, lances, scythes, twinblades, staffs: 5.
- Greatswords, curved greatswords, ultra greatswords, greataxes, great hammers: 4.
- Bows, greatbows and crossbows don't raise a guard: no window.

A few weapons guard with another class's moveset and get that class's window; `README-release.txt` lists them.

## Compatibility and known issues

- It replaces no game files, so animation, regulation, param and visual mods don't conflict with it. A mod that adds a
  new guard-raise animation gets no parry window on it (guard recovery still applies).
- Mod Engine chains one DLL: if `chainDInput8DLLPath` already names another mod's DLL, only one of the two can load.
- A `dxgi.dll` renderer loads separately and doesn't conflict.
- If another DLL mod has already hooked the same part of the game, Guard Parry stays off and says so in its log.
- With `blockNetworkAccess=1`, the game crashes as it quits to the desktop (on Windows, an error box). That is Mod
  Engine's network block, with or without Guard Parry.

## Tested

1.1 was tested with the Steam version on Windows and on SteamOS (Proton), with Mod Engine 0.1.16.

## Build

With llvm-mingw 20261117 (UCRT, `x86_64-w64-mingw32-clang++`), and Wine on Linux:

    python3 tests/run.py <x86_64-w64-mingw32-clang++> [--wine <wine>] [--exe <DarkSoulsII.exe>]
    python3 release.py <x86_64-w64-mingw32-clang++> <out dir>

The first builds `DS2_GuardParry.dll` into `build/` and runs the tests; `--exe` adds the check against the game's own
exe. The second builds the release zip, `DS2_GuardParry_1.1.zip`, and checks the DLL against the build tested in
game (1.1: sha256 `fe366976edfe2171…`) and the notices in `THIRD-PARTY.md` against the toolchain's own files.

CI (`.github/workflows/ci.yml`) does both at every push: the tests on Windows, without `--exe`, and the release build
on Linux with the same llvm-mingw, which fails unless the DLL matches.

## License

MIT (`LICENSE`); `src/arc-modkit/` carries its own MIT `LICENSE`. Credits, and the notices for the runtime code the
compiler links into the DLL, are in `THIRD-PARTY.md`; the release ships it.
