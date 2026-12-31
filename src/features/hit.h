// SPDX-License-Identifier: MIT

// hit.h: a hit on the local player that the window's parry turned away: what the game gives it without the window
//
// while the parry counter is up, the game's hit check (FUN_140138510) tries only the parry, and a hit the parry
// doesn't take (an attack that can't be parried, one from outside the parry's angle, or with something held that
// can't parry) is a full hit, even once the guard is up, 4 or 5 frames into a raise by what is held. without the
// counter it would try the guard: a forced-guard flag set by animation events, then the guard counter and the guard
// check. so a full hit that met the parry only because of Guard Parry's window is given that answer instead: blocked
// if the guard takes it, else a hit, as before the guard is up. any read that fails leaves the hit as the game found
// it.
//
// with mode=plus and minus the window is a guard of its own as well: a full hit in it that the guard check takes is
// blocked before the game's guard is up too (with minus, which raises no parry counter, any full hit in the window).
// what a blocked hit then takes off the player is effects.h's.

#pragma once

#include "core/game.h"
#include "arc-modkit/log.h"
#include "arc-modkit/mem.h"
#include "core/rules.h"

#include <stdint.h>

namespace gp {

/// a hit on the local player that the game's hit check found, and what it saw then
struct Hit {
    uint32_t result;   ///< the game's result (game::RESULT_HIT, RESULT_BLOCKED, 5 for a parry, and others)
    bool ours;         ///< the parry counter is up only because of Guard Parry's window (with minus: is down)
    bool forced;       ///< the guard's forced flag is set and the hit is one it blocks
    bool guard_up;     ///< the game's guard counter is up
    uint64_t into;     ///< how long the window has been open, for the log
    Mode mode;         ///< the window's mode
};

/// what a hit inside the window comes to: a full hit that met the parry only because of the window gets what the game
/// gives it with the parry counter down; with plus and minus, the window guards as if the game's guard were up
/// @param guard_takes the game's guard check for this hit, called only when not forced, and with mode=standard only once
///                    the guard is up
/// @return the result to give the hit
template <class GuardTakes>
inline uint32_t window_hit(const Hit &h, GuardTakes guard_takes) {
    if (h.result != game::RESULT_HIT || !h.ours) return h.result;
    unsigned long long ms = h.into / 1000;
    if (h.forced || ((h.guard_up || h.mode != Mode::standard) && guard_takes())) {
        modkit::log::line(2, "  hit at %llu ms not parried: blocked by the %s", ms,
                          h.forced || h.guard_up ? "guard" : "window, before the guard is up");
        return game::RESULT_BLOCKED;
    }
    modkit::log::line(2, "  hit at %llu ms not parried: %s", ms,
                      h.guard_up ? "the guard doesn't take it" : "the guard isn't up yet");
    return game::RESULT_HIT;
}

/// the local player's open window, as the hit check needs it
struct Window {
    uint64_t chr;    ///< the character whose window it is
    uint64_t state;  ///< the state object whose parry counter it raised
    bool open;       ///< it is open
    uint64_t start;  ///< when it opened
    Mode mode;       ///< the mode it opened in: with minus it raised no parry counter
};

/// the game's guard check (FUN_140139eb0): (damage controller, attack, the hit's source, a 16-byte-aligned copy of the
/// hit's 16 bytes at HIT_DIR)
using GuardCheck = bool (*)(void *self, uint64_t attack, uint64_t source, const void *dir);

/// after the game's hit check, with its arguments: a full hit on the window's character, with the parry counter up
/// only for the window, gets window_hit's result
/// @param self the damage controller
/// @param result the hit check's result; only its first word is changed
/// @param rec the attack record (the hit check's fifth argument)
/// @param hit the hit (its sixth)
/// @param w the window
/// @param now the time now, for the log
/// @param guard the game's guard check
inline void fix_hit(void *self, uint32_t *result, const void *rec, const void *hit, const Window &w, uint64_t now,
                    GuardCheck guard) {
    if (*result != game::RESULT_HIT || !w.open || !w.chr) return;
    const uint8_t *r = (const uint8_t *)rec, *h = (const uint8_t *)hit;
    uint64_t chr = 0, state = 0, guard_obj = 0, attack = 0, source = 0;
    uint32_t parry = 0, up = 0, flags = 0;
    uint8_t unforced = 0;
    alignas(16) uint8_t dir[16];
    // the character and state object the window raised the counter on, and everything the game's guard path reads
    if (!modkit::read((const uint8_t *)self + game::DMG_CHR, &chr) || chr != w.chr ||
        !modkit::read((const void *)(chr + game::CHR_STATE), &state) || state != w.state ||
        !modkit::read((const void *)(state + game::STATE_PARRY), &parry) ||
        !modkit::read((const void *)(state + game::STATE_GUARD), &up) ||
        !modkit::read((const void *)(chr + game::CHR_GUARD), &guard_obj) || !guard_obj ||
        !modkit::read((const void *)(guard_obj + game::GUARD_FLAGS), &flags) ||
        !modkit::read(h + game::HIT_UNFORCED, &unforced) || !modkit::read(r + game::REC_ATTACK, &attack) ||
        !modkit::read(h + game::HIT_SOURCE, &source) || !modkit::read(h + game::HIT_DIR, dir, sizeof dir))
        return;
    Hit x;
    x.result = *result;
    // above 1 (or above 0 with minus), the game is parrying too, and its parry keeps its own rules
    x.ours = parry == (w.mode == Mode::minus ? 0u : 1u);
    x.forced = (flags & game::GUARD_FORCED) && !unforced;
    x.guard_up = up != 0;
    x.into = now - w.start;
    x.mode = w.mode;
    // the forced flag blocks without the attack; the guard check reads it, so it is asked only about a real one
    *result = window_hit(x, [&] { return attack && guard(self, attack, source, dir); });
}

}  // namespace gp
