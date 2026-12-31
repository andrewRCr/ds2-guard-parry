// SPDX-License-Identifier: MIT

// install.cpp: Guard Parry's hooks in the game, which read what the rules need and write what they decide
//
// the game's PlayerActionCtrl updates each player character once a frame, and its vtable leads to our update, which
// runs the game's and then the rules for the local player (guard_raise.h). the pad manipulator's one call to the input
// mapping goes to ours, for guard recovery. PlayerDamageActionCtrl's vtable leads to our hit check, for a hit the
// window's parry turned away, and with mode=plus and minus to our damage record. everything runs on the game's own
// thread. only the update hook finds the local player, so until it is in place the others leave the game as it is.

#include "core/install.h"

#include <windows.h>
#include <stdint.h>
#include <string.h>

#include "arc-modkit/hook.h"
#include "arc-modkit/mem.h"
#include "arc-modkit/patch.h"
#include "core/game_state.h"
#include "core/guard_raise.h"
#include "core/player.h"
#include "features/guard_recovery.h"
#include "features/parry_window.h"
#include "features/plus_minus.h"

namespace gp {
namespace {

using PlayerUpdate = void (*)(void *self, float *dt);
using MapInput = void (*)(void *mapped, void *device, void *config);
using HitCheck = void (*)(void *self, uint32_t *result, uint64_t a3, uint64_t a4, void *rec, void *hit);
using Damage = uint64_t (*)(void *self, uint8_t *res, void *ctx, uint64_t a4, void *react, void *numbers);

Settings g_settings;
uint64_t g_pad_manipulator;  // its vtable, which tells the local player's input from another's
LARGE_INTEGER g_frequency;
PlayerUpdate o_player_update;
MapInput o_map;
HitCheck o_hit_check;
Damage o_damage;
parry_window::GuardCheck g_guard_check;

// the local player (game thread): the character, its rules state, and the character and state object whose parry
// counter the open window raised
uint64_t g_local_chr;
Player g_player;
uint64_t g_win_chr, g_win_state;

uint64_t now_us() {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    const uint64_t t = (uint64_t)c.QuadPart, f = (uint64_t)g_frequency.QuadPart;
    return t / f * 1000000ull + t % f * 1000000ull / f;
}

// a failed read gives 0, which every caller treats as "not there"
uint64_t read64(uint64_t a) {
    uint64_t v;
    modkit::read((const void *)a, &v);
    return v;
}
uint32_t read32(uint64_t a) {
    uint32_t v;
    modkit::read((const void *)a, &v);
    return v;
}
void write32(uint64_t a, uint32_t v) { *(volatile uint32_t *)a = v; }

// the parry counter in the game's memory, for one update's character
struct GameParryCounter final : ParryCounter {
    uint64_t chr, state;  // this update's character and its state object
    GameParryCounter(uint64_t c, uint64_t s) : chr(c), state(s) {}

    bool mark() override {
        g_win_chr = chr, g_win_state = state;
        return chr && state;
    }

    bool raise(uint32_t &before, uint32_t &after) override {
        if (!modkit::read((const void *)(state + game::STATE_PARRY), &before)) return false;
        write32(state + game::STATE_PARRY, before + 1);
        after = read32(state + game::STATE_PARRY);
        return true;
    }

