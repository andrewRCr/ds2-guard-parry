# DS2 SotFS: Guard Parry

Goal: as in my Guard Parry for DS3, DSR and Elden Ring, the first frames of raising a guard parry.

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

## Test 1 (2026-11-26 8:17 pm)

The game's own TAE plus 1220 (0,0,1,0) from 0 s on all 11 raise animations, built with `tools/tae_addevent.py`
(windows: 0.1667 s on 25330010; 0.2 s on 20320010, 20330010, 29330010; 0.1333 s on 36330010, 45320010, 45340010,
46320010, 46340010; 0.3 s on 44320010, 44340010). Every event and group has the game's own layout. Question: does
coverage alone make it reliable, and which situations still miss?
