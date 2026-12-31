// SPDX-License-Identifier: MIT

// rules.h: when a parry window opens and closes, and when guard recovery holds the guard: Guard Parry's rules
//
// the hooks in guardparry.cpp read the game and call these once per input mapping (map_frame) and once per update of
// the local player (update). the rules touch the game only through the Counter the update is given, so a test can
// call them with made-up frames. times are in microseconds of real time; windows are given in 30 fps frames, the rate
// the game's animations are authored at, while the game itself updates at 60 fps, or slower when it struggles.

#pragma once

#include "core/game.h"
#include "arc-modkit/log.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace gp {

constexpr uint64_t LOCK_US = 533000;      ///< guard recovery: 16 frames at 30 fps, as in every Guard Parry version
constexpr uint64_t RELOCK_US = 300000;    ///< a raise this soon after a lock started doesn't start it again
constexpr uint64_t HALF_FRAME_US = 8000;  ///< about half a 60 fps frame: a window closes on the update nearest its end
constexpr int EXTENDED_FRAMES = 7;        ///< parry_window=extended: every raise

/// what the window does: parry (standard), parry and soften a block (plus), or only soften a block (minus)
enum class Mode : uint8_t { standard, plus, minus };

/// the settings the rules use (DS2_GuardParry.ini)
struct Settings {
    bool extended = false;      ///< parry_window=extended: 7 frames for every raise, else by the raise's family
    bool lock = true;           ///< lock=1: guard recovery on
    Mode mode = Mode::standard; ///< mode=standard, plus or minus
};

/// the 11 guard-raise animations (AABB0010: AA the family, BB 32/33/34) and their standard windows in 30 fps frames.
/// families: 20 fists, claws, whips by WeaponTypeParam, though the caestus, whips, claws and the pyromancy flame raise
/// with 29's; 25 spears, halberds, lances, scythes, twinblades, staffs; 29 swords, daggers, katanas, and the weapons
/// with no raise of their own (axes, hammers); 36 greatswords, greataxes, great hammers; 44/45/46 small shields,
/// medium shields, greatshields (BB 34: a shield in the right hand).
constexpr struct {
    uint32_t anim;         ///< the raise animation's ID
    uint8_t standard;      ///< its window with parry_window=standard, in frames
} RAISES[] = {
    {20320010, 6}, {20330010, 6}, {25330010, 5}, {29330010, 6}, {36330010, 4}, {44320010, 6},
    {44340010, 6}, {45320010, 4}, {45340010, 4}, {46320010, 0}, {46340010, 0},
};

/// the window for a raise with this guard animation, in 30 fps frames
/// @return the frames (0 for greatshields in standard), or -1 if the animation isn't one of the 11 raises
inline int raise_frames(uint32_t guard_id, bool extended) {
    for (const auto &r : RAISES)
        if (r.anim == guard_id) return extended ? EXTENDED_FRAMES : r.standard;
    return -1;
}

