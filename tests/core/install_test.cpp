// SPDX-License-Identifier: MIT

// install_test.cpp: tests of the hooks, on a made-up game: functions of this file stand in for the game's, reached
// through slots and a call as the game reaches its own, with the game's objects made up in memory

#include "core/install.cpp"

#include "../fakes.h"

using namespace gp;

// what the game's functions do when called next
static struct {
    uint32_t stance;                    // the update leaves the stance at this
    uint32_t pressed, held, released;   // the input mapping writes these
    uint32_t result;                    // the hit check finds this
    bool guard_takes;                   // the guard check answers this
} g_game;

static void game_update(void *self, float *) {
    const uint64_t chr = *(uint64_t *)((uint8_t *)self + game::CTRL_CHR);
    *(uint32_t *)(*(uint64_t *)(chr + game::CHR_STATE) + game::STATE_STANCE) = g_game.stance;
}
static void game_map(void *mapped, void *, void *) {
    auto *m = (uint8_t *)mapped;
    *(uint32_t *)(m + game::MAPPED_PRESSED) = g_game.pressed;
    *(uint32_t *)(m + game::MAPPED_HELD) = g_game.held;
    *(uint32_t *)(m + game::MAPPED_RELEASED) = g_game.released;
}
static void game_hit(void *, uint32_t *result, uint64_t, uint64_t, void *, void *) { *result = g_game.result; }
static bool game_guard(void *, uint64_t, uint64_t, const void *) { return g_game.guard_takes; }
static uint64_t game_damage(void *, uint8_t *res, void *, uint64_t, void *, void *) {
    const float types[6] = {60, 40, 0, 0, 0, 0};
    memcpy(res + game::RES_TYPES, types, sizeof types);
    *(int32_t *)(res + game::RES_HP) = 100, *(float *)(res + game::RES_STAMINA) = 50;
    return 0x1234;
}

// one character of the game's: the objects the hooks read, in a block of memory of its own
struct Character {
    uint8_t *mem;
    uint64_t act, chr, state, guard, ctrl, manip, mapped, dmg;
    explicit Character(const void *manipulator_vtable) {
        mem = (uint8_t *)VirtualAlloc(nullptr, 0x9000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        const uint64_t b = (uint64_t)mem;
        act = b, chr = b + 0x1000, state = b + 0x2000, guard = b + 0x3000, ctrl = b + 0x4000, manip = b + 0x5000,
        mapped = b + 0x6000, dmg = b + 0x7000;
        q(act + game::CTRL_CHR) = chr, q(chr + game::CHR_STATE) = state, q(chr + game::CHR_GUARD) = guard;
        q(chr + game::CHR_CTRL) = ctrl, q(ctrl + game::CTRL_MANIP) = manip;
        q(manip) = (uint64_t)manipulator_vtable, q(manip + game::MANIP_MAPPED) = mapped;
        q(dmg + game::DMG_CHR) = chr;
        d(guard + game::GUARD_ID) = MEDIUM;
    }
    ~Character() { VirtualFree(mem, 0, MEM_RELEASE); }
    static uint64_t &q(uint64_t a) { return *(uint64_t *)a; }
    static uint32_t &d(uint64_t a) { return *(uint32_t *)a; }
    uint32_t parry() const { return d(state + game::STATE_PARRY); }
};

// the made-up game: its vtable slots, the call to its input mapping, and a local player
struct Game {
    CodePage page;
    uint64_t slots[3] = {(uint64_t)game_update, (uint64_t)game_hit, (uint64_t)game_damage};
    uint64_t pad_vtable[1] = {}, other_vtable[1] = {};
    game::Code code;
    Character player{pad_vtable};

    Game() {
        // the hooks' state is the process's: start each case as a launch does
        g_player = {}, g_local_chr = g_win_chr = g_win_state = 0;
        g_game = {0, 0, 0, 0, game::RESULT_HIT, true};
        // sub rsp, 28h; call to the jump below; add rsp, 28h; ret. and at 0x20, a jump to game_map
        static const uint8_t caller[] = {0x48, 0x83, 0xec, 0x28, 0xe8, 0x17, 0, 0, 0, 0x48, 0x83, 0xc4, 0x28, 0xc3};
        memcpy(page.base, caller, sizeof caller);
        modkit::put_jump(page.base + 0x20, (const void *)game_map);
        code.update = {&slots[0], (void *)game_update};
        code.hit = {&slots[1], (void *)game_hit};
        code.damage = {&slots[2], (void *)game_damage};
        code.guard = (void *)game_guard;
        code.map_call = page.base + 4, code.map = page.base + 0x20;
        code.pad_manipulator = (uint64_t)pad_vtable;
    }
    const char *install(const Settings &s = {}) { return gp::install(code, s); }

