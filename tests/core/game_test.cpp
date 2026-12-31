// SPDX-License-Identifier: MIT

// game_test.cpp: tests of finding the game's code, on a made-up image and, with --exe, on the real game

#include "core/game.h"

#include "../fakes.h"
#include "arc-modkit/check.h"

using namespace gp;

static void nothing_is_found_in_another_program() {
    MadeUpImage m;
    game::Code c = game::find(m.base);
    CHECK(!strcmp(c.why, "the game's class PlayerDamageActionCtrl not found"));
    CHECK(!c.update.at && !c.map_call && !c.hit.at && !c.damage.at && !c.offline_start);
}

static void an_image_without_code_is_refused() {
    MadeUpImage m;
    memset(m.base, 0, 0x1000);  // no headers
    CHECK(!strcmp(game::find(m.base).why, "no code to search"));
}

// ---- the real game --------------------------------------------------------------------------------------------------

static bool finds_all(uint8_t *img, uint64_t loaded_at) {
    const game::Code c = game::find(img, loaded_at);
    CHECK(!c.why[0] && !c.damage_why[0]);
    CHECK(c.update.at == (uint64_t *)(img + 0x10e4968) + 1 && c.update.fn == img + 0x37d380);
    CHECK(c.map_call == img + 0x3677ce && c.map == img + 0x364e40);
    CHECK(c.pad_manipulator == loaded_at + 0x10e3f18);
    CHECK(c.hit.at == (uint64_t *)(img + 0x10c9ce8) + 19 && c.hit.fn == img + 0x138510);
    CHECK(c.guard == img + 0x139eb0);
    CHECK(c.damage.at == (uint64_t *)(img + 0x10c9ce8) + 14 && c.damage.fn == img + 0x137aa0);
    CHECK(!c.offline_start);
    return !modkit::test::case_failed();
}

static void finds_everything_in_the_real_game() {
    uint8_t *img = real_game();
    if (!img) return;
    CHECK(modkit::pe_timestamp(img) == game::KNOWN_TIMESTAMP);
    CHECK(finds_all(img, EXE_BASE));
    VirtualFree(img, 0, MEM_RELEASE);
}

static void finds_the_real_game_wherever_it_loads() {
    uint8_t *img = real_game();
    if (!img) return;
    CHECK((uint64_t)img != EXE_BASE && relocate(img) > 0);
    CHECK(finds_all(img, (uint64_t)img));
    VirtualFree(img, 0, MEM_RELEASE);
}

static void the_fields_are_where_the_checked_code_has_them() {
    uint8_t *img = real_game();
    if (!img) return;
    // where an instruction of a checked function holds the field's offset (or the number), in how many bytes
    static const struct {
        uint32_t rva, bytes, value;
        const char *what;
    } fields[] = {
        {0x37d3b1, 4, game::CTRL_CHR, "CTRL_CHR"},
        {0x37d7ba, 4, game::CHR_STATE, "CHR_STATE"},
        {0x35d862, 1, game::STATE_STANCE, "STATE_STANCE"},
        {0x30e1df, 4, game::STATE_PARRY, "STATE_PARRY"},
        {0x1386e8, 4, game::STATE_GUARD, "STATE_GUARD"},
        {0x35d929, 4, game::CHR_GUARD, "CHR_GUARD"},
        {0x35d935, 1, game::GUARD_ID, "GUARD_ID"},
        {0x1386ce, 4, game::GUARD_FLAGS, "GUARD_FLAGS"},
        {0x1386d2, 4, game::GUARD_FORCED, "GUARD_FORCED"},
        {0x335b02, 4, game::CHR_CTRL, "CHR_CTRL"},
        {0x335b09, 1, game::CTRL_MANIP, "CTRL_MANIP"},
        {0x3677cd, 1, game::MANIP_MAPPED, "MANIP_MAPPED"},
        {0x3653c7, 4, game::MAPPED_PRESSED, "MAPPED_PRESSED"},
        {0x3653dc, 4, game::MAPPED_HELD, "MAPPED_HELD"},
        {0x3653ef, 4, game::MAPPED_RELEASED, "MAPPED_RELEASED"},
        {0x138561, 1, game::DMG_CHR, "DMG_CHR"},
        {0x13868a, 1, game::REC_ATTACK, "REC_ATTACK"},
        {0x138553, 1, game::HIT_DIR, "HIT_DIR"},
        {0x13854d, 1, game::HIT_SOURCE, "HIT_SOURCE"},
        {0x1386db, 4, game::HIT_UNFORCED, "HIT_UNFORCED"},
        {0x138713, 4, game::RESULT_HIT, "RESULT_HIT"},
        {0x138660, 4, game::RESULT_BLOCKED, "RESULT_BLOCKED"},
        {0x137b62, 1, game::REACT_RESULT, "REACT_RESULT"},
        {0x137e06, 1, game::RES_HP, "RES_HP"},
        {0x137e7e, 1, game::RES_STAMINA, "RES_STAMINA"},
        {0x137ae1, 1, game::CTX_ATTACK, "CTX_ATTACK"},
        {0x1390c2, 1, game::ATTACK_KILL, "ATTACK_KILL"},
    };
    for (const auto &f : fields) {
        uint32_t v = 0;
        memcpy(&v, img + f.rva, f.bytes);
        modkit::test::check(v == f.value, f.what);
    }
    VirtualFree(img, 0, MEM_RELEASE);
}

