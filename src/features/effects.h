// SPDX-License-Identifier: MIT

// effects.h: mode=plus and minus: what a hit blocked inside the window takes off the player
//
// the game works out each hit's damage into a record (FUN_140137aa0) before taking it off the character: the HP damage
// by type (physical, four elements, and a fixed part it adds as it is), their total, and the stamina damage. for a hit
// the hit check called blocked while the window is open, the total is worked out again with none of the physical
// damage and a quarter of each element's, and the stamina damage is dropped: the effects of Guard Parry Plus and Minus
// in Dark Souls III and Remastered, kept up as long as the window. an attack whose HP damage is all the HP left (the
// game sets the total to it) keeps it. any read that fails leaves the record as the game made it.

#pragma once

#include "core/game.h"
#include "features/hit.h"
#include "arc-modkit/log.h"
#include "arc-modkit/mem.h"
#include "core/rules.h"

#include <stdint.h>

namespace gp {

constexpr float ELEMENT_KEPT = 0.25f;  ///< the share of each element's damage a blocked hit in the window still takes

/// the HP damage of a blocked hit in the window: none of the physical, ELEMENT_KEPT of each element's, all of the
/// fixed part
/// @param d the record's damage by type: physical, four elements, the fixed part
/// @param total the record's total, which the game works out from d with multipliers of its own
/// @return the new total: the part from the first five types scaled by what is kept of them
inline int32_t window_hp(const float d[6], int32_t total) {
    float all = d[0] + d[1] + d[2] + d[3] + d[4], scaled = (float)total - d[5];
    if (!(all > 0.0f) || !(scaled > 0.0f)) return total;
    float kept = ELEMENT_KEPT * (d[1] + d[2] + d[3] + d[4]);
    float hp = scaled * kept / all + d[5];
    if (!(hp > 0.0f)) return 0;
    return hp < (float)total ? (int32_t)hp : total;
}

/// after the game's damage record, with its arguments: a hit on the window's character that the hit check called
/// blocked, while a plus or minus window is open, takes window_hp's HP damage and no stamina damage
/// @param self the damage controller
/// @param res the damage record
/// @param ctx the hit's context (the record's third argument)
/// @param react the reaction, holding the hit check's result (its fifth)
/// @param w the window
/// @param now the time now, for the log
/// @return true if the record was changed
inline bool soften(void *self, uint8_t *res, const void *ctx, const void *react, const Window &w, uint64_t now) {
    if (!w.open || !w.chr || w.mode == Mode::standard) return false;
    uint64_t chr = 0, state = 0, attack = 0;
    uint32_t result = 0;
    uint8_t kill = 1;
    float d[6], stamina = 0;
    int32_t total = 0;
    if (!modkit::read((const uint8_t *)self + game::DMG_CHR, &chr) || chr != w.chr ||
        !modkit::read((const void *)(chr + game::CHR_STATE), &state) || state != w.state ||
        !modkit::read((const uint8_t *)react + game::REACT_RESULT, &result) || result != game::RESULT_BLOCKED ||
        !modkit::read((const uint8_t *)ctx + game::CTX_ATTACK, &attack) || !attack ||
        !modkit::read((const void *)(attack + game::ATTACK_KILL), &kill) || kill ||
        !modkit::read(res + game::RES_TYPES, d, sizeof d) || !modkit::read(res + game::RES_HP, &total) ||
        !modkit::read(res + game::RES_STAMINA, &stamina))
        return false;
    int32_t hp = window_hp(d, total);
    *(volatile int32_t *)(res + game::RES_HP) = hp;
    *(volatile float *)(res + game::RES_STAMINA) = 0.0f;
    modkit::log::line(2, "  blocked at %llu ms in the window: HP damage %d > %d, stamina damage %d > 0",
                      (unsigned long long)((now - w.start) / 1000), total, hp, (int)stamina);
    return true;
}

}  // namespace gp