/// the local player's input, window and lock, kept from frame to frame on the game's thread
struct Player {
    // collected by map_frame, taken by update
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
    // the window: one count of the game's parry counter, held by the Counter (none with mode=minus)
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

/// a new local character (after a load): its window and lock went with the old one, so they're forgotten, not closed,
/// its first mapping gets no release edge held back from the old one, and the input collected for the old one (whose
/// last mappings may be the only ones seen) doesn't count for the new one
inline void new_character(Player &p) {
    p.lock_on = false;
    p.forced = false;
    p.rise_pending = false;
    p.win_open = false;
    p.held = p.other = p.other_right = p.guard_pressed = 0;
}

/// start guard recovery at the raise's time, unless it's off or the running lock started less than RELOCK_US before
/// @param act the action that raised the guard, which the lock holds
/// @return true if it started
inline bool lock_start(Player &p, uint64_t at, uint32_t act, bool enabled) {
    if (!enabled || (p.lock_on && at - p.lock_start < RELOCK_US)) return false;
    p.lock_start = at;
    p.lock_until = at + LOCK_US;
    p.lock_on = true;
    p.lock_act = act;
    modkit::log::line(2, act == game::ACT_GUARD ? "lock start" : "lock start, holding the right-hand action");
    return true;
}

/// the actions pressed in one mapping other than `act`, the action that holds the guard. others pressed in the same
/// mapping as `act` count as part of its press (a binding that sets two bits). movement isn't another action: on
/// keys, each step is a press, where a stick sets none.
inline uint32_t others(uint32_t pressed, uint32_t act) {
    pressed &= ~game::ACT_MOVE;
    return pressed & act ? 0 : pressed & ~act;
}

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
inline Mapped map_frame(Player &p, Mapped in, uint64_t now, bool enabled) {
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

/// open a window for a raise at `at`, if the guard animation is a raise with frames, by raising the parry counter
/// (with mode=minus, the window only marks its character for the hit check, and raises nothing)
template <class Counter>
inline void window_open(Player &p, uint64_t at, const Frame &f, const Settings &s, Counter &c) {
    int frames = raise_frames(f.guard_id, s.extended);
    if (frames < 0) {
        modkit::log::line(2, "guard raised with animation %u: not a guard raise, no window", f.guard_id);
        return;
    }
    if (!frames) {
        modkit::log::line(2, "guard raised with %u: no window (0 frames)", f.guard_id);
        return;
    }
    uint32_t before = 0, after = 0;
    bool raises = s.mode != Mode::minus;
    if (!c.mark() || (raises && !c.raise(before, after))) return;
    p.win_open = true, p.win_raised = raises, p.win_start = at, p.win_len = (uint64_t)frames * 1000000ull / 30;
    p.win_track = f.track;
    if (raises)
        modkit::log::line(2, "window open, %d frames (%u), parry counter %u>%u", frames, f.guard_id, before, after);
    else modkit::log::line(2, "window open, %d frames (%u), no parry (mode=minus)", frames, f.guard_id);
}

/// close the window, lowering the parry counter if the character's state is still the one it raised
/// @param why appended to the log line ("" when it ran its length)
template <class Counter>
inline void window_close(Player &p, uint64_t now, const char *why, Counter &c) {
    uint32_t before = 0, after = 0;
    p.win_open = false;
    if (!p.win_raised) {
        modkit::log::line(2, "window closed at %llu ms%s", (now - p.win_start) / 1000, why);
        return;
    }
    c.lower(before, after);
    modkit::log::line(2, "window closed at %llu ms%s, parry counter %u>%u", (now - p.win_start) / 1000, why, before,
                      after);
}

/// a raise at `at` with action `act`: a window unless one is open (an open one stays its raise's, so a press of the
/// other hand's action still closes it), and guard recovery holding `act` unless another action was pressed with it
/// or `act` was already let go (the game has seen that release, so holding it now would raise the guard again)
template <class Counter>
inline void raise(Player &p, uint64_t at, uint32_t act, uint32_t other, bool let_go, const Frame &f, const Settings &s,
                  Counter &c) {
    if (!p.win_open) {
        p.guard_act = act;
        window_open(p, at, f, s, c);
    }
    if (let_go) modkit::log::line(2, "no lock: the right-hand action was let go before the raise was confirmed");
    else if (!other) lock_start(p, at, act, s.lock);
    else modkit::log::line(2, "no lock: another action pressed with the raise (%x)", other);
}

/// one update of the local player, after the game's own. a rise of the guard stance counts as a raise at once if the
/// player holds or pressed guard; otherwise only if the stance is still up on the next update, counted from the rise,
/// and then as raised with the right hand's action if that was held or pressed at the rise (a shield in the right
/// hand or held in both hands guards with it). the game raises the stance by itself for a single frame as an attack
/// ends, when the attack was pressed with guard held and guard was let go during it; that gets neither a window nor
/// guard recovery. the window closes after its length, when another action is pressed, or when the stance drops while
/// the guard's action is held or forced (a guard break, a stagger); letting go of it alone keeps the window open.
/// guard recovery ends after LOCK_US or when the stance drops.
/// @param c the game's parry counter: mark() notes this update's character as the window's, raise(before, after)
///          and lower(before, after) the counter's value before and after; mark and raise return false if the
///          character or the counter couldn't be read
template <class Counter>
inline void update(Player &p, const Frame &f, const Settings &s, Counter &c) {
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
    if (p.win_open) {
        if (f.now - p.win_start + HALF_FRAME_US >= p.win_len) {
            window_close(p, f.now, "", c);
        } else if (other) {
            char why[48];
            snprintf(why, sizeof why, " (another action pressed: %x)", other);
            window_close(p, f.now, why, c);
        } else if (f.stance0 && !f.stance1 && held) {
            window_close(p, f.now, " (taken over)", c);
        } else if (f.stance0 && !f.stance1) {
            // how the guard comes down inside a window after letting go (with lock=0)
            modkit::log::line(2, "  guard let go at %llu ms, track %u", (f.now - p.win_start) / 1000, f.track);
        } else if (!f.stance1 && f.track != p.win_track) {
            modkit::log::line(2, "  guard track %u>%u at %llu ms", p.win_track, f.track, (f.now - p.win_start) / 1000);
        }
        p.win_track = f.track;
    }
    if (p.lock_on) {
        if (f.now >= p.lock_until) {
            p.lock_on = false;
            modkit::log::line(2, "lock end at %llu ms", (f.now - p.lock_start) / 1000);
        } else if (f.stance0 && !f.stance1) {
            p.lock_on = false;
            modkit::log::line(2, "lock let go at %llu ms (another action took over)", (f.now - p.lock_start) / 1000);
        }
    }
}

}  // namespace gp
