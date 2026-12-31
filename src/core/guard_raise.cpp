// SPDX-License-Identifier: MIT

// guard_raise.cpp: when the player raises their guard, what that starts, and what ends it

#include "core/guard_raise.h"

#include "arc-modkit/log.h"
#include "features/guard_recovery.h"
#include "features/parry_window.h"

namespace gp {
namespace {

// a raise at `at` with action `act`: a window unless one is open (an open one stays its raise's, so a press of the
// other hand's action still closes it), and guard recovery holding `act` unless another action was pressed with it
// or `act` was already let go (the game has seen that release, so holding it now would raise the guard again)
void raise(Player &p, uint64_t at, uint32_t act, uint32_t other, bool let_go, const Frame &f, const Settings &s,
           ParryCounter &c) {
    if (!p.win_open) {
        p.guard_act = act;
        parry_window::open(p, at, f, s, c);
    }
    if (let_go) modkit::log::line(2, "no lock: the right-hand action was let go before the raise was confirmed");
    else if (!other) guard_recovery::start(p, at, act, s.lock);
    else modkit::log::line(2, "no lock: another action pressed with the raise (%x)", other);
}

}  // namespace

void new_character(Player &p) {
    p.lock_on = false;
    p.forced = false;
    p.rise_pending = false;
    p.win_open = false;
    p.held = p.other = p.other_right = p.guard_pressed = 0;
}

void update(Player &p, const Frame &f, const Settings &s, ParryCounter &c) {
    using game::ACT_GUARD;
    using game::ACT_RIGHT;
    uint32_t other = p.other, other_right = p.other_right, guard_in = (p.held | p.guard_pressed) & ACT_GUARD;
    p.other = 0, p.other_right = 0, p.guard_pressed = 0;
    if (p.rise_pending) {
        p.rise_pending = false;
        if (f.stance1 && (p.rise_held | p.rise_other) & ACT_RIGHT) {
            // as a raise with guard held: another action pressed with it closes the window at once (below)
            modkit::log::line(2, "guard up with the right-hand action, and still up a frame later: counted from "
                                 "the rise");
            other_right |= p.rise_other_right;
            raise(p, p.rise_at, ACT_RIGHT, other_right, !(p.held & ACT_RIGHT), f, s, c);
        } else if (f.stance1) {
            modkit::log::line(2, "guard up without guard held, and still up a frame later: counted from the rise");
            raise(p, p.rise_at, ACT_GUARD, other | p.rise_other, false, f, s, c);
        } else {
            modkit::log::line(2, "guard up for one frame only without guard held (%u; let go %llu ms before): no "
                                 "window, no lock",
                              f.guard_id, p.guard_let_go ? (p.rise_at - p.guard_let_go) / 1000 : 0ull);
        }
    }
    if (!f.stance0 && f.stance1) {
        if (guard_in) {
            raise(p, f.now, ACT_GUARD, other, false, f, s, c);
        } else {
            p.rise_pending = true, p.rise_at = f.now, p.rise_held = p.held;
            p.rise_other = other, p.rise_other_right = other_right;
        }
    }
    // from here on, another action and the guard held are counted against the action that raised the guard
    if (p.guard_act == ACT_RIGHT) other = other_right;
    bool forced = p.lock_on && f.now < p.lock_until;
    bool held = (p.held & p.guard_act) || forced;
    parry_window::step(p, f, other, held, c);
    guard_recovery::step(p, f);
}

}  // namespace gp
