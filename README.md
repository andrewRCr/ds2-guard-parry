# DS2 SotFS: Guard Parry

Guard Parry for Dark Souls II: Scholar of the First Sin, as in my Guard Parry for DS3, DSR and Elden Ring: a DLL loaded
by Mod Engine that replaces no game files. For offline play.

- **Parry window.** The first frames of raising your guard are a parry window: block an attack you could parry just as
  your guard comes up and you parry it instead. Letting go of block early still gives the full window; attacking,
  rolling or a guard break ends it.
- **Guard recovery,** as in Elden Ring. Once you raise your guard, it stays up for 0.533 seconds even if you let go, so
  tapping block can no longer fish for parries; attacking, rolling or anything else still takes over at once. It works
  on controller and keyboard, with any key binding, and with a shield in either hand or held in both hands.

## Requirements

- Dark Souls II: Scholar of the First Sin (64-bit), the current Steam version (exe timestamp `0x6322ef1d`). On any
  other version the DLL changes nothing and says so in its log.
- Windows, or Linux and Steam Deck under Proton.
- Mod Engine 1 (katalash, 0.1.16), which loads the DLL, with `blockNetworkAccess=1` to keep the game offline.

## Install and remove

From the release zip, `DS2_GuardParry_1.0.zip`:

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
| `lock` | 1 | 1 = guard recovery: for 533 ms (16 frames at 30 fps) after a raise, the action that raised the guard reads as held; 0 = the game's own behaviour |
| `log` | 1 | `DS2_GuardParry.log` beside the DLL, rewritten at each launch: 0 = none; 1 = start-up and problems; 2 = also every parry window and guard recovery |

Standard windows, in frames at 30 fps from the first frame of the raise (6 frames = 0.2 s):

- Small shields and the Sanctum Shield: 6. Medium shields: 4. Greatshields: none.
- Daggers, straight swords, curved swords, katanas, thrusting swords: 6.
- Fists, claws, whips, axes, hammers, chimes, torches, pyromancy flames: 6.
- Spears, halberds, lances, scythes, twinblades, staffs: 5.
- Greatswords, curved greatswords, ultra greatswords, greataxes, great hammers: 4.
- Bows, greatbows and crossbows don't raise a guard: no window.

A few weapons guard with another class's moveset and get that class's window; `README-release.txt` lists them.

## Tested and known issues

1.0 was tested in game on the Steam version under Proton (SteamOS), with Mod Engine 0.1.16, DS2LightingEngine and Player
Enhancements' QoL animation and regulation files, and on Windows with Mod Engine 0.1.16 and DS2 Clean Launch. Its
release candidates, the same code under another version name, were tested with shields of all three sizes, in the left
hand, the right hand and both hands, and with two-handed weapons of 14 classes.

- With `blockNetworkAccess=1`, Mod Engine's network block makes the game crash as it quits to the desktop (on Windows,
  an error box), after it has saved. DS2 Clean Launch fixes this.
- Mod Engine chains one DLL: if `chainDInput8DLLPath` already names another mod's DLL, only one of the two can load.
- Parry windows follow whichever of the game's 11 guard-raise animations plays; a mod that adds a new one gets no
  window on it (guard recovery still applies).
- Before changing anything, the DLL checks that the game code it hooks is the game's own. If another DLL mod has
  hooked the same place first, it changes nothing and says so in its log.

## Build

With llvm-mingw 20261117 (UCRT, `x86_64-w64-mingw32-clang++`), and Wine on Linux:

    python3 tests/run.py <x86_64-w64-mingw32-clang++> [--wine <wine>] [--exe <DarkSoulsII.exe>]
    python3 release.py <x86_64-w64-mingw32-clang++> <out dir>

The first builds `DS2_GuardParry.dll` into `build/` and runs the tests; `--exe` adds the check against the game's own
exe. The second builds the release zip, `DS2_GuardParry_1.0.zip`, and checks the DLL against the build tested in game
(1.0: sha256 `78165041acf56197…`) and the notices in `THIRD-PARTY.md` against the toolchain's own files.

CI (`.github/workflows/ci.yml`) does both at every push: the tests on Windows, without `--exe`, and the release build
on Linux with the same llvm-mingw, which fails unless the DLL matches.

## License

MIT (`LICENSE`); `src/modkit/` carries its own MIT `LICENSE`. Credits, and the notices for the runtime code the
compiler links into the DLL, are in `THIRD-PARTY.md`; the release ships it.
