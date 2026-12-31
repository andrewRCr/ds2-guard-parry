// SPDX-License-Identifier: MIT

// parry_window_test.cpp: tests of the parry window and of a hit inside it, with made-up frames, hits and game objects

#include "features/parry_window.cpp"

#include "../fakes.h"

using namespace gp;

// a full hit the game's hit check found while the window held the parry counter, 150 ms into the window
static parry_window::Hit full_hit(bool guard_up) {
    parry_window::Hit h = {};
    h.result = game::RESULT_HIT, h.ours = true, h.guard_up = guard_up, h.into = 150000;
    return h;
}

// the game's guard check, standing in: what it answers, and how often it was asked
struct FakeGuard {
    bool takes = true;
    int asked = 0;
    bool operator()() { return asked++, takes; }
};

// the game's guard check, standing in: what it was given, and its answer
static struct {
    int calls;
    uint64_t self, attack, source;
    uint8_t dir[16];
    bool aligned;
    bool takes;
} g_guard;

static bool fake_guard(void *self, uint64_t attack, uint64_t source, const void *dir) {
    g_guard.calls++, g_guard.self = (uint64_t)self, g_guard.attack = attack, g_guard.source = source;
    memcpy(g_guard.dir, dir, 16);
    g_guard.aligned = (uintptr_t)dir % 16 == 0;
    return g_guard.takes;
}

// the game's hit check has run: what the window makes of its hit, 150 ms in
static void run(FakeHit &h, parry_window::GuardCheck g) {
    g_guard = {};
    g_guard.takes = true;
    parry_window::fix_hit((void *)h.self, h.result, (const void *)h.rec, (const void *)h.hit, h.w, 10150000, g);
}

static void raise_frames_follow_the_raise_family_in_standard() {
    CHECK(parry_window::raise_frames(44320010, ParryWindow::standard) == 6);
    CHECK(parry_window::raise_frames(MEDIUM, ParryWindow::standard) == 4);
    CHECK(parry_window::raise_frames(GREATSHIELD, ParryWindow::standard) == 0);
    CHECK(parry_window::raise_frames(25330010, ParryWindow::standard) == 5);
    CHECK(parry_window::raise_frames(29330010, ParryWindow::standard) == 6);
    CHECK(parry_window::raise_frames(36330010, ParryWindow::standard) == 4);
}

static void raise_frames_are_7_for_every_raise_in_extended() {
    for (const auto &r : parry_window::RAISES) CHECK(parry_window::raise_frames(r.anim, ParryWindow::extended) == 7);
}

static void raise_frames_reject_an_animation_that_isnt_a_raise() {
    CHECK(parry_window::raise_frames(12345678, ParryWindow::standard) == -1);
    CHECK(parry_window::raise_frames(12345678, ParryWindow::extended) == -1);
}

static void the_window_closes_on_the_update_nearest_its_length() {
    Sim t;
    t.press_and_raise();
    for (int i = 0; i < 7; i++) t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(t.p.win_open && t.c.value == 1);  // 117 ms
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(!t.p.win_open && t.c.value == 0);  // 133 ms
    CHECK(logged("window closed at 133 ms, parry counter 1>0"));
}

static void the_window_closes_up_to_half_a_frame_early_rather_than_a_frame_late() {
    Sim t;
    t.press_and_raise();
    for (int i = 0; i < 7; i++) t.next(16600), t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(t.p.win_open);
    t.next(16600), t.map(0, ACT_GUARD, 0), t.update(2);  // 132.8 ms: within 8 ms of 133.3, so this update closes it
    CHECK(!t.p.win_open && logged("window closed at 132 ms"));
}

static void a_late_update_closes_the_window_late() {
    Sim t;
    t.press_and_raise();
    t.now += 200000;
    t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(!t.p.win_open && logged("window closed at 200 ms"));
}

