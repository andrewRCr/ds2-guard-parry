// SPDX-License-Identifier: MIT

// game.h: the places in Dark Souls II: Scholar of the First Sin that Guard Parry hooks and calls, found by class names
// and bytes
//
// the mod carries no addresses. find() starts from the vtables of three classes, follows them to the functions it
// needs, and checks each of those whole, along with the functions that show where the fields in game_state.h are. a
// class or function that is missing, found twice, changed or already hooked by another mod leaves the game untouched,
// with the reason. everything that depends on the game's bytes is in game_patterns.h.

#pragma once

#include <stdint.h>

namespace gp::game {

/// the PE timestamp of the Steam build this was tested with, for the log alone
inline constexpr uint32_t KNOWN_TIMESTAMP = 0x6322ef1du;

/// a function the mod hooks through a vtable
struct Slot {
    uint64_t *at = nullptr;  ///< its place in the vtable
    void *fn = nullptr;      ///< the game's function there
};

/// everything the hooks need of the game
struct Code {
    Slot update;                   ///< PlayerActionCtrl's update, once a frame for each player character
    uint8_t *map_call = nullptr;   ///< the pad manipulator's call to the input mapping
    void *map = nullptr;           ///< the input mapping
    uint64_t pad_manipulator = 0;  ///< ChrPadManipulator's vtable: the local player's input comes from one of these
    Slot hit;                      ///< the hit check, for each hit on a player character
    void *guard = nullptr;         ///< the guard check it makes
    Slot damage;                   ///< the damage record, for each hit on a player character
    bool offline_start = false;    ///< DS2 Clean Launch's offline start is in place
    char why[128] = {};            ///< why the hooks can't go in, or empty
    /// why the damage record can't be hooked, or empty; only mode=plus and minus need it
    char damage_why[128] = {};
};

/// find the code in the image at base
/// @param loaded_at the address the image's own pointers are relative to: base for a loaded module, or the address a
/// file mapped by hand was linked for
Code find(uint8_t *base, uint64_t loaded_at);

/// find the code in a loaded module
inline Code find(uint8_t *base) { return find(base, (uint64_t)base); }

}  // namespace gp::game
