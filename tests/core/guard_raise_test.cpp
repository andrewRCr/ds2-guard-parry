// SPDX-License-Identifier: MIT

// guard_raise_test.cpp: tests of when the guard counts as raised, by whom, and what it starts and ends, at 60 fps with
// made-up frames

#include "core/guard_raise.h"

#include "../fakes.h"

using namespace gp;

static void a_raise_with_guard_opens_the_window_and_starts_guard_recovery() {
    Sim t;
    t.press_and_raise();
    CHECK(t.c.value == 1 && t.c.raised == 1);
    CHECK(t.p.win_open && t.p.win_start == t.now && t.p.win_len == 133333);
    CHECK(t.p.lock_on && t.p.lock_until == t.now + 533000);
    CHECK(logged("window open, 4 frames (45320010), parry counter 0>1"));
}

static void a_tap_keeps_the_full_window_and_the_guard_up() {
    Sim t;
    t.press_and_raise();
    t.next();
    Mapped m = t.map(0, ACT_GUARD, 0);
    CHECK(m.held == ACT_GUARD && m.released == 0);
    t.update(2);
    t.next();
    m = t.map(0, 0, ACT_GUARD);  // let go at 33 ms: the game doesn't see it
    CHECK(m.held == ACT_GUARD && m.released == 0);
    t.update(2);
    for (int i = 0; i < 6; i++) t.next(), t.map(0, 0, 0), t.update(2);
    CHECK(!t.p.win_open && logged("window closed at 133 ms, parry counter 1>0"));
    CHECK(t.p.lock_on);
}

static void another_action_lets_go_of_the_lock_and_closes_the_window() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    t.next();
    Mapped m = t.map(ACT_ATTACK, ACT_GUARD | ACT_ATTACK, 0);  // attacking with guard still held
    CHECK(!t.p.lock_on && m.held == (ACT_GUARD | ACT_ATTACK) && m.released == 0);
    t.update(2);
    CHECK(!t.p.win_open && t.c.value == 0 && logged("(another action pressed: 80)"));
}

static void a_movement_key_neither_lets_go_of_the_lock_nor_closes_the_window() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    const uint32_t keys[] = {0x20000u, 0x40000u, 0x80000u, 0x100000u, 0x200000u, 0x400000u};
    for (uint32_t key : keys) {
        t.next();
        Mapped m = t.map(key, ACT_GUARD | key, 0);
        CHECK(t.p.lock_on && m.held == (ACT_GUARD | key));
        t.update(2);
        CHECK(t.p.win_open && t.c.value == 1);
    }
    CHECK(!logged("another action"));
}

static void a_guard_break_closes_the_window_and_ends_guard_recovery() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(0);
    CHECK(!t.p.win_open && t.c.value == 0 && logged("(taken over)"));
    CHECK(!t.p.lock_on && logged("lock let go at 16 ms (another action took over)"));
}

static void a_stance_drop_with_guard_only_forced_is_taken_over() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    t.next(), t.map(0, 0, ACT_GUARD), t.update(2);  // let go: guard recovery holds it
    t.next(), t.map(0, 0, 0), t.update(0);
    CHECK(!t.p.win_open && logged("(taken over)"));
}

static void another_action_from_any_mapping_since_the_last_update_counts() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    t.next(), t.map(ACT_ATTACK, ACT_GUARD | ACT_ATTACK, 0), t.map(0, ACT_GUARD, 0);  // two mappings, one update
    t.update(2);
    CHECK(!t.p.win_open && logged("(another action pressed: 80)"));
}

static void a_raise_during_an_open_window_opens_no_second_one() {
    Sim t;
    t.s.lock = false;
    t.press_and_raise();
    t.next(), t.map(0, 0, ACT_GUARD), t.update(0);
    t.next(), t.press_and_raise();
    CHECK(t.c.raised == 1 && t.c.value == 1 && t.p.win_open);
}

static void the_games_one_frame_twitch_gets_no_window_and_no_lock() {
    Sim t;
    t.p.guard_let_go = t.now - 1000000;  // let go a second before, during the attack
    t.map(0, 0, 0), t.update(2);  // the stance rises with no guard input
    CHECK(t.p.rise_pending && !t.p.win_open && !t.p.lock_on);
    t.next(), t.map(0, 0, 0), t.update(0);
    CHECK(!t.p.rise_pending && !t.p.win_open && !t.p.lock_on && t.c.raised == 0);
    CHECK(logged("guard up for one frame only without guard held (45320010; let go 1000 ms before)"));
}

