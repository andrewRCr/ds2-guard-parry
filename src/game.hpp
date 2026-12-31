// SPDX-License-Identifier: MIT

// game.hpp: the one game build Guard Parry is made for: where it hooks, the fields it reads, and the code it expects
//
// Dark Souls II: Scholar of the First Sin, the Steam build with PE timestamp 0x6322ef1d. addresses are RVAs (offsets
// from the exe's base). class names are the game's own, from its RTTI; FUN_ names are Ghidra's, for functions the exe
// doesn't name. a game update touches only this file.

#pragma once

#include "arc-modkit/check.h"
#include "arc-modkit/mem.h"

#include <stdint.h>

namespace game {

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

// the character and what hangs off it: offsets found by reverse engineering, since the structures have no names
constexpr uint32_t CTRL_CHR = 0x140;      ///< PlayerActionCtrl: its character
constexpr uint32_t CHR_STATE = 0xb8;      ///< character: its state object
constexpr uint32_t STATE_STANCE = 0x14;   ///< state: the guard stance, nonzero while guarding (2 for a shield)
constexpr uint32_t STATE_PARRY = 0x550;   ///< state: the parry counter; a hit while it's nonzero is parried
/// state: the guard counter, raised once the guard blocks, 4 or 5 frames into a raise by what is held
constexpr uint32_t STATE_GUARD = 0x54c;
constexpr uint32_t CHR_GUARD = 0xc0;      ///< character: its guard object
constexpr uint32_t GUARD_ID = 0x1c;       ///< guard: the guard animation the game chose (45320010 and so on)
constexpr uint32_t GUARD_TRACK = 0x78;    ///< guard: nonzero while the guard animation runs, lowering included
constexpr uint32_t GUARD_FLAGS = 0xf4;    ///< guard: flags that animation events set
constexpr uint32_t GUARD_FORCED = 0x100;  ///< guard flag: blocks a hit whether or not the guard counter is up
constexpr uint32_t CHR_CTRL = 0xe8;       ///< character: its controller
constexpr uint32_t CTRL_MANIP = 0x18;     ///< controller: its manipulator, the source of its input
constexpr uint32_t MANIP_MAPPED = 0x20;   ///< manipulator: a pointer to this frame's mapped actions
constexpr uint32_t MAPPED_PRESSED = 0x128;   ///< mapped actions: pressed this frame (one frame per press)
constexpr uint32_t MAPPED_HELD = 0x12c;      ///< mapped actions: held
constexpr uint32_t MAPPED_RELEASED = 0x130;  ///< mapped actions: released this frame (one frame per release)

// the hit check's arguments: (controller, result, a3, a4, attack record, hit)
constexpr uint32_t DMG_CHR = 0x8;         ///< damage controller: its character
constexpr uint32_t REC_ATTACK = 0x10;     ///< attack record: the attack, the guard check's second argument
constexpr uint32_t HIT_DIR = 0x20;        ///< hit: 16 bytes the guard check is given a copy of (the angle)
constexpr uint32_t HIT_SOURCE = 0x50;     ///< hit: the guard check's third argument
constexpr uint32_t HIT_UNFORCED = 0x85;   ///< hit: nonzero for a hit the forced guard flag doesn't block

// the damage record's arguments: (controller, record, the hit's context, a4, the reaction, the attack's numbers). the
// reaction holds the hit check's result; the record is what the game then takes off the character
constexpr uint32_t REACT_RESULT = 0xc;    ///< reaction: the hit check's result
constexpr uint32_t RES_TYPES = 0x0;       ///< record: HP damage by type, 6 floats: physical, 4 elements, a fixed part
constexpr uint32_t RES_HP = 0x34;         ///< record: the HP damage (int), from the 6 types
constexpr uint32_t RES_STAMINA = 0x38;    ///< record: the stamina damage (float)
constexpr uint32_t CTX_ATTACK = 0x10;     ///< the hit's context: the attack's data
constexpr uint32_t ATTACK_KILL = 0x13;    ///< attack data: nonzero for an attack whose HP damage is all the HP left

// the hit check's results
constexpr uint32_t RESULT_HIT = 1;      ///< a full hit
constexpr uint32_t RESULT_BLOCKED = 2;  ///< blocked by the guard

/// mapped action 1, guard: the left hand's action. attacks, rolls, items and the rest are other bits (0, 7, 8, 10-15
/// and more).
constexpr uint32_t ACT_GUARD = 0x2u;
/// mapped action 0, the right hand's action: an attack, or the guard with a shield in the right hand or held in both
/// hands (that guard never sets ACT_GUARD)
constexpr uint32_t ACT_RIGHT = 0x1u;
/// mapped actions 17-22, movement: the movement keys (forward, back, left, right), which the input mapping
/// (FUN_140364e40) adds to the movement stick, and walk (held, and its toggle), which scales it to 0.3
constexpr uint32_t ACT_MOVE = 0x7e0000u;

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
/// full hit (1); with it down, the forced-guard flag, the guard counter and the guard check (2 or 1). hit.hpp gives a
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

}  // namespace game