static void a_changed_function_is_refused_by_name() {
    uint8_t *img = real_game();
    if (!img) return;
    static const struct {
        uint32_t rva;
        const char *why;
    } changes[] = {
        {0x37d383, "the player's update has changed"},
        {0x30e1e5, "the parry counter's check has changed"},
        {0x30e1d8, "the parry counter's check not found"},
        {0x35d9d2, "the guard's animation has changed"},
        {0x367751, "the pad's update has changed"},
        {0x365332, "the input mapping has changed"},
        {0x365402, "the input mapping's step has changed"},
        {0x335b34, "the player's input has changed"},
        {0x138510, "the hit check has changed"},
        {0x138660, "the hit check has changed"},
        {0x139eeb, "the guard check has changed"},
    };
    for (const auto &ch : changes) {
        img[ch.rva] ^= 0xff;
        const game::Code c = game::find(img, EXE_BASE);
        modkit::test::check(!strcmp(c.why, ch.why), ch.why);
        CHECK(!c.damage_why[0]);
        img[ch.rva] ^= 0xff;
    }
    VirtualFree(img, 0, MEM_RELEASE);
}

static void a_changed_damage_record_only_matters_to_plus_and_minus() {
    uint8_t *img = real_game();
    if (!img) return;
    img[0x137e06] = 0x38;  // the total stored elsewhere
    game::Code c = game::find(img, EXE_BASE);
    CHECK(!c.why[0] && !strcmp(c.damage_why, "the damage record has changed") && !c.damage.at);
    img[0x137e06] = 0x34;
    img[0x1390c2] = 0x14;  // another byte tells an attack that kills
    c = game::find(img, EXE_BASE);
    CHECK(!c.why[0] && !strcmp(c.damage_why, "the HP damage has changed") && !c.damage.at);
    VirtualFree(img, 0, MEM_RELEASE);
}

static void a_place_already_hooked_is_refused_and_names_the_hooks_file() {
    uint8_t *img = real_game();
    if (!img) return;
    CHECK(relocate(img) > 0);
    uint64_t *const update = (uint64_t *)(img + 0x10e4970), *const hit = (uint64_t *)(img + 0x10c9ce8) + 19;
    const uint64_t was_update = *update, was_hit = *hit;
    *update = (uint64_t)&nothing_is_found_in_another_program;
    CHECK(!strcmp(game::find(img).why, "the player's update is already hooked by game_test.exe"));
    *update = was_update;
    CodePage page;
    *hit = (uint64_t)page.base;
    CHECK(!strcmp(game::find(img).why, "the hit check is already hooked by another mod"));
    *hit = was_hit;
    // the call to the input mapping, sent past the end of the code
    int32_t rel;
    memcpy(&rel, img + 0x3677cf, 4);
    rel += 0x1100000;
    memcpy(img + 0x3677cf, &rel, 4);
    CHECK(!strncmp(game::find(img).why, "the input mapping is already hooked", 35));
    VirtualFree(img, 0, MEM_RELEASE);
}

static void a_different_call_target_doesnt_matter() {
    uint8_t *img = real_game();
    if (!img) return;
    img[0x37d380 + 126] ^= 0x10;  // a call in the player's update
    img[0x138510 + 528] ^= 0x10;  // one in the hit check
    CHECK(!game::find(img, EXE_BASE).why[0]);
    VirtualFree(img, 0, MEM_RELEASE);
}

static void clean_launchs_offline_start_is_noticed() {
    uint8_t *img = real_game();
    if (!img) return;
    CHECK(!memcmp(img + 0xf9077, "\x74\x12", 2));
    memcpy(img + 0xf9077, "\x90\x90", 2);
    const game::Code c = game::find(img, EXE_BASE);
    CHECK(c.offline_start && !c.why[0]);
    VirtualFree(img, 0, MEM_RELEASE);
}

static const modkit::test::Case CASES[] = {
    CASE(nothing_is_found_in_another_program),
    CASE(an_image_without_code_is_refused),
    CASE(finds_everything_in_the_real_game),
    CASE(finds_the_real_game_wherever_it_loads),
    CASE(the_fields_are_where_the_checked_code_has_them),
    CASE(a_changed_function_is_refused_by_name),
    CASE(a_changed_damage_record_only_matters_to_plus_and_minus),
    CASE(a_place_already_hooked_is_refused_and_names_the_hooks_file),
    CASE(a_different_call_target_doesnt_matter),
    CASE(clean_launchs_offline_start_is_noticed),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv); }