static void a_rise_without_guard_that_stays_up_counts_from_the_rise() {
    Sim t;
    t.map(0, 0, 0), t.update(2);
    uint64_t rise = t.now;
    t.next(), t.map(0, 0, 0), t.update(2);
    CHECK(t.p.win_open && t.p.win_start == rise && t.p.lock_on && t.p.lock_start == rise);
    CHECK(logged("counted from the rise"));
}

static void a_raise_with_another_action_pressed_opens_and_closes_at_once_with_no_lock() {
    Sim t;
    t.map(ACT_ATTACK, ACT_GUARD | ACT_ATTACK, 0);  // guard held, an attack pressed, and the stance rises
    t.update(2);
    CHECK(t.c.raised == 1 && t.c.value == 0 && !t.p.win_open && !t.p.lock_on);
    CHECK(logged("no lock: another action pressed with the raise (80)"));
    CHECK(logged("(another action pressed: 80)"));
}

static void a_rise_in_an_attacks_frame_without_guard_gets_a_window_but_no_lock() {
    Sim t;
    t.map(ACT_ATTACK, ACT_ATTACK, 0), t.update(2);
    t.next(), t.map(0, 0, 0), t.update(2);  // still up: counted from the rise, with the attack pressed by then
    CHECK(t.c.raised == 1 && t.p.win_open && !t.p.lock_on);
    CHECK(logged("no lock: another action pressed with the raise (80)"));
}

static void another_action_in_the_guard_press_frame_counts_as_part_of_it() {
    Sim t;
    t.map(ACT_GUARD | ACT_ATTACK, ACT_GUARD | ACT_ATTACK, 0);
    t.update(2);
    CHECK(t.p.win_open && t.p.lock_on);
}

static void a_greatshield_gets_no_window_but_still_guard_recovery() {
    Sim t;
    t.press_and_raise(GREATSHIELD);
    CHECK(!t.p.win_open && t.c.raised == 0 && t.p.lock_on);
    CHECK(logged("guard raised with 46320010: no window (0 frames)"));
}

static void an_unknown_guard_animation_gets_no_window_but_still_guard_recovery() {
    Sim t;
    t.press_and_raise(12345678);
    CHECK(!t.p.win_open && t.c.raised == 0 && t.p.lock_on);
    CHECK(logged("guard raised with animation 12345678: not a guard raise, no window"));
}

static void the_guard_action_pressed_during_a_right_hand_guard_is_another_action() {
    Sim t;
    right_hand_rise(t);
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);
    t.next(), t.map(0, 0, ACT_RIGHT), t.update(2, 45340010);  // let go: guard recovery holds the right hand's action
    t.next();
    Mapped m = t.map(ACT_GUARD, ACT_GUARD, 0);  // the left hand's attack
    CHECK(!t.p.lock_on && m.pressed == ACT_GUARD && logged("lock let go at 50 ms (another action pressed: 2)"));
    CHECK(m.held == ACT_GUARD && m.released == ACT_RIGHT);  // the release the game missed, so the guard comes down
    t.update(2, 45340010);
    CHECK(!t.p.win_open && logged("(another action pressed: 2)"));
    t.next();
    m = t.map(0, 0, 0);
    CHECK(m.held == 0 && m.released == 0);
}

static void a_right_hand_rise_for_one_frame_only_gets_no_window_and_no_lock() {
    Sim t;
    t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);
    CHECK(t.p.rise_pending && !t.p.lock_on);
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(0, 45340010);
    CHECK(!t.p.win_open && !t.p.lock_on && t.c.raised == 0 && logged("guard up for one frame only"));
}

static void a_right_hand_guard_held_from_before_the_rise_counts_too() {
    Sim t;
    t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);  // held, no press: the guard comes up out of something else
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);
    CHECK(t.p.win_open && t.p.lock_on && t.p.lock_act == ACT_RIGHT);
}

static void a_right_hand_tap_let_go_before_the_raise_is_confirmed_gets_a_window_but_no_lock() {
    Sim t;
    right_hand_rise(t);
    t.next();
    Mapped m = t.map(0, 0, ACT_RIGHT);  // let go before the next update: the game sees it
    CHECK(m.released == ACT_RIGHT);
    t.update(2, 45340010);
    CHECK(t.p.win_open && !t.p.lock_on && logged("no lock: the right-hand action was let go before the raise"));
    t.next();
    m = t.map(0, 0, 0);
    CHECK(m.held == 0 && m.released == 0);  // nothing forced, no second release
}

