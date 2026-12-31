// SPDX-License-Identifier: MIT

// parry_window.cpp: the first frames of raising the guard parry, and a hit in them that isn't parried gets what the
// guard gives it

#include "features/parry_window.h"

#include <stdio.h>

#include "arc-modkit/log.h"
#include "arc-modkit/mem.h"
#include "core/game_state.h"

namespace gp::parry_window {
namespace {

constexpr uint64_t HALF_FRAME_US = 8000;  // about half a 60 fps frame: a window closes on the update nearest its end
constexpr int EXTENDED_FRAMES = 7;        // parry_window=extended: every raise

// the 11 guard-raise animations (AABB0010: AA the family, BB 32/33/34) and their standard windows in 30 fps frames.
// families: 20 fists, claws, whips by WeaponTypeParam, though the caestus, whips, claws and the pyromancy flame raise
// with 29's; 25 spears, halberds, lances, scythes, twinblades, staffs; 29 swords, daggers, katanas, and the weapons
// with no raise of their own (axes, hammers); 36 greatswords, greataxes, great hammers; 44/45/46 small shields,
// medium shields, greatshields (BB 34: a shield in the right hand).
constexpr struct {
    uint32_t anim;         // the raise animation's ID
    uint8_t standard;      // its window with parry_window=standard, in frames
} RAISES[] = {
    {20320010, 6}, {20330010, 6}, {25330010, 5}, {29330010, 6}, {36330010, 4}, {44320010, 6},
    {44340010, 6}, {45320010, 4}, {45340010, 4}, {46320010, 0}, {46340010, 0},
};

// the window for a raise with this guard animation, in 30 fps frames: 0 for a greatshield's in standard, or -1 if the
// animation isn't one of the 11 raises
int raise_frames(uint32_t guard_id, ParryWindow window) {
    for (const auto &r : RAISES)
        if (r.anim == guard_id) return window == ParryWindow::extended ? EXTENDED_FRAMES : r.standard;
    return -1;
}

// close the window, lowering the parry counter if the character's state is still the one it raised. why ends the log
// line ("" when it ran its length).
void close(Player &p, uint64_t now, const char *why, ParryCounter &c) {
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

// a hit on the local player that the game's hit check found, and what it saw then
struct Hit {
    uint32_t result;   // the game's result (game::RESULT_HIT, RESULT_BLOCKED, 5 for a parry, and others)
    bool ours;         // the parry counter is up only because of Guard Parry's window (with minus: is down)
    bool forced;       // the guard's forced flag is set and the hit is one it blocks
    bool guard_up;     // the game's guard counter is up
    uint64_t into;     // how long the window has been open, for the log
    Mode mode;         // the window's mode
};

// what a hit inside the window comes to: a full hit that met the parry only because of the window gets what the game
// gives it with the parry counter down; with plus and minus, the window guards as if the game's guard were up
// guard_takes is the game's guard check for this hit, called only when not forced, and with mode=standard only once
// the guard is up
template <class GuardTakes>
uint32_t window_hit(const Hit &h, GuardTakes guard_takes) {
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

}  // namespace

void open(Player &p, uint64_t at, const Frame &f, const Settings &s, ParryCounter &c) {
    int frames = raise_frames(f.guard_id, s.parry_window);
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

void step(Player &p, const Frame &f, uint32_t other, bool held, ParryCounter &c) {
    if (!p.win_open) return;
    if (f.now - p.win_start + HALF_FRAME_US >= p.win_len) {
        close(p, f.now, "", c);
    } else if (other) {
        char why[48];
        snprintf(why, sizeof why, " (another action pressed: %x)", other);
        close(p, f.now, why, c);
    } else if (f.stance0 && !f.stance1 && held) {
        close(p, f.now, " (taken over)", c);
    } else if (f.stance0 && !f.stance1) {
        // how the guard comes down inside a window after letting go (with lock=0)
        modkit::log::line(2, "  guard let go at %llu ms, track %u", (f.now - p.win_start) / 1000, f.track);
    } else if (!f.stance1 && f.track != p.win_track) {
        modkit::log::line(2, "  guard track %u>%u at %llu ms", p.win_track, f.track, (f.now - p.win_start) / 1000);
    }
    p.win_track = f.track;
}

void fix_hit(void *self, uint32_t *result, const void *rec, const void *hit, const Window &w, uint64_t now,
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

}  // namespace gp::parry_window
