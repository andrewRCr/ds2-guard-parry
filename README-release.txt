{name} {version} for Dark Souls II: Scholar of the First Sin

The first frames of raising your guard are a parry window: block an attack you could parry just as your guard comes
up and you parry it instead, as in the Guard Parry versions for Dark Souls III, Dark Souls Remastered and Elden Ring.
Letting go of block early still gives the full window; attacking, rolling or a guard break ends it.

Guard recovery, as in Elden Ring: once you raise your guard, it stays up for 0.533 seconds (16 frames) even if you
let go, so tapping block can no longer fish for parries. Attacking, rolling or anything else still takes over at
once, as with the button held. Works on controller and keyboard, with any key binding, and with a shield in either
hand or held in both hands.

A single DLL: it replaces no game files. For offline play only.

REQUIREMENTS
- Dark Souls II: Scholar of the First Sin (64-bit), the current Steam version. On any other version the DLL changes
  nothing and says so in its log.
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
- log=2 also logs every parry window and guard recovery, for reporting problems; log=0 writes no log.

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

COMPATIBILITY
- Guard Parry replaces no game files, so mods that change the player's animations (timeact/chr/c000100_pl.tae, such
  as Player Enhancements), regulation and param mods (enc_regulation.bnd.dcx), and texture or other visual mods don't
  conflict with it. Windows follow whichever of the game's 11 guard-raise animations plays; a mod that adds a new one
  gets no window on it (guard recovery still applies).
- Mod Engine chains one DLL. If chainDInput8DLLPath already names another mod's DLL, only one of the two can load. A
  mod that ships its own Mod Engine needs the chainDInput8DLLPath line in that copy's modengine.ini.
- With blockNetworkAccess=1, Mod Engine's network block makes the game crash as it quits to the desktop (on Windows,
  an error box), after it has saved. DS2 Clean Launch fixes this.
- A dxgi.dll renderer such as DS2LightingEngine loads separately and doesn't conflict.
- Before changing anything, Guard Parry checks that the game code it hooks is the game's own. If another DLL mod has
  hooked the same place first, it changes nothing and says so in its log.

TESTED
In game under Proton (Steam on Linux), with Mod Engine 0.1.16, DS2LightingEngine and Player Enhancements, with shields
of all three sizes (in the left hand, the right hand and both hands) and two-handed weapons of 14 classes. Also in
game on Windows, with Mod Engine 0.1.16 and DS2 Clean Launch.

CREDITS AND LICENSE
Loaded by katalash's Mod Engine. SilkySouls2 (borgCode, MIT license) gave the starting points for finding the game's
parry and guard code; none of its code is included. Guard Parry is under the MIT license (LICENSE.txt); the runtime
code its compiler links in comes with its own notices (THIRD-PARTY.md).