static void letting_go_without_guard_recovery_keeps_the_window() {
    Sim t;
    t.s.lock = false;
    t.press_and_raise();
    t.next(), t.map(0, 0, ACT_GUARD), t.update(0);  // the guard comes down: not held, not forced
    CHECK(t.p.win_open && t.c.value == 1 && logged("guard let go at 16 ms"));
    CHECK(!t.p.lock_on);
}

static void a_counter_that_cant_be_read_opens_no_window() {
    Sim t;
    t.c.readable = false;
    t.press_and_raise();
    CHECK(!t.p.win_open && t.p.lock_on);
}

static void a_window_whose_counter_cant_be_lowered_is_forgotten_not_retried() {
    Sim t;
    t.press_and_raise();
    t.c.lowerable = false;  // the character's state object went away (a load)
    for (int i = 0; i < 8; i++) t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(!t.p.win_open && t.c.lowered == 0 && logged("window closed at 133 ms, parry counter 0>0"));
}

static void extended_gives_a_medium_shield_7_frames() {
    Sim t;
    t.s.parry_window = ParryWindow::extended;
    t.press_and_raise();
    CHECK(t.p.win_len == 233333);
}

static void plus_raises_and_lowers_the_parry_counter_as_normal_does() {
    Sim t;
    t.s.mode = Mode::plus;
    t.press_and_raise();
    CHECK(t.p.win_open && t.p.win_raised && t.c.value == 1 && t.c.marked == 1);
    for (int i = 0; i < 10; i++) t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(!t.p.win_open && t.c.value == 0 && t.c.lowered == 1);
}

static void minus_opens_and_closes_its_window_without_the_parry_counter() {
    Sim t;
    t.s.mode = Mode::minus;
    t.press_and_raise();
    CHECK(t.p.win_open && !t.p.win_raised && t.c.value == 0 && t.c.raised == 0 && t.c.marked == 1);
    CHECK(logged("window open, 4 frames (45320010), no parry (mode=minus)"));
    for (int i = 0; i < 10; i++) t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(!t.p.win_open && t.c.lowered == 0);
    CHECK(logged("window closed at ") && !logged("parry counter"));
}

static void minus_still_opens_no_window_for_a_greatshield_in_standard() {
    Sim t;
    t.s.mode = Mode::minus;
    t.press_and_raise(46320010);
    CHECK(!t.p.win_open && t.c.marked == 0);
}

static void a_hit_in_the_window_is_blocked_once_the_guard_is_up_and_takes_it() {
    FakeGuard g;
    CHECK(parry_window::window_hit(full_hit(true), [&] { return g(); }) == game::RESULT_BLOCKED);
    CHECK(g.asked == 1);
    CHECK(logged("  hit at 150 ms not parried: blocked by the guard"));
}

static void a_hit_in_the_window_before_the_guard_is_up_stays_a_hit() {
    FakeGuard g;
    CHECK(parry_window::window_hit(full_hit(false), [&] { return g(); }) == game::RESULT_HIT);
    CHECK(g.asked == 0);
    CHECK(logged("  hit at 150 ms not parried: the guard isn't up yet"));
}

static void a_hit_in_the_window_the_guard_doesnt_take_stays_a_hit() {
    FakeGuard g;
    g.takes = false;
    CHECK(parry_window::window_hit(full_hit(true), [&] { return g(); }) == game::RESULT_HIT);
    CHECK(g.asked == 1);
    CHECK(logged("  hit at 150 ms not parried: the guard doesn't take it"));
}

static void the_forced_guard_blocks_a_hit_in_the_window_before_the_guard_is_up() {
    FakeGuard g;
    parry_window::Hit h = full_hit(false);
    h.forced = true;
    CHECK(parry_window::window_hit(h, [&] { return g(); }) == game::RESULT_BLOCKED);
    CHECK(g.asked == 0);
}

