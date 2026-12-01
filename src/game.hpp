// SPDX-License-Identifier: MIT

// game.hpp: the one game build Guard Parry is made for: where it hooks, the fields it reads, and the code it expects.
//
// Dark Souls II: Scholar of the First Sin, the Steam build with PE timestamp 0x6322ef1d. Addresses are RVAs (offsets
// from the exe's base). Class names are the game's own, from its RTTI; FUN_ names are Ghidra's, for functions the exe
// doesn't name. A game update touches only this file.
#pragma once

#include "modkit/check.hpp"
#include "modkit/mem.hpp"

#include <stdint.h>

namespace game {

/// The supported build's PE timestamp.
constexpr uint32_t EXPECT_TIMESTAMP = 0x6322ef1du;

constexpr uint32_t RVA_PLAYER_ACT_VT = 0x10e4968u;  ///< PlayerActionCtrl's vtable
constexpr int SLOT_PLAYER_UPDATE = 1;               ///< PlayerActionCtrl::Update's slot in it
constexpr uint32_t RVA_PLAYER_UPDATE = 0x37d380u;   ///< PlayerActionCtrl::Update, once per frame per character
constexpr uint32_t RVA_PAD_MANIP_VT = 0x10e3f18u;   ///< ChrPadManipulator's vtable: the local player's input
constexpr uint32_t RVA_MAP = 0x364e40u;             ///< FUN_140364e40: maps device input through the key config
constexpr uint32_t RVA_MAP_CALL = 0x3677ceu;        ///< its one call, in ChrPadManipulator::Update

// The character and what hangs off it. Offsets found by reverse engineering; the structures have no names in the exe.
constexpr uint32_t CTRL_CHR = 0x140;      ///< PlayerActionCtrl: its character
constexpr uint32_t CHR_STATE = 0xb8;      ///< character: its state object
constexpr uint32_t STATE_STANCE = 0x14;   ///< state: the guard stance, nonzero while guarding (2 for a shield)
constexpr uint32_t STATE_PARRY = 0x550;   ///< state: the parry counter; a hit while it's nonzero is parried
constexpr uint32_t CHR_GUARD = 0xc0;      ///< character: its guard object
constexpr uint32_t GUARD_ID = 0x1c;       ///< guard: the guard animation the game chose (45320010 and so on)
constexpr uint32_t GUARD_TRACK = 0x78;    ///< guard: nonzero while the guard animation runs, lowering included
constexpr uint32_t CHR_CTRL = 0xe8;       ///< character: its controller
constexpr uint32_t CTRL_MANIP = 0x18;     ///< controller: its manipulator, the source of its input
constexpr uint32_t MANIP_MAPPED = 0x20;   ///< manipulator: a pointer to this frame's mapped actions
constexpr uint32_t MAPPED_PRESSED = 0x128;   ///< mapped actions: pressed this frame (one frame per press)
constexpr uint32_t MAPPED_HELD = 0x12c;      ///< mapped actions: held
constexpr uint32_t MAPPED_RELEASED = 0x130;  ///< mapped actions: released this frame (one frame per release)

/// Mapped action 1, guard: the left hand's action. Attacks, rolls, items and the rest are other bits (0, 7, 8, 10-15
/// and more).
constexpr uint32_t ACT_GUARD = 0x2u;
/// Mapped action 0, the right hand's action: an attack, or the guard with a shield in the right hand or held in both
/// hands (tested in game 2026-11-30: those raises came with this action and not ACT_GUARD).
constexpr uint32_t ACT_RIGHT = 0x1u;

/// The start of PlayerActionCtrl::Update.
constexpr uint8_t SIG_PLAYER_UPDATE[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x60, 0x80, 0xb9, 0xd0, 0x01, 0x00, 0x00,
                                         0x00, 0xf3, 0x0f, 0x10, 0x02, 0x48, 0x89, 0xac, 0x24, 0x80, 0x00, 0x00};
/// The start of the mapping function.
constexpr uint8_t SIG_MAP[] = {0x48, 0x85, 0xd2, 0x0f, 0x84, 0xe8, 0x04, 0x00,
                               0x00, 0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89};
/// The mapping call itself: a rel32 call (its target is checked as well).
constexpr uint8_t SIG_MAP_CALL[] = {0xe8};

/// The code at each place Guard Parry hooks is the supported build's, the mapping call still goes to the mapping
/// function, and PlayerActionCtrl's update slot still points at the game's own function (another mod hasn't hooked
/// either first).
inline bool matches(const uint8_t *base) {
    uint64_t slot = 0;
    return modkit::bytes_at(base, RVA_PLAYER_UPDATE, SIG_PLAYER_UPDATE) &&
           modkit::read(base + RVA_PLAYER_ACT_VT + 8 * SLOT_PLAYER_UPDATE, &slot) &&
           slot == (uint64_t)base + RVA_PLAYER_UPDATE && modkit::bytes_at(base, RVA_MAP, SIG_MAP) &&
           modkit::call_matches(base, RVA_MAP_CALL, SIG_MAP_CALL, RVA_MAP);
}

}  // namespace game
