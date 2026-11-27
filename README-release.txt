{name} {version} for Dark Souls II: Scholar of the First Sin

The first frames of raising your guard are a parry window: block an attack you could parry just as your guard comes
up and you parry it instead, as in the Guard Parry versions for Dark Souls III, Dark Souls Remastered and Elden Ring.

{variant}: {windows}.

Guard recovery, as in Elden Ring: once you raise your guard, it stays up for 0.533 seconds (16 frames) even if you
let go, so tapping block can no longer fish for parries. Rolling, attacking or anything else still takes over at
once, as with the button held. Every raise counts, including raising it again while it is still lowering, which gets
a window of the same length. Works on controller and keyboard, with any key binding.

{window_table}
REQUIREMENTS
- Dark Souls II: Scholar of the First Sin (64-bit), the current Steam version. On any other version the DLL changes
  nothing and says so in guardparry.log.
- Mod Engine (katalash) 0.1.16, which loads the mod folder and the DLL.
- Offline play. Mod Engine's blockNetworkAccess=1 keeps the game offline; leave it on.

INSTALL
1. Install Mod Engine: put its dinput8.dll and modengine.ini in the game's Game folder, beside DarkSoulsII.exe.
2. Put the {folder} folder in the same Game folder.
3. In modengine.ini, set these lines:
     useModOverrideDirectory=1
     modOverrideDirectory="\{folder}"
     chainDInput8DLLPath="\{folder}\guardparry.dll"
     blockNetworkAccess=1
4. Start the game. {folder}\guardparry.log should end with "parry window on; guard recovery on".
On Linux or Steam Deck (Proton), also set the game's launch options to: WINEDLLOVERRIDES="dinput8=n,b" %command%

Both parts are needed: the TAE marks the guard-raise animations and guardparry.dll opens the window from their first
frame and runs guard recovery. With the TAE alone the game's own handling gives a short, unreliable window and no
guard recovery.

SETTINGS (guardparry.ini)
- lock=0 turns guard recovery off; lock_ms sets its length in milliseconds (533 by default).
- log=2 also logs every parry window and lock, for reporting problems; log=0 writes no log.

COMPATIBILITY
- Mods that replace timeact/chr/c000100_pl.tae (the player's animation events) conflict with this one. To merge, add
  to that mod's file, in each of the 11 guard-raise animations 20320010, 20330010, 25330010, 29330010, 36330010,
  44320010, 44340010, 45320010, 45340010, 46320010 and 46340010, one event of type 1220 (in an event group of type
  1220) from 0 to 0.3333333 s, with four s32 parameters: 0, the window in frames at 30 FPS, 1, 1196446297. The last
  value tells guardparry.dll the event is this mod's; frames as listed above.
- Mod Engine chains one DLL. If chainDInput8DLLPath already names another mod's DLL, only one of the two can load.

UNINSTALL
Delete the {folder} folder and the chainDInput8DLLPath line, or remove Mod Engine's dinput8.dll to turn all
mods off.

CREDITS
Loaded by katalash's Mod Engine. SilkySouls2 (borgCode, MIT license) gave the starting points for finding the game's
parry and guard code; none of its code is included. The TAE layout follows SoulsFormats (JKAnderson and contributors).
