// SPDX-License-Identifier: MIT

// guard_raise.h: when the player raises their guard, which opens the parry window (features/parry_window.h) and starts
// guard recovery (features/guard_recovery.h), and what ends each

#pragma once

#include "core/player.h"
#include "core/settings.h"

namespace gp {

/// a new local character (after a load): its window and lock went with the old one, so they're forgotten, not closed,
/// its first mapping gets no release edge held back from the old one, and the input collected for the old one (whose
/// last mappings may be the only ones seen) doesn't count for the new one
void new_character(Player &p);

/// one update of the local player, after the game's own. a rise of the guard stance counts as a raise at once if the
/// player holds or pressed guard; otherwise only if the stance is still up on the next update, counted from the rise,
/// and then as raised with the right hand's action if that was held or pressed at the rise (a shield in the right
/// hand or held in both hands guards with it). the game raises the stance by itself for a single frame as an attack
/// ends, when the attack was pressed with guard held and guard was let go during it; that gets neither a window nor
/// guard recovery. the window closes after its length, when another action is pressed, or when the stance drops while
/// the guard's action is held or forced (a guard break, a stagger); letting go of it alone keeps the window open.
/// guard recovery ends after its time or when the stance drops.
/// @param c the game's parry counter, for this update's character
void update(Player &p, const Frame &f, const Settings &s, ParryCounter &c);

}  // namespace gp
