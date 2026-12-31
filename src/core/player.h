// SPDX-License-Identifier: MIT

// player.h: what Guard Parry keeps about the local player from frame to frame, and what it is given each frame
//
// the hooks (install.cpp) read the game and call the rules once per input mapping (guard_recovery.h) and once per
// update of the local player (guard_raise.h). the rules touch the game only through the ParryCounter they are given, so
// a test can call them with made-up frames. times are in microseconds of real time; windows are given in 30 fps frames,
// the rate the game's animations are authored at, while the game itself updates at 60 fps, or slower when it struggles.

#pragma once

#include <stdint.h>

#include "core/game_state.h"

namespace gp {

/// the local player's input, window and lock, kept from frame to frame on the game's thread
struct Player {
    // collected by guard_recovery::map, taken by the next update
    uint32_t held;           ///< mapped actions held at the last mapping, before guard recovery forces guard
    uint32_t other;          ///< actions other than ACT_GUARD pressed since the last update
    uint32_t other_right;    ///< actions other than ACT_RIGHT pressed since the last update
    uint32_t guard_pressed;  ///< ACT_GUARD if guard was pressed since the last update
    uint64_t guard_let_go;   ///< when the player last let go of guard themselves, for the log
    // a rise without guard input, decided on the next update
    bool rise_pending;       ///< the stance rose last update without guard held or pressed
    uint64_t rise_at;        ///< when
    uint32_t rise_other;     ///< actions other than ACT_GUARD pressed by then
    uint32_t rise_other_right;  ///< actions other than ACT_RIGHT pressed by then
    uint32_t rise_held;      ///< actions held at the rise
    /// the action that raised the guard: ACT_GUARD, or ACT_RIGHT for a shield in the right hand or held in both hands
    uint32_t guard_act;
    // the window: one count of the game's parry counter, held by the ParryCounter (none with mode=minus)
    bool win_open;           ///< a window is open
    bool win_raised;         ///< it raised the parry counter
    uint64_t win_start;      ///< when it opened (the raise)
    uint64_t win_len;        ///< its length
    uint32_t win_track;      ///< the guard track at the last update, for the log
    // guard recovery
    bool lock_on;            ///< guard recovery is running
    bool forced;             ///< the last mapping forced the guard's action held
    uint32_t lock_act;       ///< the action guard recovery holds: the one that raised the guard
    uint32_t forced_act;     ///< the action the last mapping forced
    uint64_t lock_start;     ///< when it started (the raise)
    uint64_t lock_until;     ///< when it ends
};

/// what one update of the local player saw. read after the game's own update, apart from stance0.
struct Frame {
    uint64_t now;       ///< the time of this update
    uint32_t stance0;   ///< the guard stance before the game's update
    uint32_t stance1;   ///< and after it
    uint32_t guard_id;  ///< the guard animation
    uint32_t track;     ///< the guard track
};

/// one mapping's action words, as the game wrote them, or as Guard Parry hands them back
struct Mapped {
    uint32_t pressed;   ///< pressed this frame
    uint32_t held;      ///< held
    uint32_t released;  ///< released this frame
};

/// the game's parry counter for one update's character, which a window raises by one; a test stands in for it
struct ParryCounter {
    /// note the character as the window's
    /// @return false if it couldn't be read
    virtual bool mark() = 0;
    /// raise the counter by one, giving its value before and after
    /// @return false if it couldn't be read; nothing is written then
    virtual bool raise(uint32_t &before, uint32_t &after) = 0;
    /// lower it again, giving its value before and after, if the window's character still has the state it was raised
    /// on
    virtual void lower(uint32_t &before, uint32_t &after) = 0;

protected:
    ~ParryCounter() = default;
};

}  // namespace gp
