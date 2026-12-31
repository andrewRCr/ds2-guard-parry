// SPDX-License-Identifier: MIT

// plus_minus_test.cpp: tests of what a hit blocked inside a plus or minus window takes off the player

#include "features/plus_minus.cpp"

#include "../fakes.h"

using namespace gp;

// a damage record for a blocked hit 150 ms into a plus window: 60 physical and 40 of one element, total 100,
// stamina damage 96.75
struct FakeDamage : FakeHit {
    uint64_t res, ctx, react, data;
    FakeDamage() {
        uint64_t b = (uint64_t)mem;
        res = b + 0x7000, ctx = b + 0x7400, react = b + 0x7800, data = b + 0x7c00;
        float types[6] = {60, 40, 0, 0, 0, 0};
        memcpy((void *)(res + game::RES_TYPES), types, sizeof types);
        *(int32_t *)(res + game::RES_HP) = 100, *(float *)(res + game::RES_STAMINA) = 96.75f;
        q(ctx + game::CTX_ATTACK) = data, d(react + game::REACT_RESULT) = game::RESULT_BLOCKED;
        w.mode = Mode::plus;
    }
    bool soften() {
        return plus_minus::soften((void *)self, (uint8_t *)res, (const void *)ctx, (const void *)react, w, 10150000);
    }
    int32_t hp() { return *(int32_t *)(res + game::RES_HP); }
    float stamina() { return *(float *)(res + game::RES_STAMINA); }
};

static void window_hp_takes_no_physical_and_a_quarter_of_each_element() {
    float d[6] = {60, 40, 0, 0, 0, 0};
    CHECK(plus_minus::window_hp(d, 100) == 10);
    float e[6] = {0, 10, 10, 10, 10, 0};
    CHECK(plus_minus::window_hp(e, 80) == 20);  // the game's own multiplier (2 here) carries over
    float p[6] = {50, 0, 0, 0, 0, 0};
    CHECK(plus_minus::window_hp(p, 50) == 0);
}

static void window_hp_keeps_the_fixed_part() {
    float d[6] = {50, 0, 0, 0, 0, 7};
    CHECK(plus_minus::window_hp(d, 57) == 7);
}

static void window_hp_leaves_a_total_it_cant_split() {
    float none[6] = {0, 0, 0, 0, 0, 0};
    CHECK(plus_minus::window_hp(none, 12) == 12);
    float only_fixed[6] = {10, 0, 0, 0, 0, 30};
    CHECK(plus_minus::window_hp(only_fixed, 30) == 30);
}

static void soften_takes_the_physical_and_the_stamina_off_a_blocked_hit_in_the_window() {
    FakeDamage f;
    CHECK(f.soften() && f.hp() == 10 && f.stamina() == 0.0f);
    CHECK(logged("  blocked at 150 ms in the window: HP damage 100 > 10, stamina damage 96 > 0"));
    FakeDamage m;
    m.w.mode = Mode::minus;
    CHECK(m.soften() && m.hp() == 10);
}

static void soften_leaves_a_hit_that_isnt_a_block_in_a_plus_or_minus_window() {
    FakeDamage hit, standard, closed, other, state, kill, unreadable;
    hit.d(hit.react + game::REACT_RESULT) = game::RESULT_HIT;
    standard.w.mode = Mode::standard;
    closed.w.open = false;
    other.q(other.self + game::DMG_CHR) = other.chr + 0x800;
    state.w.state = state.state + 0x800;
    kill.mem[kill.data - (uint64_t)kill.mem + game::ATTACK_KILL] = 1;
    unreadable.q(unreadable.ctx + game::CTX_ATTACK) = 0x100;
    FakeDamage *all[] = {&hit, &standard, &closed, &other, &state, &kill, &unreadable};
    for (FakeDamage *f : all) CHECK(!f->soften() && f->hp() == 100 && f->stamina() == 96.75f);
}

static const modkit::test::Case CASES[] = {
    CASE(window_hp_takes_no_physical_and_a_quarter_of_each_element),
    CASE(window_hp_keeps_the_fixed_part),
    CASE(window_hp_leaves_a_total_it_cant_split),
    CASE(soften_takes_the_physical_and_the_stamina_off_a_blocked_hit_in_the_window),
    CASE(soften_leaves_a_hit_that_isnt_a_block_in_a_plus_or_minus_window),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv, start_log, show_log); }
