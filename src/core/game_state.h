// SPDX-License-Identifier: MIT

// game_state.h: the parts of the game's objects that Guard Parry reads and writes: a character, its guard and its
// input, and a hit on it
//
// the offsets were found by reverse engineering, since the structures have no names in the exe. each is one that a
// function in game_patterns.h uses, and those are checked whole before anything is changed; GUARD_TRACK, which only the
// log uses, is the exception.

#pragma once

#include <stdint.h>

namespace gp::game {

// the character and what hangs off it
inline constexpr uint32_t CTRL_CHR = 0x140;      ///< PlayerActionCtrl: its character
inline constexpr uint32_t CHR_STATE = 0xb8;      ///< character: its state object
inline constexpr uint32_t STATE_STANCE = 0x14;   ///< state: the guard stance, nonzero while guarding (2 for a shield)
inline constexpr uint32_t STATE_PARRY = 0x550;   ///< state: the parry counter; a hit while it's nonzero is parried
/// state: the guard counter, raised once the guard blocks, 4 or 5 frames into a raise by what is held
inline constexpr uint32_t STATE_GUARD = 0x54c;
inline constexpr uint32_t CHR_GUARD = 0xc0;      ///< character: its guard object
inline constexpr uint32_t GUARD_ID = 0x1c;       ///< guard: the guard animation the game chose (45320010 and so on)
inline constexpr uint32_t GUARD_TRACK = 0x78;    ///< guard: nonzero while the guard animation runs, lowering included
inline constexpr uint32_t GUARD_FLAGS = 0xf4;    ///< guard: flags that animation events set
inline constexpr uint32_t GUARD_FORCED = 0x100;  ///< guard flag: blocks a hit whether or not the guard counter is up
inline constexpr uint32_t CHR_CTRL = 0xe8;       ///< character: its controller
inline constexpr uint32_t CTRL_MANIP = 0x18;     ///< controller: its manipulator, the source of its input
inline constexpr uint32_t MANIP_MAPPED = 0x20;   ///< manipulator: a pointer to this frame's mapped actions
inline constexpr uint32_t MAPPED_PRESSED = 0x128;   ///< mapped actions: pressed this frame (one frame per press)
inline constexpr uint32_t MAPPED_HELD = 0x12c;      ///< mapped actions: held
inline constexpr uint32_t MAPPED_RELEASED = 0x130;  ///< mapped actions: released this frame (one frame per release)

// the hit check's arguments: (controller, result, a3, a4, attack record, hit)
inline constexpr uint32_t DMG_CHR = 0x8;         ///< damage controller: its character
inline constexpr uint32_t REC_ATTACK = 0x10;     ///< attack record: the attack, the guard check's second argument
inline constexpr uint32_t HIT_DIR = 0x20;        ///< hit: 16 bytes the guard check is given a copy of (the angle)
inline constexpr uint32_t HIT_SOURCE = 0x50;     ///< hit: the guard check's third argument
inline constexpr uint32_t HIT_UNFORCED = 0x85;   ///< hit: nonzero for a hit the forced guard flag doesn't block

// the damage record's arguments: (controller, record, the hit's context, a4, the reaction, the attack's numbers). the
// reaction holds the hit check's result; the record is what the game then takes off the character
inline constexpr uint32_t REACT_RESULT = 0xc;    ///< reaction: the hit check's result
/// record: HP damage by type, 6 floats: physical, 4 elements, a fixed part
inline constexpr uint32_t RES_TYPES = 0x0;
inline constexpr uint32_t RES_HP = 0x34;         ///< record: the HP damage (int), from the 6 types
inline constexpr uint32_t RES_STAMINA = 0x38;    ///< record: the stamina damage (float)
inline constexpr uint32_t CTX_ATTACK = 0x10;     ///< the hit's context: the attack's data
/// attack data: nonzero for an attack whose HP damage is all the HP left
inline constexpr uint32_t ATTACK_KILL = 0x13;

// the hit check's results
inline constexpr uint32_t RESULT_HIT = 1;      ///< a full hit
inline constexpr uint32_t RESULT_BLOCKED = 2;  ///< blocked by the guard

/// mapped action 1, guard: the left hand's action. attacks, rolls, items and the rest are other bits (0, 7, 8, 10-15
/// and more).
inline constexpr uint32_t ACT_GUARD = 0x2u;
/// mapped action 0, the right hand's action: an attack, or the guard with a shield in the right hand or held in both
/// hands (that guard never sets ACT_GUARD)
inline constexpr uint32_t ACT_RIGHT = 0x1u;
/// mapped actions 17-22, movement: the movement keys (forward, back, left, right), which the input mapping
/// adds to the movement stick, and walk (held, and its toggle), which scales it to 0.3
inline constexpr uint32_t ACT_MOVE = 0x7e0000u;

}  // namespace gp::game
