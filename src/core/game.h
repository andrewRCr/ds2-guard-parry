// SPDX-License-Identifier: MIT

// game.h: the one game build Guard Parry is made for: where it hooks, the fields it reads, and the code it expects
//
// Dark Souls II: Scholar of the First Sin, the Steam build with PE timestamp 0x6322ef1d. addresses are RVAs (offsets
// from the exe's base). class names are the game's own, from its RTTI; FUN_ names are Ghidra's, for functions the exe
// doesn't name. a game update touches only this file.

#pragma once

#include "arc-modkit/check.h"
#include "arc-modkit/mem.h"

#include <stdint.h>

namespace gp::game {

/// everything the hooks need of the game's code
struct Code {
    uint64_t *update_slot;     ///< PlayerActionCtrl's update, in its vtable
    void *update;              ///< that update
    uint8_t *map_call;         ///< the pad manipulator's call to the input mapping
    void *map;                 ///< the input mapping
    uint64_t *hit_slot;        ///< the hit check, in PlayerDamageActionCtrl's vtable
    void *hit_check;           ///< that hit check
    void *guard_check;         ///< the guard check it makes
    uint64_t *damage_slot;     ///< the damage record, in the same vtable
    void *damage;              ///< that damage record
    uint64_t pad_manipulator;  ///< ChrPadManipulator's vtable
};

/// the supported build's PE timestamp
constexpr uint32_t EXPECT_TIMESTAMP = 0x6322ef1du;

constexpr uint32_t RVA_PLAYER_ACT_VT = 0x10e4968u;  ///< PlayerActionCtrl's vtable
constexpr int SLOT_PLAYER_UPDATE = 1;               ///< PlayerActionCtrl::Update's slot in it
constexpr uint32_t RVA_PLAYER_UPDATE = 0x37d380u;   ///< PlayerActionCtrl::Update, once per frame per character
constexpr uint32_t RVA_PAD_MANIP_VT = 0x10e3f18u;   ///< ChrPadManipulator's vtable: the local player's input
constexpr uint32_t RVA_MAP = 0x364e40u;             ///< FUN_140364e40: maps device input through the key config
constexpr uint32_t RVA_MAP_CALL = 0x3677ceu;        ///< its one call, in ChrPadManipulator::Update
constexpr uint32_t RVA_PLAYER_DMG_VT = 0x10c9ce8u;  ///< PlayerDamageActionCtrl's vtable: each hit on a player character
constexpr int SLOT_HIT_RESULT = 19;                 ///< the hit check's slot in it
constexpr uint32_t RVA_HIT_RESULT = 0x138510u;      ///< FUN_140138510: the hit check, ChrDamageActionCtrl's own
constexpr int SLOT_GUARD_CHECK = 23;                ///< the guard check's slot
constexpr uint32_t RVA_GUARD_CHECK = 0x139eb0u;     ///< FUN_140139eb0: whether the guard takes an attack
constexpr int SLOT_DAMAGE = 14;                     ///< the damage record's slot (mode=plus and minus only)
constexpr uint32_t RVA_DAMAGE = 0x137aa0u;          ///< FUN_140137aa0: works out a hit's damage into its record

/// the start of PlayerActionCtrl::Update
constexpr uint8_t SIG_PLAYER_UPDATE[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x60, 0x80, 0xb9, 0xd0, 0x01, 0x00, 0x00,
                                         0x00, 0xf3, 0x0f, 0x10, 0x02, 0x48, 0x89, 0xac, 0x24, 0x80, 0x00, 0x00};
/// the start of the mapping function
constexpr uint8_t SIG_MAP[] = {0x48, 0x85, 0xd2, 0x0f, 0x84, 0xe8, 0x04, 0x00,
                               0x00, 0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89};
/// the mapping call itself: a rel32 call, whose target is checked as well
constexpr uint8_t SIG_MAP_CALL[] = {0xe8};

/// the start of the hit check
constexpr uint8_t SIG_HIT_ENTRY[] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54,
                                     0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x50};
