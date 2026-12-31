// SPDX-License-Identifier: MIT

// plus_minus.h: mode=plus and minus: what a hit blocked inside the window takes off the player
//
// the game works out each hit's damage into a record before taking it off the character: the HP damage by type
// (physical, four elements, and a fixed part it adds as it is), their total, and the stamina damage. for a hit the hit
// check called blocked while the window is open, the total is worked out again with none of the physical damage and a
// quarter of each element's, and the stamina damage is dropped: the effects of Guard Parry Plus and Minus in Dark Souls
// III and Remastered, kept up as long as the window. an attack whose HP damage is all the HP left (the game sets the
// total to it) keeps it. any read that fails leaves the record as the game made it.

#pragma once

#include <stdint.h>

#include "features/parry_window.h"

namespace gp::plus_minus {

/// after the game's damage record, with its arguments: a hit on the window's character that the hit check called
/// blocked, while a plus or minus window is open, takes none of the physical damage, a quarter of each element's and
/// no stamina damage
/// @param self the damage controller
/// @param res the damage record
/// @param ctx the hit's context (the record's third argument)
/// @param react the reaction, holding the hit check's result (its fifth)
/// @param w the window
/// @param now the time now, for the log
/// @return true if the record was changed
bool soften(void *self, uint8_t *res, const void *ctx, const void *react, const Window &w, uint64_t now);

}  // namespace gp::plus_minus