    // only on the state object the window raised, still in place: after a load the old one is freed memory
    void lower(uint32_t &before, uint32_t &after) override {
        if (read64(g_win_chr + game::CHR_STATE) == g_win_state &&
            modkit::read((const void *)(g_win_state + game::STATE_PARRY), &before) && before) {
            write32(g_win_state + game::STATE_PARRY, before - 1);
            after = read32(g_win_state + game::STATE_PARRY);
        }
    }
};

uint64_t manipulator(uint64_t chr) { return read64(read64(chr + game::CHR_CTRL) + game::CTRL_MANIP); }

Window window() { return {g_win_chr, g_win_state, g_player.win_open, g_player.win_start, g_settings.mode}; }

// PlayerActionCtrl's update, for every player character each frame
void h_player_update(void *self, float *dt) {
    const uint64_t chr = read64((uint64_t)self + game::CTRL_CHR), state = read64(chr + game::CHR_STATE);
    const uint32_t stance0 = read32(state + game::STATE_STANCE);
    o_player_update(self, dt);
    if (!chr) return;
    // the locally controlled character is the one whose input comes from the pad manipulator
    if (read64(manipulator(chr)) != g_pad_manipulator) return;
    if (chr != g_local_chr) {
        g_local_chr = chr;
        new_character(g_player);
    }
    const uint64_t guard = read64(chr + game::CHR_GUARD);
    const uint32_t stance1 = read32(state + game::STATE_STANCE);
    const Frame f = {now_us(), stance0, stance1, read32(guard + game::GUARD_ID), read32(guard + game::GUARD_TRACK)};
    GameParryCounter c(chr, state);
    update(g_player, f, g_settings, c);
}

// the pad manipulator's one call to the input mapping: the local player's input, as the game will read it
void h_map(void *mapped, void *device, void *config) {
    o_map(mapped, device, config);
    const uint64_t at = (uint64_t)mapped;
    if (!g_local_chr || !at || read64(manipulator(g_local_chr) + game::MANIP_MAPPED) != at) return;
    Mapped in;
    if (!modkit::read((const void *)(at + game::MAPPED_PRESSED), &in.pressed) ||
        !modkit::read((const void *)(at + game::MAPPED_HELD), &in.held) ||
        !modkit::read((const void *)(at + game::MAPPED_RELEASED), &in.released))
        return;
    const Mapped out = guard_recovery::map(g_player, in, now_us(), g_settings.lock);
    if (out.held != in.held) write32(at + game::MAPPED_HELD, out.held);
    if (out.released != in.released) write32(at + game::MAPPED_RELEASED, out.released);
    if (out.pressed != in.pressed) write32(at + game::MAPPED_PRESSED, out.pressed);
}

// the hit check, for each hit on a player character
void h_hit_check(void *self, uint32_t *result, uint64_t a3, uint64_t a4, void *rec, void *hit) {
    o_hit_check(self, result, a3, a4, rec, hit);
    if (g_local_chr && g_win_chr == g_local_chr)
        parry_window::fix_hit(self, result, rec, hit, window(), now_us(), g_guard_check);
}

// the damage record, for each hit on a player character (mode=plus and minus only)
uint64_t h_damage(void *self, uint8_t *res, void *ctx, uint64_t a4, void *react, void *numbers) {
    const uint64_t r = o_damage(self, res, ctx, a4, react, numbers);
    if (g_local_chr && g_win_chr == g_local_chr) plus_minus::soften(self, res, ctx, react, window(), now_us());
    return r;
}

// the call at p still goes to fn
bool calls(const uint8_t *p, const void *fn) {
    int32_t rel;
    memcpy(&rel, p + 1, 4);
    return p + 5 + rel == fn;
}

}  // namespace

const char *install(const game::Code &code, const Settings &settings) {
    g_settings = settings;
    g_pad_manipulator = code.pad_manipulator;
    QueryPerformanceFrequency(&g_frequency);
    o_player_update = (PlayerUpdate)code.update.fn;
    o_map = (MapInput)code.map;
    o_hit_check = (HitCheck)code.hit.fn;
    o_damage = (Damage)code.damage.fn;
    g_guard_check = (parry_window::GuardCheck)code.guard;
    // the hit check comes first: a window without it would turn some blocks into hits. a slot is swapped only while it
    // holds the game's own function, so another mod's hook stays in place, and of two Guard Parrys starting at once
    // only one gets past the first.
    if (!modkit::swap_slot(code.hit.at, (const void *)h_hit_check, code.hit.fn)) return "the hit check";
    if (settings.mode != Mode::standard &&
        !modkit::swap_slot(code.damage.at, (const void *)h_damage, code.damage.fn))
        return "the damage record";
    if (!calls(code.map_call, code.map) || !modkit::redirect_call(code.map_call, (const void *)h_map))
        return "the input mapping";
    if (!modkit::swap_slot(code.update.at, (const void *)h_player_update, code.update.fn))
        return "the player's update";
    return nullptr;
}

}  // namespace gp
