// SPDX-License-Identifier: MIT

// install.h: Guard Parry's hooks in the game, which read what the rules need and write what they decide

#pragma once

#include "core/game.h"
#include "core/settings.h"

namespace gp {

/// put the hooks in place. one that can't be placed leaves the later ones out, and those placed before it do nothing
/// without them.
/// @param code the game's code, as found
/// @return nullptr once they are all in place, or what couldn't be hooked
const char *install(const game::Code &code, const Settings &settings);

}  // namespace gp