static void another_action_with_a_right_hand_rise_closes_its_window_at_once() {
    Sim t;
    t.map(ACT_ATTACK, ACT_RIGHT | ACT_ATTACK, 0), t.update(2, 45340010);  // guard held, another action pressed
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);
    CHECK(t.c.raised == 1 && t.c.value == 0 && !t.p.win_open && !t.p.lock_on);
    CHECK(logged("no lock: another action pressed with the raise (80)") && logged("(another action pressed: 80)"));
}

static void a_raise_with_the_other_hand_closes_the_open_window() {
    Sim t;
    t.s.lock = false;
    right_hand_rise(t);
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);
    t.next(), t.map(0, 0, ACT_RIGHT), t.update(0, 45340010);  // let go: the guard comes down, the window stays
    CHECK(t.p.win_open);
    t.next(), t.map(ACT_GUARD, ACT_GUARD, 0), t.update(2, GREATSHIELD);  // the left hand's guard comes up
    CHECK(!t.p.win_open && t.c.raised == 1 && t.c.value == 0 && logged("(another action pressed: 2)"));
}

static void a_raise_with_both_hands_actions_is_the_guard_actions() {
    Sim t;
    t.map(ACT_GUARD | ACT_RIGHT, ACT_GUARD | ACT_RIGHT, 0), t.update(2);
    CHECK(t.p.win_open && t.p.lock_on && t.p.lock_act == ACT_GUARD && t.p.guard_act == ACT_GUARD);
}

static void a_new_character_forgets_the_window_and_the_lock() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);  // guard recovery forcing guard
    new_character(t.p);
    CHECK(!t.p.win_open && !t.p.lock_on);
    t.next();
    Mapped m = t.map(0, 0, 0);
    CHECK(m.released == 0);  // no release edge carried over from the old character
}

static void a_new_character_forgets_the_old_ones_input() {
    Sim t;
    t.map(0, ACT_RIGHT, 0);  // the old character's last mapping, holding the right hand's action
    new_character(t.p);
    t.update(2, 45340010);  // the new character's guard comes up before any of its mappings is seen
    t.next(), t.update(2, 45340010);
    CHECK(t.p.held == 0 && t.p.lock_act != ACT_RIGHT && !logged("right-hand"));
}

static void a_new_character_forgets_a_pending_rise() {
    Sim t;
    t.map(0, 0, 0), t.update(2);
    CHECK(t.p.rise_pending);
    new_character(t.p);
    t.next(), t.map(0, 0, 0), t.update(2);
    CHECK(!t.p.win_open && !t.p.lock_on && t.c.raised == 0);
}

static const modkit::test::Case CASES[] = {
    CASE(a_raise_with_guard_opens_the_window_and_starts_guard_recovery),
    CASE(a_tap_keeps_the_full_window_and_the_guard_up),
    CASE(another_action_lets_go_of_the_lock_and_closes_the_window),
    CASE(a_movement_key_neither_lets_go_of_the_lock_nor_closes_the_window),
    CASE(a_guard_break_closes_the_window_and_ends_guard_recovery),
    CASE(a_stance_drop_with_guard_only_forced_is_taken_over),
    CASE(another_action_from_any_mapping_since_the_last_update_counts),
    CASE(a_raise_during_an_open_window_opens_no_second_one),
    CASE(the_games_one_frame_twitch_gets_no_window_and_no_lock),
    CASE(a_rise_without_guard_that_stays_up_counts_from_the_rise),
    CASE(a_raise_with_another_action_pressed_opens_and_closes_at_once_with_no_lock),
    CASE(a_rise_in_an_attacks_frame_without_guard_gets_a_window_but_no_lock),
    CASE(another_action_in_the_guard_press_frame_counts_as_part_of_it),
    CASE(a_greatshield_gets_no_window_but_still_guard_recovery),
    CASE(an_unknown_guard_animation_gets_no_window_but_still_guard_recovery),
    CASE(the_guard_action_pressed_during_a_right_hand_guard_is_another_action),
    CASE(a_right_hand_rise_for_one_frame_only_gets_no_window_and_no_lock),
    CASE(a_right_hand_guard_held_from_before_the_rise_counts_too),
    CASE(a_right_hand_tap_let_go_before_the_raise_is_confirmed_gets_a_window_but_no_lock),
    CASE(another_action_with_a_right_hand_rise_closes_its_window_at_once),
    CASE(a_raise_with_the_other_hand_closes_the_open_window),
    CASE(a_raise_with_both_hands_actions_is_the_guard_actions),
    CASE(a_new_character_forgets_the_window_and_the_lock),
    CASE(a_new_character_forgets_the_old_ones_input),
    CASE(a_new_character_forgets_a_pending_rise),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv, start_log, show_log); }