static void a_hit_with_the_games_own_parry_up_is_left_as_the_game_found_it() {
    FakeGuard g;
    parry_window::Hit h = full_hit(true);
    h.ours = false;
    CHECK(parry_window::window_hit(h, [&] { return g(); }) == game::RESULT_HIT);
    CHECK(g.asked == 0);
    CHECK(g_log_n == 0);
}

static void a_parry_or_a_block_in_the_window_is_left_as_the_game_found_it() {
    FakeGuard g;
    parry_window::Hit h = full_hit(true);
    h.result = 5;
    CHECK(parry_window::window_hit(h, [&] { return g(); }) == 5);
    h.result = game::RESULT_BLOCKED;
    CHECK(parry_window::window_hit(h, [&] { return g(); }) == game::RESULT_BLOCKED);
    CHECK(g.asked == 0);
    CHECK(g_log_n == 0);
}

static void the_hook_blocks_a_full_hit_in_the_window_and_gives_the_guard_check_the_games_arguments() {
    FakeHit f;
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_BLOCKED && f.result[1] == 0x77);
    CHECK(g_guard.calls == 1 && g_guard.self == f.self && g_guard.attack == f.attack && g_guard.source == 0x51515151);
    CHECK(g_guard.dir[0] == 0xa0 && g_guard.dir[15] == 0xaf && g_guard.aligned);
    CHECK(logged("  hit at 150 ms not parried: blocked by the guard"));
}

