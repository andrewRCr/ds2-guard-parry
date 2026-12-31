// SPDX-License-Identifier: MIT

// plus_minus.cpp: mode=plus and minus: what a hit blocked inside the window takes off the player

#include "features/plus_minus.h"

#include "arc-modkit/log.h"
#include "arc-modkit/mem.h"
#include "core/game_state.h"

namespace gp::plus_minus {
namespace {

constexpr float ELEMENT_KEPT = 0.25f;  // the share of each element's damage a blocked hit in the window still takes

// the HP damage of a blocked hit in the window: none of the physical, ELEMENT_KEPT of each element's, all of the
// fixed part. d is the record's damage by type (physical, four elements, the fixed part), and total its total, which
// the game works out from d with multipliers of its own, so the part from the first five types is scaled by what is
// kept of them.
int32_t window_hp(const float d[6], int32_t total) {
    float all = d[0] + d[1] + d[2] + d[3] + d[4], scaled = (float)total - d[5];
    if (!(all > 0.0f) || !(scaled > 0.0f)) return total;
    float kept = ELEMENT_KEPT * (d[1] + d[2] + d[3] + d[4]);
    float hp = scaled * kept / all + d[5];
    if (!(hp > 0.0f)) return 0;
    return hp < (float)total ? (int32_t)hp : total;
}

}  // namespace

bool soften(void *self, uint8_t *res, const void *ctx, const void *react, const Window &w, uint64_t now) {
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

}  // namespace gp::plus_minus
