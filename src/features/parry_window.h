// SPDX-License-Identifier: MIT

// parry_window.h: the first frames of raising the guard parry, and a hit in them that isn't parried gets what the guard
// gives it
//
// on the frame the player's guard stance goes up, the game has already chosen the guard animation: its ID is the
// character's guard ID, and it names the raise animation that plays. the window is the game's own parry counter, raised
// on that frame for the raise animation's frames and lowered once they have passed in real time.
//
// while the parry counter is up, the game's hit check tries only the parry, and a hit the parry doesn't take (an attack
// that can't be parried, one from outside the parry's angle, or with something held that can't parry) is a full hit,
// even once the guard is up, 4 or 5 frames into a raise by what is held. without the counter it would try the guard: a
// forced-guard flag set by animation events, then the guard counter and the guard check. so a full hit that met the
// parry only because of the window is given that answer instead: blocked if the guard takes it, else a hit, as before
// the guard is up. any read that fails leaves the hit as the game found it.
//
// with mode=plus and minus the window is a guard of its own as well: a full hit in it that the guard check takes is
// blocked before the game's guard is up too (with minus, which raises no parry counter, any full hit in the window).
// what a blocked hit then takes off the player is plus_minus.h's.

#pragma once

#include <stdint.h>

#include "core/player.h"
#include "core/settings.h"

namespace gp {

/// the local player's open window, as the hit check needs it
struct Window {
    uint64_t chr;    ///< the character whose window it is
    uint64_t state;  ///< the state object whose parry counter it raised
    bool open;       ///< it is open
    uint64_t start;  ///< when it opened
    Mode mode;       ///< the mode it opened in: with minus it raised no parry counter
};

}  // namespace gp

namespace gp::parry_window {

/// open a window for a raise at `at`, if the guard animation is a raise with frames, by raising the parry counter
/// (with mode=minus, the window only marks its character for the hit check, and raises nothing)
void open(Player &p, uint64_t at, const Frame &f, const Settings &s, ParryCounter &c);

/// the window's part of one update of the local player: it closes after its length, when another action is pressed, or
/// when the stance drops while the guard's action is held
/// @param other the actions pressed since the last update other than the one that raised the guard
/// @param held the action that raised the guard is held, or forced by guard recovery
void step(Player &p, const Frame &f, uint32_t other, bool held, ParryCounter &c);

/// the game's guard check: (damage controller, attack, the hit's source, a 16-byte-aligned copy of the hit's 16 bytes
/// at HIT_DIR)
using GuardCheck = bool (*)(void *self, uint64_t attack, uint64_t source, const void *dir);

/// after the game's hit check, with its arguments: a full hit on the window's character, with the parry counter up
/// only for the window, gets what the guard gives it (window_hit)
/// @param self the damage controller
/// @param result the hit check's result; only its first word is changed
/// @param rec the attack record (the hit check's fifth argument)
/// @param hit the hit (its sixth)
/// @param w the window
/// @param now the time now, for the log
/// @param guard the game's guard check
void fix_hit(void *self, uint32_t *result, const void *rec, const void *hit, const Window &w, uint64_t now,
             GuardCheck guard);

}  // namespace gp::parry_window
