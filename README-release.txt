{name} {version} for Dark Souls II: Scholar of the First Sin

Turns the first moments of raising your guard into a parry.

- Parry window. Raise your guard just before an attack lands and you parry it. An attack that can't be parried is
  still blocked once your guard is up. Letting go of block early keeps the full window; attacking, rolling or a guard
  break ends it.
- Guard recovery. Once raised, your guard stays up for about half a second even if you let go, so tapping block
  can't fish for parries. Attacking, rolling or anything else but moving still takes over at once.
- Plus and Minus, off by default. With Plus, a hit you block in the parry window also costs no stamina, none of its
  physical damage and only a quarter of its elemental damage. Minus gives the same blocks without the parry.

It works on controller and keyboard, with any key bindings, and with a shield in either hand or held in both. No game
files are replaced, and your save isn't touched. It's for offline play only.

INSTALL
You need the Steam version of Scholar of the First Sin (not the original Dark Souls II), on Windows, or on Linux or
Steam Deck through Proton. You also need one of these, to keep the game offline:

- Mod Engine 0.1.16 or 0.1.13, with its network block on. It cuts off the game's network.
- DS2 Clean Launch (https://github.com/andrewRCr/ds2-clean-launch), with its offline start left on. It has the game
  skip logging in to its server.

1. Extract the zip into the game's folder, so that its Game folder merges with the game's. In Steam, right-click the
   game and choose Manage, then Browse local files, to find it.
2. Set up one of the two:
   - Mod Engine. If you don't have it yet, put its dinput8.dll and modengine.ini in the Game folder. Then add these two
     lines at the end of modengine.ini. If it already has an [online] section, set blockNetworkAccess=1 there instead.

         [online]
         blockNetworkAccess=1

   - DS2 Clean Launch. Install it as its readme says. It comes with the same winmm.dll, and you only need one copy.
3. On Linux or Steam Deck, set the game's launch options to WINEDLLOVERRIDES="winmm=n,b" %command%. If you use Mod
   Engine, make that WINEDLLOVERRIDES="dinput8,winmm=n,b" %command%.

To check that it's working, start the game, then look in the Game folder for DS2_GuardParry.log. It should say
"parry window on; guard recovery on", then that Mod Engine's network block or DS2 Clean Launch's offline start is on.

Already have a winmm.dll, or an ASI loader? The included winmm.dll is Ultimate ASI Loader, which starts this mod. If
another mod already gave you that loader, you only need one copy: keep the newer one. No other Dark Souls II mod is
known to use that name for anything else.

UPDATING FROM 1.1 OR EARLIER
From 1.2, just extract the new zip over it, keeping your DS2_GuardParry.ini if you've changed it. From anything older,
Mod Engine no longer loads Guard Parry, and its files are now in the Game folder itself.

1. Extract the new zip as above. If you've changed your settings, move your DS2_GuardParry.ini from the old
   DS2_GuardParry folder to the Game folder, over the new one.
2. Delete the old DS2_GuardParry folder.
3. In modengine.ini, clear the line that named it, so that it reads chainDInput8DLLPath="".
4. On Linux or Steam Deck, update your launch options.

If the old version is left in place, it runs instead of the new one, and the new one's log says what to delete.

PLAYING OFFLINE
This mod changes how combat works, and going online with it can get your account penalized. Keep Mod Engine's network
block or DS2 Clean Launch's offline start on, or both.

Either is enough. Mod Engine's block is the stricter of the two: it cuts off the game's network altogether, where Clean
Launch leaves it on but has the game skip its login. If neither is on, DS2_GuardParry.log says so, but Guard Parry
still runs.

It hasn't been tested with Seamless Co-op.

SETTINGS
Change them in DS2_GuardParry.ini, then restart the game.

- parry_window=standard: how long the parry window is. standard goes by shield or weapon class, below. extended is 7
  frames for all of them, greatshields included.
- lock=1: guard recovery. Your guard stays up for 16 frames after you raise it. 0 turns it off.
- mode=standard: plus or minus for Plus or Minus, below. standard is neither.
- log=1: what goes in DS2_GuardParry.log. 0 is nothing, 1 is start-up and problems, 2 is every parry window as well.

PARRY WINDOWS
With parry_window=standard, in frames at 30 fps (6 frames are 0.2 seconds), from the moment your guard starts to
rise:

- Small shields and the Sanctum Shield: 6. Medium shields: 4. Greatshields: none.
- Daggers, straight swords, curved swords, katanas, thrusting swords: 6.
- Fists, claws, whips, axes, hammers, chimes, torches, pyromancy flames: 6.
- Spears, halberds, lances, scythes, twinblades, staffs: 5.
- Greatswords, curved greatswords, ultra greatswords, greataxes, great hammers: 4.
- Bows, greatbows and crossbows don't raise a guard, so they have no window.

A few weapons guard with another class's moveset, and get that class's window:

- 6: Bandit Greataxe, Lion Greataxe, Gyrm Greataxe, Black Dragon Greataxe, Crescent Axe, Silverblack Sickle, Loyce
  Greatsword and Charred Loyce Greatsword.
- 5: Drakekeeper's Warpick, Archdrake Mace and Bewitched Alonne Sword.
- 4: Gyrm Axe and Butcher's Knife.

PLUS AND MINUS
With either, a hit in the parry window that your guard can block is blocked right away, where the game's own guard takes
4 or 5 frames to come up. It can't break your guard. The effects last as long as the window, so a greatshield only gets
them with parry_window=extended. No status icon shows for them, unlike in the Dark Souls III and Remastered versions.

COMPATIBILITY
- It replaces no game files, so it doesn't conflict with mods that do. If one adds a new guard-raise animation, that
  raise gets guard recovery but no parry window.
- It works alongside DS2 Clean Launch, a mod in Mod Engine's chainDInput8DLLPath line and dxgi.dll renderers.
- If another mod has already changed the same part of the game, Guard Parry stays off and its log says so.
- With its network block on, Mod Engine makes the game crash as it quits to the desktop. That happens with or without
  Guard Parry, and DS2 Clean Launch fixes it.

UNINSTALL
Delete the DS2_GuardParry files from the Game folder. If no other mod needs them, remove winmm.dll and its launch
option too.

TESTED
1.2.1 was tested on Windows and SteamOS with the Steam version of the game and Mod Engine 0.1.16's network block on, both
alongside DS2 Clean Launch and with no other mods.

CREDITS AND LICENSE
Loaded by Ultimate ASI Loader (ThirteenAG, MIT), included as winmm.dll. SilkySouls2 (borgCode, MIT) gave the starting
points for finding the game's parry and guard code; none of its code is included. {name} is under the MIT license
(DS2_GuardParry_LICENSE.txt); the loader's license and the notices for the runtime code its compiler links in are in
DS2_GuardParry_THIRD-PARTY.md.
Source code: https://github.com/andrewRCr/ds2-guard-parry
