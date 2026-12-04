# Changelog

## 1.1 (2026-12-04)

- Added: Plus and Minus, as the `mode` setting. With `mode=plus`, a hit you block in the parry window costs no
  stamina, none of its physical damage and a quarter of its elemental damage. `mode=minus` gives the same blocks, but
  the window doesn't parry. In both, a hit in the window that your guard would block is blocked from the raise's first
  frame, a few frames before the game's own guard comes up. The default, `standard`, is 1.0.1's behaviour.
- Fixed: on keyboard, pressing a movement key during a parry window ended the window and guard recovery, as attacking
  does. Moving no longer ends either. Controllers weren't affected.

## 1.0.1 (2026-12-02)

- Fixed: in the last frames of a parry window, an attack you couldn't parry went through your raised guard instead of
  being blocked. It's blocked again, as without the mod. This was most noticeable with a greatshield and
  `parry_window=extended`.

## 1.0 (2026-12-02)

- First release for Scholar of the First Sin: a parry window on the first frames of raising your guard, standard or
  extended (`parry_window`), and guard recovery (`lock`). A single DLL; no game files replaced.
