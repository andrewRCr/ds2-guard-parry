// SPDX-License-Identifier: MIT

// rules.hpp: when a parry window opens and closes, and when guard recovery holds the guard: Guard Parry's rules.
//
// The hooks in guardparry.cpp read the game and call these once per input mapping (map_frame) and once per update of
// the local player (update). The rules touch the game only through the Counter the update is given, so a test can
// call them with made-up frames. Times are in microseconds of real time; windows are given in 30 fps frames, the rate
// the game's animations are authored at, while the game itself updates at 60 fps, or slower when it struggles.
#pragma once

#include "game.hpp"
#include "modkit/log.hpp"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace gp {

constexpr uint64_t LOCK_US = 533000;      ///< guard recovery: 16 frames at 30 fps, as in Elden Ring
constexpr uint64_t RELOCK_US = 300000;    ///< a raise this soon after a lock started doesn't start it again
constexpr uint64_t HALF_FRAME_US = 8000;  ///< about half a 60 fps frame: a window closes on the update nearest its end
constexpr int EXTENDED_FRAMES = 7;        ///< windows=extended: every raise

/// The settings the rules use (DS2_GuardParry.ini).
struct Settings {
    bool extended = false;  ///< windows=extended: 7 frames for every raise, else by the raise's family
    bool lock = true;       ///< lock=1: guard recovery on
};

/// The 11 guard-raise animations (AABB0010: AA the family, BB 32/33/34) and their Standard windows in 30 fps frames.
/// 20 fists, claws, whips; 25 spears, halberds, lances, scythes, twinblades, staffs; 29 swords, daggers, katanas, and
/// the weapons with no raise of their own (axes, hammers; in game 2026-11-28 also the caestus and whip, whose
/// WeaponTypeParam family is 20); 36 greatswords, greataxes, great hammers; 44/45/46 small shields, medium shields,
/// greatshields.
constexpr struct {
    uint32_t anim;         ///< the raise animation's ID
    uint8_t standard;      ///< its window in Standard, in frames
} RAISES[] = {
    {20320010, 6}, {20330010, 6}, {25330010, 5}, {29330010, 6}, {36330010, 4}, {44320010, 6},
    {44340010, 6}, {45320010, 4}, {45340010, 4}, {46320010, 0}, {46340010, 0},
};

/// The window for a raise with this guard animation, in 30 fps frames.
/// @return the frames (0 for greatshields in Standard), or -1 if the animation isn't one of the 11 raises.
inline int raise_frames(uint32_t guard_id, bool extended) {
    for (const auto &r : RAISES)
        if (r.anim == guard_id) return extended ? EXTENDED_FRAMES : r.standard;
    return -1;
}

/// The local player's input, window and lock, kept from frame to frame on the game's thread.
struct Player {
    // Collected by map_frame, taken by update.
    uint32_t held;           ///< mapped actions held at the last mapping, before guard recovery forces guard
    uint32_t other;          ///< other actions pressed since the last update
    uint32_t guard_pressed;  ///< ACT_GUARD if guard was pressed since the last update
    uint64_t guard_let_go;   ///< when the player last let go of guard themselves, for the log
    // A rise without guard input, decided on the next update.
    bool rise_pending;       ///< the stance rose last update without guard held or pressed
    uint64_t rise_at;        ///< when
    uint32_t rise_other;     ///< other actions pressed by then
    // The window: one count of the game's parry counter, held by the Counter.
    bool win_open;           ///< a window is open
    uint64_t win_start;      ///< when it opened (the raise)
    uint64_t win_len;        ///< its length
    uint32_t win_track;      ///< the guard track at the last update, for the log
    // Guard recovery.
    bool lock_on;            ///< guard recovery is running
    bool forced;             ///< the last mapping forced guard held
    uint64_t lock_start;     ///< when it started (the raise)
    uint64_t lock_until;     ///< when it ends
};

/// What one update of the local player saw. Read after the game's own update, apart from stance0.
struct Frame {
    uint64_t now;       ///< the time of this update
    uint32_t stance0;   ///< the guard stance before the game's update
    uint32_t stance1;   ///< and after it
    uint32_t guard_id;  ///< the guard animation
    uint32_t track;     ///< the guard track
};

/// One mapping's action words, as the game wrote them, or as Guard Parry hands them back.
struct Mapped {
    uint32_t pressed;   ///< pressed this frame
    uint32_t held;      ///< held
    uint32_t released;  ///< released this frame
};

/// A new local character (after a load): its window and lock went with the old one, so they're forgotten, not closed,
/// and its first mapping gets no release edge held back from the old one.
inline void new_character(Player &p) {
    p.lock_on = false;
    p.forced = false;
    p.rise_pending = false;
    p.win_open = false;
}

/// Start guard recovery at the raise's time, unless it's off or the running lock started less than RELOCK_US before.
/// @return true if it started.
inline bool lock_start(Player &p, uint64_t at, bool enabled) {
    if (!enabled || (p.lock_on && at - p.lock_start < RELOCK_US)) return false;
    p.lock_start = at;
    p.lock_until = at + LOCK_US;
    p.lock_on = true;
    modkit::log::line(2, "lock start");
    return true;
}

