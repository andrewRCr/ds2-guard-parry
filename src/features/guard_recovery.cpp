// SPDX-License-Identifier: MIT

// guard_recovery.cpp: once the guard is raised, it stays up for a moment even if the player lets go of it (lock=1)

#include "features/guard_recovery.h"

#include "arc-modkit/log.h"

namespace gp::guard_recovery {
namespace {

constexpr uint64_t LOCK_US = 533000;    // 16 frames at 30 fps, as in every Guard Parry version
constexpr uint64_t RELOCK_US = 300000;  // a raise this soon after a lock started doesn't start it again

// the actions pressed in one mapping other than `act`, the action that holds the guard. others pressed in the same
// mapping as `act` count as part of its press (a binding that sets two bits). movement isn't another action: on
// keys, each step is a press, where a stick sets none.
uint32_t others(uint32_t pressed, uint32_t act) {
    pressed &= ~game::ACT_MOVE;
    return pressed & act ? 0 : pressed & ~act;
}

}  // namespace

bool start(Player &p, uint64_t at, uint32_t act, bool enabled) {
    if (!enabled || (p.lock_on && at - p.lock_start < RELOCK_US)) return false;
    p.lock_start = at;
    p.lock_until = at + LOCK_US;
    p.lock_on = true;
    p.lock_act = act;
    modkit::log::line(2, act == game::ACT_GUARD ? "lock start" : "lock start, holding the right-hand action");
    return true;
}

Mapped map(Player &p, Mapped in, uint64_t now, bool enabled) {
    using game::ACT_GUARD;
    using game::ACT_RIGHT;
    p.held = in.held, p.guard_pressed |= in.pressed & ACT_GUARD;
    p.other |= others(in.pressed, ACT_GUARD), p.other_right |= others(in.pressed, ACT_RIGHT);
    if (in.released & ACT_GUARD) p.guard_let_go = now;
    if (!enabled) return in;
    Mapped out = in;
    uint32_t act = p.lock_act, other = others(in.pressed, act);
    bool f = p.lock_on && now < p.lock_until;
    if (f && other) {
        p.lock_on = false, f = false;
        modkit::log::line(2, "lock let go at %llu ms (another action pressed: %x)", (now - p.lock_start) / 1000, other);
    }
    // an action forced until now and no longer (the lock ended, or a new one holds the other action) gets the release
    // edge the game missed, if the player isn't holding it
    if (p.forced && (!f || p.forced_act != act) && !(in.held & p.forced_act)) out.released |= p.forced_act;
    if (f) {
        out.held |= act;
        out.released &= ~act;
        if (p.forced && p.forced_act == act) out.pressed &= ~act;
    }
    p.forced = f, p.forced_act = act;
    return out;
}

void step(Player &p, const Frame &f) {
    if (!p.lock_on) return;
    if (f.now >= p.lock_until) {
        p.lock_on = false;
        modkit::log::line(2, "lock end at %llu ms", (f.now - p.lock_start) / 1000);
    } else if (f.stance0 && !f.stance1) {
        p.lock_on = false;
        modkit::log::line(2, "lock let go at %llu ms (another action took over)", (f.now - p.lock_start) / 1000);
    }
}

}  // namespace gp::guard_recovery
