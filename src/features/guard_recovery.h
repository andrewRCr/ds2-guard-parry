// SPDX-License-Identifier: MIT

// guard_recovery.h: once the guard is raised, it stays up for a moment even if the player lets go of it (lock=1)
//
// for 533 ms after a raise, the action that raised the guard (the game's guard action, or the right hand's action for
// a shield in the right hand or held in both hands) reads as held, so letting go early doesn't lower the guard until
// then. it is forced in the player's mapped actions, after the key config (controller and keyboard alike, any
// binding), the moment the game maps the frame's input, so all the game's input handling that frame sees it.

#pragma once

#include <stdint.h>

#include "core/player.h"

namespace gp::guard_recovery {

/// start guard recovery at the raise's time, unless it's off or already started less than 300 ms before
/// @param act the action that raised the guard, which the lock holds
/// @return true if it started
bool start(Player &p, uint64_t at, uint32_t act, bool enabled);

/// one input mapping of the local player, called after the game maps the frame's input and before anything reads it.
/// notes what the player pressed and held. while guard recovery runs, the action that raised the guard (guard, or the
/// right hand's action for a shield in the right hand or held in both hands) reads as held, with no release edge and
/// no second press edge; when it ends with that action not held, the game gets the release edge it missed. another
/// action pressed ends it here, in the frame the game reads that press, so an attack out of a raise plays as with
/// guard let go (an attack from a held guard keeps the guard stance, and the lock would otherwise hold it through).
/// @param in the words the game wrote
/// @param now this mapping's time
/// @param enabled guard recovery is on
/// @return the words for the game to read
Mapped map(Player &p, Mapped in, uint64_t now, bool enabled);

/// guard recovery's part of one update of the local player: it ends after its time, or when the stance drops
void step(Player &p, const Frame &f);

}  // namespace gp::guard_recovery
