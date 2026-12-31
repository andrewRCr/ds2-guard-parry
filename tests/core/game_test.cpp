// SPDX-License-Identifier: MIT

// game_test.cpp: tests of the build checks, on a made-up image of the game and, with --exe, on the real one

#include "core/game.h"

#include "../fakes.h"

using namespace gp;

// a made-up image of the game's memory: the PE header's timestamp, and the code and vtable slots Guard Parry checks
struct Image {
    uint8_t *base;
    size_t size = game::RVA_PLAYER_ACT_VT + 0x1000;
    Image() {
        base = (uint8_t *)VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        *(uint32_t *)(base + 0x3c) = 0x80;
        *(uint32_t *)(base + 0x80 + 8) = game::EXPECT_TIMESTAMP;
        memcpy(base + game::RVA_PLAYER_UPDATE, game::SIG_PLAYER_UPDATE, sizeof game::SIG_PLAYER_UPDATE);
        memcpy(base + game::RVA_MAP, game::SIG_MAP, sizeof game::SIG_MAP);
        aim_call(game::RVA_MAP);
        slot() = (uint64_t)base + game::RVA_PLAYER_UPDATE;
        memcpy(base + game::RVA_HIT_RESULT, game::SIG_HIT_ENTRY, sizeof game::SIG_HIT_ENTRY);
        memcpy(base + game::RVA_HIT_CODE, game::SIG_HIT_CODE, sizeof game::SIG_HIT_CODE);
        memcpy(base + game::RVA_GUARD_CHECK, game::SIG_GUARD_CHECK, sizeof game::SIG_GUARD_CHECK);
        dmg_slot(game::SLOT_HIT_RESULT) = (uint64_t)base + game::RVA_HIT_RESULT;
        dmg_slot(game::SLOT_GUARD_CHECK) = (uint64_t)base + game::RVA_GUARD_CHECK;
    }
    ~Image() { VirtualFree(base, 0, MEM_RELEASE); }
    void aim_call(uint32_t to) {
        int32_t rel = (int32_t)(to - (game::RVA_MAP_CALL + 5));
        base[game::RVA_MAP_CALL] = 0xe8;
        memcpy(base + game::RVA_MAP_CALL + 1, &rel, 4);
    }
    uint64_t &slot() { return ((uint64_t *)(base + game::RVA_PLAYER_ACT_VT))[game::SLOT_PLAYER_UPDATE]; }
    uint64_t &dmg_slot(int i) { return ((uint64_t *)(base + game::RVA_PLAYER_DMG_VT))[i]; }
};

static void the_checks_pass_on_a_made_up_image_of_the_game() {
    Image img;
    CHECK(modkit::pe_timestamp(img.base) == game::EXPECT_TIMESTAMP);
    CHECK(game::matches(img.base));
}

static void the_checks_fail_if_another_mod_hooked_the_update_slot() {
    Image img;
    img.slot() = 0x12345678;
    CHECK(!game::matches(img.base));
}

static void the_checks_fail_if_another_mod_hooked_the_hit_check() {
    Image img;
    img.dmg_slot(game::SLOT_HIT_RESULT) = 0x12345678;
    CHECK(!game::matches(img.base));
}

static void the_checks_fail_if_the_guard_check_slot_holds_another_function() {
    Image img;
    img.dmg_slot(game::SLOT_GUARD_CHECK) = 0x12345678;
    CHECK(!game::matches(img.base));
}

static void the_checks_fail_if_the_mapping_call_goes_elsewhere() {
    Image img;
    img.aim_call(game::RVA_MAP + 0x10);
    CHECK(!game::matches(img.base));
}

static void the_checks_fail_if_the_hooked_code_differs() {
    Image a, b;
    a.base[game::RVA_PLAYER_UPDATE + 3] ^= 0xff;
    b.base[game::RVA_MAP + 15] ^= 0xff;
    CHECK(!game::matches(a.base));
    CHECK(!game::matches(b.base));
}

static void the_checks_fail_if_the_hit_check_or_the_guard_check_differs() {
    Image entry, blocked, guard_path, guard, guard_tail;
    entry.base[game::RVA_HIT_RESULT] = 0xe9;                               // a jump to another mod's hook
    blocked.base[game::RVA_HIT_CODE + 2] = 0x03;                           // "blocked" written as another result
    guard_path.base[game::RVA_HIT_CODE + sizeof game::SIG_HIT_CODE - 4] ^= 0xff;
    guard.base[game::RVA_GUARD_CHECK + 10] ^= 0xff;
    guard_tail.base[game::RVA_GUARD_CHECK + sizeof game::SIG_GUARD_CHECK - 6] ^= 0xff;
    CHECK(!game::matches(entry.base));
    CHECK(!game::matches(blocked.base));
    CHECK(!game::matches(guard_path.base));
    CHECK(!game::matches(guard.base));
    CHECK(!game::matches(guard_tail.base));
}

static void the_damage_checks_pass_on_a_made_up_image_and_fail_if_it_differs() {
    Image ok, hooked, entry, hp, stamina;
    Image *all[] = {&ok, &hooked, &entry, &hp, &stamina};
    for (Image *i : all) {
        memcpy(i->base + game::RVA_DAMAGE, game::SIG_DAMAGE_ENTRY, sizeof game::SIG_DAMAGE_ENTRY);
        memcpy(i->base + game::RVA_DAMAGE_HP, game::SIG_DAMAGE_HP, sizeof game::SIG_DAMAGE_HP);
        memcpy(i->base + game::RVA_DAMAGE_STAMINA, game::SIG_DAMAGE_STAMINA, sizeof game::SIG_DAMAGE_STAMINA);
        i->dmg_slot(game::SLOT_DAMAGE) = (uint64_t)i->base + game::RVA_DAMAGE;
    }
    hooked.dmg_slot(game::SLOT_DAMAGE) = 0x12345678;
    entry.base[game::RVA_DAMAGE] = 0xe9;
    hp.base[game::RVA_DAMAGE_HP + sizeof game::SIG_DAMAGE_HP - 1] = 0x38;  // the total stored elsewhere
    stamina.base[game::RVA_DAMAGE_STAMINA + sizeof game::SIG_DAMAGE_STAMINA - 1] = 0x3c;
    CHECK(game::damage_matches(ok.base));
    CHECK(!game::damage_matches(hooked.base) && !game::damage_matches(entry.base));
    CHECK(!game::damage_matches(hp.base) && !game::damage_matches(stamina.base));
}

static void the_checks_pass_on_the_real_game() {
    uint8_t *img = real_game();
    if (!img) return;
    CHECK(relocate(img) > 0);
    CHECK(modkit::pe_timestamp(img) == game::EXPECT_TIMESTAMP);
    CHECK(game::matches(img));
    CHECK(game::damage_matches(img));
    VirtualFree(img, 0, MEM_RELEASE);
}

static const modkit::test::Case CASES[] = {
    CASE(the_checks_pass_on_a_made_up_image_of_the_game),
    CASE(the_checks_fail_if_another_mod_hooked_the_update_slot),
    CASE(the_checks_fail_if_another_mod_hooked_the_hit_check),
    CASE(the_checks_fail_if_the_guard_check_slot_holds_another_function),
    CASE(the_checks_fail_if_the_mapping_call_goes_elsewhere),
    CASE(the_checks_fail_if_the_hooked_code_differs),
    CASE(the_checks_fail_if_the_hit_check_or_the_guard_check_differs),
    CASE(the_damage_checks_pass_on_a_made_up_image_and_fail_if_it_differs),
    CASE(the_checks_pass_on_the_real_game),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv, start_log, show_log); }
