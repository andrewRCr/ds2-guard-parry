// SPDX-License-Identifier: MIT

// offline.h: keeps the game offline
//
// Guard Parry changes gameplay, so it is for offline play, and it sees to that itself: while it is installed, the
// game's own connections and name lookups fail as they do with no network. Steam's and other mods' connections are
// theirs.

#pragma once

#include <stdint.h>

namespace gp {

/// refuse the game's own connections, and say in the log whether that worked. the first of each kind that the game
/// tries goes in the log too.
/// @param exe the game in memory
void keep_offline(uint8_t *exe);

}  // namespace gp
