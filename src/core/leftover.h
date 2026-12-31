// SPDX-License-Identifier: MIT

// leftover.h: noticing a second Guard Parry: an old one that Mod Engine still loads, or this one loaded twice
//
// up to 1.1, Mod Engine loaded Guard Parry through the chainDInput8DLLPath line of modengine.ini. someone who updates
// and keeps that line runs both versions. two can't share the game's hooks, so the one that is late has to stay out,
// and the player has to be told what to delete.

#pragma once

#include <windows.h>
#include <stddef.h>

namespace gp {

/// a Guard Parry other than this one
struct OtherCopy {
    enum Kind {
        none,     ///< there is none
        old,      ///< 1.1 or before, loaded into the game
        waiting,  ///< 1.1 or before, which modengine.ini names, not loaded so far
        same,     ///< this version or later, loaded into the game
    } kind = none;
    wchar_t path[1024] = {};  ///< its file
};

/// claim this process for this copy, for as long as it runs. versions before 1.2 don't take part.
/// @return false if another copy has claimed it
bool claim_process();

/// look for another copy
/// @param self this DLL
/// @param game_dir the game's folder, where Mod Engine keeps modengine.ini, ending in a backslash
OtherCopy find_other_copy(HMODULE self, const wchar_t *game_dir);

}  // namespace gp