    // what the game does, through the slots and the call
    void map(uint32_t pressed, uint32_t held, uint32_t released, const Character &c) {
        g_game.pressed = pressed, g_game.held = held, g_game.released = released;
        ((void (*)(void *, void *, void *))(void *)page.base)((void *)c.mapped, nullptr, nullptr);
    }
    void update(uint32_t stance, const Character &c) {
        float dt = 1.0f / 60;
        g_game.stance = stance;
        ((void (*)(void *, float *))slots[0])((void *)c.act, &dt);
    }
    // the player raises their guard with the button
    void raise() {
        map(0, 0, 0, player), update(0, player);
        map(ACT_GUARD, ACT_GUARD, 0, player), update(2, player);
    }
    uint32_t hit(const Character &c) {
        FakeHit h;  // for the attack record and the hit
        uint32_t result[2] = {};
        ((void (*)(void *, uint32_t *, uint64_t, uint64_t, void *, void *))slots[1])((void *)c.dmg, result, 0, 0,
                                                                                    (void *)h.rec, (void *)h.hit);
        return result[0];
    }
};

// install() stopped at this hook
static bool stopped_at(const char *failed, const char *what) { return failed && !strcmp(failed, what); }

static void every_hook_goes_in() {
    Game g;
    CHECK(!g.install());
    CHECK(g.slots[0] != (uint64_t)game_update && g.slots[1] != (uint64_t)game_hit);
    CHECK(g.slots[2] == (uint64_t)game_damage);  // only plus and minus need it
    Game p;
    Settings plus;
    plus.mode = Mode::plus;
    CHECK(!p.install(plus) && p.slots[2] != (uint64_t)game_damage);
}

static void a_raise_through_the_hooks_raises_the_games_parry_counter() {
    Game g;
    g.install();
    g.raise();
    CHECK(g.player.parry() == 1);
    CHECK(logged("window open, 4 frames (45320010), parry counter 0>1"));
}

static void the_window_closes_and_lowers_the_counter_in_real_time() {
    Game g;
    g.install();
    g.raise();
    Sleep(150);
    g.map(0, ACT_GUARD, 0, g.player), g.update(2, g.player);
    CHECK(g.player.parry() == 0);
}

static void the_counter_of_a_state_object_that_is_gone_isnt_touched() {
    Game g;
    g.install();
    g.raise();
    // a load gives the character a new state object, on which the game's own parry is up
    Character::q(g.player.chr + game::CHR_STATE) = g.player.state + 0x800;
    Character::d(g.player.state + 0x800 + game::STATE_PARRY) = 1;
    Sleep(150);
    g.map(0, ACT_GUARD, 0, g.player), g.update(2, g.player);
    CHECK(g.player.parry() == 1 && Character::d(g.player.state + 0x800 + game::STATE_PARRY) == 1);
    CHECK(!g_player.win_open);
}

static void letting_go_after_a_raise_reads_as_held_in_the_games_memory() {
    Game g;
    g.install();
    g.raise();
    g.map(0, 0, ACT_GUARD, g.player);
    CHECK(Character::d(g.player.mapped + game::MAPPED_HELD) == ACT_GUARD);
    CHECK(Character::d(g.player.mapped + game::MAPPED_RELEASED) == 0);
    Settings off;
    off.lock = false;
    Game n;
    n.install(off);
    n.raise();
    n.map(0, 0, ACT_GUARD, n.player);
    CHECK(Character::d(n.player.mapped + game::MAPPED_HELD) == 0);
    CHECK(Character::d(n.player.mapped + game::MAPPED_RELEASED) == ACT_GUARD);
}

static void another_players_character_is_left_alone() {
    Game g;
    g.install();
    Character other(g.other_vtable);
    g.raise();
    g.map(ACT_GUARD, ACT_GUARD, 0, other), g.update(2, other);
    CHECK(other.parry() == 0);
    g.map(0, 0, ACT_GUARD, other);  // the player's lock runs, but this isn't the player's input
    CHECK(Character::d(other.mapped + game::MAPPED_HELD) == 0);
    Character::d(g.player.state + game::STATE_GUARD) = Character::d(other.state + game::STATE_GUARD) = 1;
    CHECK(g.hit(other) == game::RESULT_HIT);
    CHECK(g.hit(g.player) == game::RESULT_BLOCKED);
}

static void a_hit_in_the_window_gets_the_guards_answer() {
    Game g;
    g.install();
    g.raise();
    CHECK(g.hit(g.player) == game::RESULT_HIT);  // the guard isn't up yet
    Character::d(g.player.state + game::STATE_GUARD) = 1;
    CHECK(g.hit(g.player) == game::RESULT_BLOCKED);
    g_game.guard_takes = false;
    CHECK(g.hit(g.player) == game::RESULT_HIT);
}

static void plus_softens_the_damage_of_a_block_in_the_window() {
    Game g;
    Settings plus;
    plus.mode = Mode::plus;
    g.install(plus);
    g.raise();
    FakeHit h;  // for memory: the record, the hit's context, the reaction and the attack's data
    const uint64_t res = h.guard, ctx = h.rec, react = h.hit;
    Character::d(react + game::REACT_RESULT) = game::RESULT_BLOCKED;
    Character::q(ctx + game::CTX_ATTACK) = h.attack;
    const auto damage = (uint64_t (*)(void *, uint8_t *, void *, uint64_t, void *, void *))g.slots[2];
    CHECK(damage((void *)g.player.dmg, (uint8_t *)res, (void *)ctx, 0, (void *)react, nullptr) == 0x1234);
    CHECK(*(int32_t *)(res + game::RES_HP) == 10 && *(float *)(res + game::RES_STAMINA) == 0);
}

static void a_slot_another_mod_took_stops_the_hooks() {
    Game hit, damage, update;
    hit.slots[1] = 0x1234;
    CHECK(stopped_at(hit.install(), "the hit check"));
    CHECK(hit.slots[0] == (uint64_t)game_update && hit.slots[1] == 0x1234 && hit.page.base[5] == 0x17);
    damage.slots[2] = 0x1234;
    Settings plus;
    plus.mode = Mode::plus;
    CHECK(stopped_at(damage.install(plus), "the damage record"));
    CHECK(damage.slots[0] == (uint64_t)game_update && damage.page.base[5] == 0x17);
    update.slots[0] = 0x1234;
    CHECK(stopped_at(update.install(), "the player's update") && update.slots[0] == 0x1234);
}

static void a_call_that_goes_elsewhere_stops_the_hooks() {
    Game g;
    g.code.map = g.page.base + 0x30;
    CHECK(stopped_at(g.install(), "the input mapping"));
    CHECK(g.slots[0] == (uint64_t)game_update && g.page.base[5] == 0x17);
}

static void without_the_update_hook_the_others_change_nothing() {
    Game g;
    g.slots[0] = 0x1234;
    g.install();
    g.map(0, 0, ACT_GUARD, g.player);
    CHECK(Character::d(g.player.mapped + game::MAPPED_RELEASED) == ACT_GUARD);
    Character::d(g.player.state + game::STATE_GUARD) = Character::d(g.player.state + game::STATE_PARRY) = 1;
    CHECK(g.hit(g.player) == game::RESULT_HIT);
}

static void installs_on_the_real_game_once() {
    uint8_t *img = real_game();
    if (!img) return;
    CHECK(relocate(img) > 0);
    Settings plus;
    plus.mode = Mode::plus;
    CHECK(!install(game::find(img), plus));
    // a second copy finds the first's hooks
    const game::Code again = game::find(img);
    CHECK(!strcmp(again.why, "the player's update is already hooked by install_test.exe"));
    CHECK(!strcmp(again.damage_why, "the damage record is already hooked by install_test.exe"));
    VirtualFree(img, 0, MEM_RELEASE);
}

static const modkit::test::Case CASES[] = {
    CASE(every_hook_goes_in),
    CASE(a_raise_through_the_hooks_raises_the_games_parry_counter),
    CASE(the_window_closes_and_lowers_the_counter_in_real_time),
    CASE(the_counter_of_a_state_object_that_is_gone_isnt_touched),
    CASE(letting_go_after_a_raise_reads_as_held_in_the_games_memory),
    CASE(another_players_character_is_left_alone),
    CASE(a_hit_in_the_window_gets_the_guards_answer),
    CASE(plus_softens_the_damage_of_a_block_in_the_window),
    CASE(a_slot_another_mod_took_stops_the_hooks),
    CASE(a_call_that_goes_elsewhere_stops_the_hooks),
    CASE(without_the_update_hook_the_others_change_nothing),
    CASE(installs_on_the_real_game_once),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv, start_log, show_log); }