/// in the hit check, from where it writes "blocked": with the parry counter up, the parry check, whose failure is a
/// full hit (1); with it down, the forced-guard flag, the guard counter and the guard check (2 or 1). hit.h gives a
/// hit the second when it took the first only because of the window, so this has to be the code it repeats.
constexpr uint32_t RVA_HIT_CODE = 0x13865eu;
constexpr uint8_t SIG_HIT_CODE[] = {
    0xc7, 0x03, 0x02, 0x00, 0x00, 0x00, 0xe9, 0xae, 0x00, 0x00, 0x00, 0x48, 0x8b, 0x07, 0x49, 0x8b, 0x57, 0x10,
    0x4c, 0x8b, 0xcd, 0x4d, 0x8b, 0xc4, 0x48, 0x8b, 0xcf, 0xff, 0x90, 0xa8, 0x00, 0x00, 0x00, 0x84, 0xc0, 0x75,
    0x3c, 0x48, 0x8b, 0x47, 0x08, 0x4d, 0x8b, 0x7f, 0x10, 0x48, 0x8b, 0x88, 0xe0, 0x00, 0x00, 0x00, 0x48, 0x8b,
    0x01, 0xff, 0x90, 0x98, 0x01, 0x00, 0x00, 0x84, 0xc0, 0x74, 0x28, 0x45, 0x84, 0xed, 0x74, 0x6d, 0x48, 0x8b,
    0x07, 0x4c, 0x8d, 0x4c, 0x24, 0x30, 0x4d, 0x8b, 0xc4, 0x49, 0x8b, 0xd7, 0x48, 0x8b, 0xcf, 0xff, 0x90, 0xb0,
    0x00, 0x00, 0x00, 0x84, 0xc0, 0x74, 0x52, 0xc7, 0x03, 0x05, 0x00, 0x00, 0x00, 0xeb, 0x50, 0x48, 0x8b, 0x44,
    0x24, 0x28, 0xf7, 0x80, 0xf4, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x74, 0x0d, 0x40, 0x38, 0xb5, 0x85,
    0x00, 0x00, 0x00, 0x0f, 0x84, 0x79, 0xff, 0xff, 0xff, 0x41, 0x39, 0xb6, 0x4c, 0x05, 0x00, 0x00, 0x74, 0x23,
    0x48, 0x8b, 0x07, 0x4c, 0x8d, 0x4c, 0x24, 0x30, 0x4d, 0x8b, 0xc4, 0x49, 0x8b, 0xd7, 0x48, 0x8b, 0xcf, 0xff,
    0x90, 0xb8, 0x00, 0x00, 0x00, 0x84, 0xc0, 0x40, 0x0f, 0x95, 0xc6, 0xff, 0xc6, 0x89, 0x33, 0xeb, 0x06, 0xc7,
    0x03, 0x01, 0x00, 0x00, 0x00};
/// the guard check, whole: the attack's kind, a guard flag, then the angle
constexpr uint8_t SIG_GUARD_CHECK[] = {
    0x48, 0x83, 0xec, 0x28, 0x0f, 0xb6, 0x42, 0x03, 0x2c, 0x02, 0x3c, 0x01, 0x76, 0x27, 0x48, 0x8b, 0x41, 0x08,
    0x48, 0x8b, 0x90, 0xc0, 0x00, 0x00, 0x00, 0xf6, 0x42, 0x2f, 0x02, 0x75, 0x16, 0x48, 0x8b, 0x49, 0x10, 0x49,
    0x8b, 0xd1, 0xe8, 0x75, 0x48, 0x1f, 0x00, 0x84, 0xc0, 0x0f, 0x95, 0xc0, 0x48, 0x83, 0xc4, 0x28, 0xc3, 0x32,
    0xc0, 0x48, 0x83, 0xc4, 0x28, 0xc3};

/// the start of the damage record
constexpr uint8_t SIG_DAMAGE_ENTRY[] = {0x48, 0x8b, 0xc4, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41,
                                        0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8d, 0x6c, 0x24, 0xb8};