/// One input mapping of the local player, called after the game maps the frame's input and before anything reads it.
/// Notes what the player pressed and held. While guard recovery runs, guard reads as held, with no release edge and no
/// second press edge; when it ends with guard not held, the game gets the release edge it missed. Another action
/// pressed ends it here, in the frame the game reads that press, so an attack out of a raise plays as with guard
/// let go (an attack from a held guard keeps the guard stance, and the lock would otherwise hold it through).
/// @param in the words the game wrote
/// @param now this mapping's time
/// @param enabled guard recovery is on
/// @return the words for the game to read
inline Mapped map_frame(Player &p, Mapped in, uint64_t now, bool enabled) {
    using game::ACT_GUARD;
    // Other actions pressed in the guard press's own frame count as part of it (a binding that sets two bits).
    uint32_t other = in.pressed & ACT_GUARD ? 0 : in.pressed & ~ACT_GUARD;
    p.held = in.held, p.other |= other, p.guard_pressed |= in.pressed & ACT_GUARD;
    if (in.released & ACT_GUARD) p.guard_let_go = now;
    if (!enabled) return in;
    Mapped out = in;
    bool f = p.lock_on && now < p.lock_until;
    if (f && other) {
        p.lock_on = false, f = false;
        modkit::log::line(2, "lock let go at %llu ms (another action pressed: %x)", (now - p.lock_start) / 1000, other);
    }
    if (f) {
        out.held |= ACT_GUARD;
        out.released &= ~ACT_GUARD;
        if (p.forced) out.pressed &= ~ACT_GUARD;
    } else if (p.forced && !(in.held & ACT_GUARD)) {
        out.released |= ACT_GUARD;
    }
    p.forced = f;
    return out;
}

/// Open a window for a raise at `at`, if the guard animation is a raise with frames, by raising the parry counter.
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
    if (!c.raise(before, after)) return;
    p.win_open = true, p.win_start = at, p.win_len = (uint64_t)frames * 1000000ull / 30, p.win_track = f.track;
    modkit::log::line(2, "window open, %d frames (%u), parry counter %u>%u", frames, f.guard_id, before, after);
}

/// Close the window, lowering the parry counter if the character's state is still the one it raised.
/// @param why appended to the log line ("" when it ran its length)
template <class Counter>
inline void window_close(Player &p, uint64_t now, const char *why, Counter &c) {
    uint32_t before = 0, after = 0;
    p.win_open = false;
    c.lower(before, after);
    modkit::log::line(2, "window closed at %llu ms%s, parry counter %u>%u", (now - p.win_start) / 1000, why, before,
                      after);
}

/// A raise at `at`: a window unless one is open, and guard recovery unless another action was pressed with it.
template <class Counter>
inline void raise(Player &p, uint64_t at, uint32_t other, const Frame &f, const Settings &s, Counter &c) {
    if (!p.win_open) window_open(p, at, f, s, c);
    if (!other) lock_start(p, at, s.lock);
    else modkit::log::line(2, "no lock: another action pressed with the raise (%x)", other);
}

/// One update of the local player, after the game's own. A rise of the guard stance counts as a raise at once if the
/// player holds or pressed guard; otherwise only if the stance is still up on the next update, counted from the rise.
/// The game raises the stance by itself for a single frame as an attack ends, when the attack was pressed with guard
/// held and guard was let go during it; that gets neither a window nor guard recovery. The window closes after its
/// length, when another action is pressed, or when the stance drops while guard is held or forced (a guard break, a
/// stagger); letting go of guard alone keeps it open. Guard recovery ends after LOCK_US or when the stance drops.
/// @param c the game's parry counter: raise(before, after) and lower(before, after), the counter's value before and
///          after; raise returns false if the counter couldn't be read
template <class Counter>
inline void update(Player &p, const Frame &f, const Settings &s, Counter &c) {
    using game::ACT_GUARD;
    uint32_t other = p.other, guard_in = (p.held | p.guard_pressed) & ACT_GUARD;
    p.other = 0, p.guard_pressed = 0;
    bool forced = p.lock_on && f.now < p.lock_until;
    bool held = (p.held & ACT_GUARD) || forced;
    if (p.rise_pending) {
        p.rise_pending = false;
        if (f.stance1) {
            modkit::log::line(2, "guard up without guard held, and still up a frame later: counted from the rise");
            raise(p, p.rise_at, other | p.rise_other, f, s, c);
        } else {
            modkit::log::line(2, "guard up for one frame only without guard held (%u; let go %llu ms before): no "
                                 "window, no lock",
                              f.guard_id, p.guard_let_go ? (p.rise_at - p.guard_let_go) / 1000 : 0ull);
        }
    }
    if (!f.stance0 && f.stance1) {
        if (guard_in) raise(p, f.now, other, f, s, c);
        else p.rise_pending = true, p.rise_at = f.now, p.rise_other = other;
    }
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
            // How the guard comes down inside a window after letting go (with lock=0).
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
