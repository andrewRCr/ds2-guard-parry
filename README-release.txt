{name} {version} for Dark Souls II: Scholar of the First Sin

The first frames of raising your guard are a parry window: block an attack you could parry just as your guard comes
up and you parry it instead, as in the Guard Parry versions for Dark Souls III, Dark Souls Remastered and Elden Ring.
An attack you can't parry is still blocked once your guard is up. Letting go of block early still gives the full
window; attacking, rolling or a guard break ends it.

Guard recovery: once you raise your guard, it stays up for 0.533 seconds (16 frames) even if you let go, so tapping
block can no longer fish for parries. Attacking, rolling or anything else but moving still takes over at once, as
with the button held. Works on controller and keyboard, with any key binding, and with a shield in either hand or
held in both hands.

Plus and Minus (mode in the settings file, off by default), as in Guard Parry Plus and Minus for Dark Souls III and
Dark Souls Remastered: with mode=plus, a hit you block in the parry window costs no stamina, none of its physical
damage and a quarter of its elemental damage. mode=minus gives the same blocks, but the window doesn't parry.

A single DLL: it replaces no game files. For offline play only.

REQUIREMENTS
- Dark Souls II: Scholar of the First Sin, the current Steam version. On any other version it changes nothing and says
  so in its log.
- Mod Engine (katalash) 0.1.16, which loads the DLL.
- Offline play. blockNetworkAccess=1 in modengine.ini keeps the game offline (INSTALL, step 3); leave it on.

INSTALL
1. Install Mod Engine: put its dinput8.dll and modengine.ini in the game's Game folder, beside DarkSoulsII.exe.
2. Put the {folder} folder in the same Game folder.
3. In modengine.ini, set this line:
     chainDInput8DLLPath="\{folder}\{folder}.dll"
   Guard Parry doesn't use Mod Engine's mod folder, so leave useModOverrideDirectory and modOverrideDirectory as they
   are: other mods may need them. Then add these two lines at the end of the file, which Mod Engine's own copy doesn't
   have (if the file already has an [online] section, set blockNetworkAccess=1 there instead):
     [online]
     blockNetworkAccess=1
4. Start the game. {folder}\{folder}.log should end with "parry window on; guard recovery on".
On Linux or Steam Deck (Proton), also set the game's launch options to: WINEDLLOVERRIDES="dinput8=n,b" %command%

UNINSTALL
Delete the {folder} folder and the chainDInput8DLLPath line, or remove Mod Engine's dinput8.dll to turn all mods off.

SETTINGS ({folder}.ini, beside the DLL; read when the game starts)
- parry_window=standard or extended: the window lengths below.
- lock=0 turns guard recovery off.
- mode=plus or minus: Plus or Minus (PLUS AND MINUS, below). standard, the default, is neither.
- log=2 also logs every parry window, guard recovery and hit in a window, for reporting problems; log=0 writes no
  log.

PARRY WINDOWS
In frames at 30 FPS from the first frame of the raise (6 frames = 0.2 seconds). With parry_window=standard, the
default:
- Small shields and the Sanctum Shield: 6. Medium shields: 4. Greatshields: none (guard recovery still applies).
- Daggers, straight swords, curved swords, katanas, thrusting swords: 6.
- Fists, claws, whips, axes, hammers, chimes, torches, pyromancy flames: 6.
- Spears, halberds, lances, scythes, twinblades, staffs: 5.
- Greatswords, curved greatswords, ultra greatswords, greataxes, great hammers: 4.
- Bows, greatbows and crossbows don't raise a guard: no window.
With parry_window=extended: 7 frames (0.233 seconds) for every shield and weapon that raises a guard, greatshields
included.

Windows vary by weapon class. A few weapons guard with another class's moveset; they get that class's window. By the
game's data, these are:
- 6: Bandit Greataxe, Lion Greataxe, Gyrm Greataxe, Black Dragon Greataxe, Crescent Axe and Silverblack Sickle guard
  like axes and hammers; Loyce Greatsword and Charred Loyce Greatsword guard like swords.
- 5: Drakekeeper's Warpick, Archdrake Mace and Bewitched Alonne Sword guard like spears and halberds.
- 4: Gyrm Axe and Butcher's Knife guard like greataxes and great hammers.

PLUS AND MINUS
With mode=plus, the parry window also guards. An attack in it that isn't parried, and that your guard would block, is
blocked from the raise's first frame (the game's own guard takes hits from 4 or 5 frames into the raise). A hit blocked
in the window takes no stamina, none of its physical damage and a quarter of its elemental damage, so it can't break
your guard. With mode=minus, the window does the same but doesn't parry. The effects last as long as the window, so
they follow parry_window, and a raise with no window (a greatshield with parry_window=standard) gets none. Unlike the
Dark Souls III and Remastered versions, no status icon shows for the window.

COMPATIBILITY AND KNOWN ISSUES
- Guard Parry replaces no game files, so animation, regulation, param and visual mods don't conflict with it. A mod
  that adds a new guard-raise animation gets no parry window on it (guard recovery still applies).
- Mod Engine chains one DLL. If chainDInput8DLLPath already names another mod's DLL, only one of the two can load. A
  mod that ships its own Mod Engine needs the chainDInput8DLLPath line in that copy's modengine.ini.
- A dxgi.dll renderer loads separately and doesn't conflict.
- If another DLL mod has already hooked the same part of the game, Guard Parry stays off and says so in its log.
- With blockNetworkAccess=1, the game crashes as it quits to the desktop (on Windows, an error box). That is Mod
  Engine's network block, with or without Guard Parry.

TESTED
1.1 with the Steam version on Windows and on SteamOS (Proton), with Mod Engine 0.1.16.

CREDITS AND LICENSE
Loaded by katalash's Mod Engine. SilkySouls2 (borgCode, MIT license) gave the starting points for finding the game's
parry and guard code; none of its code is included. Guard Parry is under the MIT license (LICENSE.txt); the runtime
code its compiler links in comes with its own notices (THIRD-PARTY.md).
Source code: https://github.com/andrewRCr/ds2-guard-parry