/// in the damage record: the call that totals the 6 types and its store of the total at RES_HP
constexpr uint32_t RVA_DAMAGE_HP = 0x137de8u;
constexpr uint8_t SIG_DAMAGE_HP[] = {0x4d, 0x8b, 0xcd, 0x48, 0x8b, 0xce, 0x4d, 0x8b, 0xc7, 0x49, 0x8b,
                                     0xd6, 0xff, 0x90, 0x00, 0x01, 0x00, 0x00, 0x49, 0x8d, 0x56, 0x18,
                                     0x4c, 0x8d, 0x4c, 0x24, 0x50, 0x41, 0x89, 0x46, 0x34};
/// and its store of the stamina damage at RES_STAMINA
constexpr uint32_t RVA_DAMAGE_STAMINA = 0x137e6eu;
constexpr uint8_t SIG_DAMAGE_STAMINA[] = {0x0f, 0x28, 0xc8, 0xf3, 0x0f, 0x59, 0xce, 0xf3, 0x0f,
                                          0x58, 0xc8, 0xf3, 0x41, 0x0f, 0x11, 0x4e, 0x38};

/// whether a vtable slot still points at the game's own function
inline bool slot_is(const uint8_t *base, uint32_t vt, int slot, uint32_t fn) {
    uint64_t v = 0;
    return modkit::read(base + vt + 8 * slot, &v) && v == (uint64_t)base + fn;
}

/// the code at each place Guard Parry hooks is the supported build's, the mapping call still goes to the mapping
/// function, and the vtable slots it swaps or calls still point at the game's own functions (no other mod hooked
/// them first)
inline bool matches(const uint8_t *base) {
    return modkit::bytes_at(base, RVA_PLAYER_UPDATE, SIG_PLAYER_UPDATE) &&
           slot_is(base, RVA_PLAYER_ACT_VT, SLOT_PLAYER_UPDATE, RVA_PLAYER_UPDATE) &&
           modkit::bytes_at(base, RVA_MAP, SIG_MAP) &&
           modkit::call_matches(base, RVA_MAP_CALL, SIG_MAP_CALL, RVA_MAP) &&
           modkit::bytes_at(base, RVA_HIT_RESULT, SIG_HIT_ENTRY) &&
           modkit::bytes_at(base, RVA_HIT_CODE, SIG_HIT_CODE) &&
           slot_is(base, RVA_PLAYER_DMG_VT, SLOT_HIT_RESULT, RVA_HIT_RESULT) &&
           modkit::bytes_at(base, RVA_GUARD_CHECK, SIG_GUARD_CHECK) &&
           slot_is(base, RVA_PLAYER_DMG_VT, SLOT_GUARD_CHECK, RVA_GUARD_CHECK);
}

/// the damage record is the supported build's, and its slot still points at the game's own function: checked only for
/// mode=plus and minus, which hook it
inline bool damage_matches(const uint8_t *base) {
    return modkit::bytes_at(base, RVA_DAMAGE, SIG_DAMAGE_ENTRY) &&
           modkit::bytes_at(base, RVA_DAMAGE_HP, SIG_DAMAGE_HP) &&
           modkit::bytes_at(base, RVA_DAMAGE_STAMINA, SIG_DAMAGE_STAMINA) &&
           slot_is(base, RVA_PLAYER_DMG_VT, SLOT_DAMAGE, RVA_DAMAGE);
}

/// the code in the image at base, once matches() has passed
inline Code locate(uint8_t *base) {
    uint64_t *const act = (uint64_t *)(base + RVA_PLAYER_ACT_VT), *const dmg = (uint64_t *)(base + RVA_PLAYER_DMG_VT);
    return {act + SLOT_PLAYER_UPDATE, base + RVA_PLAYER_UPDATE, base + RVA_MAP_CALL, base + RVA_MAP,
            dmg + SLOT_HIT_RESULT, base + RVA_HIT_RESULT, base + RVA_GUARD_CHECK, dmg + SLOT_DAMAGE,
            base + RVA_DAMAGE, (uint64_t)base + RVA_PAD_MANIP_VT};
}

}  // namespace gp::game
