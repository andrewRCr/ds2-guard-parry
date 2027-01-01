// SPDX-License-Identifier: MIT

// game_patterns.h: what Guard Parry looks for in Dark Souls II: Scholar of the First Sin (Steam): class names, byte
// patterns and whole-function hashes
//
// the functions it hooks and calls sit in the vtables of three classes, which the game's run-time type information
// names (rtti.h), or are called from there. a few more only show that a field of the game's objects is where
// game_state.h has it; nothing leads to those, so each has a short pattern that occurs once in the game's code. every
// one of them is checked whole by a hash (modkit::scan::masked_hash) that leaves out its call targets and the addresses
// of globals, at the offsets listed. the comments give the RVAs in the 2022 Steam build (PE timestamp 0x6322ef1d), for
// reading along in a disassembly; the mod uses none of them.

#pragma once

#include <stddef.h>
#include <stdint.h>

namespace gp::pat {

/// a function of the game's: its size, and its hash with the 4-byte groups at `masked` left out
struct Function {
    const char *what;        ///< what the log calls it
    uint32_t size;           ///< its size in bytes
    uint64_t hash;           ///< modkit::scan::masked_hash of it
    const uint16_t *masked;  ///< the offsets of the groups left out, ascending
    size_t n_masked;         ///< how many
};

/// a Function, its count of masked groups taken from the array
template <size_t N>
constexpr Function function(const char *what, uint32_t size, uint64_t hash, const uint16_t (&masked)[N]) {
    return {what, size, hash, masked, N};
}

// ---- the player's update --------------------------------------------------------------------------------------------

/// the class that updates a player character each frame; its vtable (0x10e4968)
inline constexpr char kPlayerAction[] = ".?AVPlayerActionCtrl@@";
/// its update, in slot 1 (0x37d380): the game raises and lowers the guard in it
inline constexpr int kUpdateSlot = 1;
inline constexpr uint16_t kUpdateMasked[] = {98,   126,  145,  181,  189,  197,  253,  264,  280,  298, 312,
                                             374,  388,  399,  412,  425,  436,  447,  455,  463,  513, 553,
                                             577,  584,  607,  630,  725,  748,  770,  793,  840,  863, 886,
                                             1005, 1028, 1039, 1068, 1123, 1131, 1139, 1147, 1155, 1163};
inline constexpr Function kUpdate = function("the player's update", 1173, 0xb50db600d92b7e1eull, kUpdateMasked);

// ---- input ----------------------------------------------------------------------------------------------------------

/// the class the local player's input comes from; its vtable (0x10e3f18)
inline constexpr char kPadManipulator[] = ".?AVChrPadManipulator@@";
/// its update, in slot 5 (0x367750)
inline constexpr int kPadUpdateSlot = 5;
inline constexpr uint16_t kPadUpdateMasked[] = {13,  47,  68,  81,  127, 135, 150, 162, 193, 231, 248,
                                                264, 281, 297, 329, 354, 387, 406, 425, 444, 463, 474,
                                                482, 490, 498, 532, 559, 567, 575, 583, 633, 641};
inline constexpr Function kPadUpdate = function("the pad's update", 686, 0xf9b52b11c8573e30ull, kPadUpdateMasked);
/// where it calls the input mapping, the game's only call to it; it passes the mapped actions at MANIP_MAPPED
inline constexpr uint32_t kMapCall = 0x7e;
/// the input mapping (0x364e40): the controller or keyboard, through the key config, into the mapped actions
inline constexpr uint16_t kMapMasked[] = {61,  80,  99,  118, 137, 156, 175, 194, 213, 232, 251,
                                          270, 289, 308, 327, 346, 365, 384, 403, 422, 441, 460,
                                          479, 498, 577, 619, 675, 685, 805, 844, 895};
inline constexpr Function kMap = function("the input mapping", 1267, 0x12bde68b4616dee5ull, kMapMasked);
/// where the mapping first calls its step for one action
inline constexpr uint32_t kMapActionCall = 60;
/// that step (0x365370): it sets the action's bit in MAPPED_PRESSED, MAPPED_HELD and MAPPED_RELEASED
inline constexpr uint16_t kMapActionMasked[] = {27};
inline constexpr Function kMapAction = function("the input mapping's step", 147, 0xe458239802cf3a48ull,
                                                kMapActionMasked);

// ---- a hit on the player --------------------------------------------------------------------------------------------

/// the class each hit on a player character goes through; its vtable (0x10c9ce8)
inline constexpr char kPlayerDamage[] = ".?AVPlayerDamageActionCtrl@@";
/// the hit check, in slot 19 (0x138510): the hit's result, from the parry check while the parry counter is up, else
/// from the guard's forced flag, the guard counter and the guard check
inline constexpr int kHitSlot = 19;
inline constexpr uint16_t kHitMasked[] = {23, 121, 528};
inline constexpr Function kHit = function("the hit check", 556, 0xbc43e106972f29e4ull, kHitMasked);
/// the guard check, in slot 23, which the hit check calls (0x139eb0): whether the guard takes an attack, by its kind
/// and its angle
inline constexpr int kGuardSlot = 23;
inline constexpr uint16_t kGuardMasked[] = {39};
inline constexpr Function kGuard = function("the guard check", 60, 0x2a19525875ea7712ull, kGuardMasked);
/// the damage record, in slot 14 (0x137aa0): works out a hit's damage, with the total from slot 32
inline constexpr int kDamageSlot = 14;
inline constexpr uint16_t kDamageMasked[] = {51, 129, 144, 245, 898, 1206};
inline constexpr Function kDamage = function("the damage record", 1254, 0x84cc7b3edce4e01aull, kDamageMasked);
/// a hit's HP damage, by type and in total, in slot 32 (0x138d50)
inline constexpr int kDamageHpSlot = 32;
inline constexpr uint16_t kDamageHpMasked[] = {66, 207, 836, 967};
inline constexpr Function kDamageHp = function("the HP damage", 1028, 0xdc3378927aa0af34ull, kDamageHpMasked);

// ---- fields that none of those show ---------------------------------------------------------------------------------

/// whether the parry counter is up (0x30e1d0): STATE_PARRY
inline constexpr char kParryUpAnchor[] = "48 8b 41 08 48 8b 88 b8 00 00 00 33";
inline constexpr Function kParryUp = {"the parry counter's check", 23, 0xe8ac62fe5f763d93ull, nullptr, 0};
/// the guard's inputs to the animation (0x35d830): STATE_STANCE and GUARD_ID, which it splits into the guard
/// animation's family and number
inline constexpr char kGuardPoseAnchor[] =
    "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 48 89 7c 24 20 41 56 48 83 ec 30 48 8b 41 08 48";
inline constexpr uint16_t kGuardPoseMasked[] = {83, 113, 123, 137, 160, 181, 203, 230, 298, 345, 359, 385};
inline constexpr Function kGuardPose = function("the guard's animation", 419, 0xd7e34eebe1027f93ull,
                                                kGuardPoseMasked);
/// a test of a character's input (0x335af0): CHR_CTRL and CTRL_MANIP
inline constexpr char kPadOfAnchor[] = "40 53 48 83 ec 20 48 8b 41 08 ba 01";
inline constexpr uint16_t kPadOfMasked[] = {30, 47};
inline constexpr Function kPadOf = function("the player's input", 69, 0x8379e3b527197c5cull, kPadOfMasked);

// ---- staying offline ------------------------------------------------------------------------------------------------

/// the title screen's login step (0xf9070) as DS2 Clean Launch's offline start leaves it: the jump past the offline
/// branch, 74 12, is two no-ops. only the log uses it, so the rest of the function isn't checked. Clean Launch makes
/// the change in its entry point, before this mod's thread can run.
inline constexpr char kOfflineStart[] = "80 b8 6e 13 00 00 00 90 90 c7 41 10 03 00 00 00";

}  // namespace gp::pat