static void the_hook_leaves_another_characters_hit_alone() {
    FakeHit f;
    f.q(f.self + game::DMG_CHR) = f.chr + 0x800;
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hook_leaves_a_hit_alone_once_the_window_is_closed() {
    FakeHit f;
    f.w.open = false;
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hook_leaves_a_hit_alone_on_a_state_object_the_window_didnt_raise() {
    FakeHit f;
    f.w.state = f.state + 0x800;
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hook_leaves_a_hit_alone_while_the_games_own_parry_is_up_too() {
    FakeHit f;
    f.d(f.state + game::STATE_PARRY) = 2;
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hooks_forced_guard_blocks_only_a_hit_it_blocks() {
    FakeHit a, b;
    a.d(a.state + game::STATE_GUARD) = 0, a.d(a.guard + game::GUARD_FLAGS) = game::GUARD_FORCED;
    run(a, fake_guard);
    CHECK(a.result[0] == game::RESULT_BLOCKED && g_guard.calls == 0);
    b.d(b.state + game::STATE_GUARD) = 0, b.d(b.guard + game::GUARD_FLAGS) = game::GUARD_FORCED;
    b.mem[b.hit - (uint64_t)b.mem + game::HIT_UNFORCED] = 1;
    run(b, fake_guard);
    CHECK(b.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hook_asks_the_guard_check_only_about_an_attack_it_has() {
    FakeHit a, b;
    a.q(a.rec + game::REC_ATTACK) = 0;
    run(a, fake_guard);
    CHECK(a.result[0] == game::RESULT_HIT && g_guard.calls == 0);
    b.q(b.rec + game::REC_ATTACK) = 0;
    b.d(b.state + game::STATE_GUARD) = 0, b.d(b.guard + game::GUARD_FLAGS) = game::GUARD_FORCED;
    run(b, fake_guard);
    CHECK(b.result[0] == game::RESULT_BLOCKED && g_guard.calls == 0);
}

static void the_hook_leaves_a_hit_alone_if_it_cant_read_the_hit() {
    FakeHit f;
    f.hit = 0x100;
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
    FakeHit g;
    g.q(g.chr + game::CHR_GUARD) = 0;
    run(g, fake_guard);
    CHECK(g.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void plus_blocks_a_hit_in_the_window_before_the_guard_is_up_if_the_guard_takes_it() {
    FakeGuard g;
    parry_window::Hit h = full_hit(false);
    h.mode = Mode::plus;
    CHECK(parry_window::window_hit(h, [&] { return g(); }) == game::RESULT_BLOCKED);
    CHECK(g.asked == 1);
    CHECK(logged("  hit at 150 ms not parried: blocked by the window, before the guard is up"));
}

static void plus_leaves_a_hit_the_guard_doesnt_take_a_hit() {
    FakeGuard g;
    g.takes = false;
    parry_window::Hit h = full_hit(false);
    h.mode = Mode::plus;
    CHECK(parry_window::window_hit(h, [&] { return g(); }) == game::RESULT_HIT);
    CHECK(g.asked == 1);
}

static void minus_hook_blocks_a_full_hit_with_the_parry_counter_down() {
    FakeHit f;
    f.d(f.state + game::STATE_PARRY) = 0, f.d(f.state + game::STATE_GUARD) = 0;
    f.w.mode = Mode::minus;
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_BLOCKED && g_guard.calls == 1);
}

static void minus_hook_leaves_a_hit_alone_while_the_games_own_parry_is_up() {
    FakeHit f;
    f.w.mode = Mode::minus;  // the counter is 1: the game's own parry, since minus raised none
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void normal_hook_still_needs_the_guard_up() {
    FakeHit f;
    f.d(f.state + game::STATE_GUARD) = 0;
    run(f, fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static const modkit::test::Case CASES[] = {
    CASE(raise_frames_follow_the_raise_family_in_standard),
    CASE(raise_frames_are_7_for_every_raise_in_extended),
    CASE(raise_frames_reject_an_animation_that_isnt_a_raise),
    CASE(the_window_closes_on_the_update_nearest_its_length),
    CASE(the_window_closes_up_to_half_a_frame_early_rather_than_a_frame_late),
    CASE(a_late_update_closes_the_window_late),
    CASE(letting_go_without_guard_recovery_keeps_the_window),
    CASE(a_counter_that_cant_be_read_opens_no_window),
    CASE(a_window_whose_counter_cant_be_lowered_is_forgotten_not_retried),
    CASE(extended_gives_a_medium_shield_7_frames),
    CASE(plus_raises_and_lowers_the_parry_counter_as_normal_does),
    CASE(minus_opens_and_closes_its_window_without_the_parry_counter),
    CASE(minus_still_opens_no_window_for_a_greatshield_in_standard),
    CASE(a_hit_in_the_window_is_blocked_once_the_guard_is_up_and_takes_it),
    CASE(a_hit_in_the_window_before_the_guard_is_up_stays_a_hit),
    CASE(a_hit_in_the_window_the_guard_doesnt_take_stays_a_hit),
    CASE(the_forced_guard_blocks_a_hit_in_the_window_before_the_guard_is_up),
    CASE(a_hit_with_the_games_own_parry_up_is_left_as_the_game_found_it),
    CASE(a_parry_or_a_block_in_the_window_is_left_as_the_game_found_it),
    CASE(the_hook_blocks_a_full_hit_in_the_window_and_gives_the_guard_check_the_games_arguments),
    CASE(the_hook_leaves_another_characters_hit_alone),
    CASE(the_hook_leaves_a_hit_alone_once_the_window_is_closed),
    CASE(the_hook_leaves_a_hit_alone_on_a_state_object_the_window_didnt_raise),
    CASE(the_hook_leaves_a_hit_alone_while_the_games_own_parry_is_up_too),
    CASE(the_hooks_forced_guard_blocks_only_a_hit_it_blocks),
    CASE(the_hook_asks_the_guard_check_only_about_an_attack_it_has),
    CASE(the_hook_leaves_a_hit_alone_if_it_cant_read_the_hit),
    CASE(plus_blocks_a_hit_in_the_window_before_the_guard_is_up_if_the_guard_takes_it),
    CASE(plus_leaves_a_hit_the_guard_doesnt_take_a_hit),
    CASE(minus_hook_blocks_a_full_hit_with_the_parry_counter_down),
    CASE(minus_hook_leaves_a_hit_alone_while_the_games_own_parry_is_up),
    CASE(normal_hook_still_needs_the_guard_up),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv, start_log, show_log); }
