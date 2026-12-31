// SPDX-License-Identifier: MIT

// guard_recovery_test.cpp: tests of guard recovery, with made-up input at 60 fps

#include "features/guard_recovery.cpp"

#include "../fakes.h"

using namespace gp;

static void guard_recovery_hands_back_the_release_when_it_ends() {
    Sim t;
    t.press_and_raise();
    uint64_t start = t.now;
    t.next(), t.map(0, 0, ACT_GUARD), t.update(2);
    while (t.now + FRAME < start + guard_recovery::LOCK_US) {
        t.next();
        Mapped m = t.map(0, 0, 0);
        CHECK(m.held == ACT_GUARD && m.released == 0);
        t.update(2);
    }
    t.next();
    Mapped m = t.map(0, 0, 0);
    CHECK(m.held == 0 && m.released == ACT_GUARD);
    t.update(2);
    CHECK(!t.p.lock_on && logged("lock end at 5"));
    t.next();
    m = t.map(0, 0, 0);
    CHECK(m.released == 0);  // the release edge is given once
}

static void a_second_press_while_forced_is_hidden() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);  // the first mapping after the raise starts forcing
    t.next(), t.map(0, 0, ACT_GUARD), t.update(2);
    t.next();
    Mapped m = t.map(ACT_GUARD, ACT_GUARD, 0);
    CHECK(m.pressed == 0 && m.held == ACT_GUARD);
}

static void an_attack_after_letting_go_gets_the_release_so_the_guard_stays_down() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    t.next(), t.map(0, 0, ACT_GUARD), t.update(2);  // let go while forced
    t.next();
    Mapped m = t.map(ACT_ATTACK, ACT_ATTACK, 0);
    CHECK(m.held == ACT_ATTACK && m.released == ACT_GUARD);
    CHECK(!t.p.lock_on && !t.p.forced);
    t.update(2);
    t.next();
    m = t.map(0, 0, 0);
    CHECK(m.held == 0 && m.released == 0);  // nothing holds guard afterwards
}

static void guard_recovery_off_never_changes_the_input() {
    Sim t;
    t.s.lock = false;
    t.press_and_raise();
    t.next();
    Mapped m = t.map(0, 0, ACT_GUARD);
    CHECK(m.held == 0 && m.released == ACT_GUARD && !t.p.forced);
}

static void guard_recovery_restarts_only_300_ms_after_it_started() {
    Player p = {};
    CHECK(guard_recovery::start(p, 1000000, ACT_GUARD, true));
    CHECK(!guard_recovery::start(p, 1299999, ACT_GUARD, true) && p.lock_start == 1000000);
    CHECK(guard_recovery::start(p, 1300000, ACT_GUARD, true) && p.lock_until == 1300000 + guard_recovery::LOCK_US);
    Player off = {};
    CHECK(!guard_recovery::start(off, 1000000, ACT_GUARD, false) && !off.lock_on);
}

static void a_right_hand_raise_counts_from_the_rise_and_recovery_holds_the_right_hands_action() {
    Sim t;
    right_hand_rise(t);
    uint64_t rise = t.now;
    CHECK(t.p.rise_pending && !t.p.win_open);  // the game's one-frame rise isn't ruled out yet
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);
    CHECK(t.p.win_open && t.p.win_start == rise && t.c.value == 1);
    CHECK(t.p.lock_on && t.p.lock_start == rise && t.p.lock_act == ACT_RIGHT);
    CHECK(logged("guard up with the right-hand action") && logged("lock start, holding the right-hand action"));
    CHECK(!logged("no lock"));
    t.next();
    Mapped m = t.map(0, 0, ACT_RIGHT);  // let go: the game doesn't see it, and guard is left alone
    CHECK(m.held == ACT_RIGHT && m.released == 0);
    t.update(2, 45340010);
    CHECK(t.p.win_open && t.p.lock_on);
}

static void right_hand_recovery_hands_back_the_right_hands_release_when_it_ends() {
    Sim t;
    right_hand_rise(t);
    uint64_t rise = t.now;
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);  // confirmed: guard recovery starts
    t.next(), t.map(0, 0, ACT_RIGHT), t.update(2, 45340010);  // a tap: let go at 33 ms
    while (t.now + FRAME < rise + guard_recovery::LOCK_US) {
        t.next();
        Mapped m = t.map(0, 0, 0);
        CHECK(m.held == ACT_RIGHT && m.released == 0);
        t.update(2, 45340010);
    }
    t.next();
    Mapped m = t.map(0, 0, 0);
    CHECK(m.held == 0 && m.released == ACT_RIGHT);
    t.update(2, 45340010);
    CHECK(!t.p.lock_on && logged("lock end at 5"));
    t.next();
    m = t.map(0, 0, 0);
    CHECK(m.held == 0 && m.released == 0);  // the release edge is given once
}

static void a_second_right_hand_press_while_forced_is_hidden_and_keeps_the_window() {
    Sim t;
    right_hand_rise(t);
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);
    t.next(), t.map(0, 0, ACT_RIGHT), t.update(2, 45340010);
    t.next();
    Mapped m = t.map(ACT_RIGHT, ACT_RIGHT, 0);
    CHECK(m.pressed == 0 && m.held == ACT_RIGHT);
    t.update(2, 45340010);
    CHECK(t.p.win_open && t.p.lock_on);
}

static void recovery_moved_to_the_other_action_releases_the_first() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, 0, ACT_GUARD), t.update(2);  // let go: guard recovery holds guard
    t.next(guard_recovery::RELOCK_US);
    CHECK(guard_recovery::start(t.p, t.now, ACT_RIGHT, true));
    Mapped m = t.map(0, 0, 0);
    CHECK(m.held == ACT_RIGHT && m.released == ACT_GUARD);
}

static const modkit::test::Case CASES[] = {
    CASE(guard_recovery_hands_back_the_release_when_it_ends),
    CASE(a_second_press_while_forced_is_hidden),
    CASE(an_attack_after_letting_go_gets_the_release_so_the_guard_stays_down),
    CASE(guard_recovery_off_never_changes_the_input),
    CASE(guard_recovery_restarts_only_300_ms_after_it_started),
    CASE(a_right_hand_raise_counts_from_the_rise_and_recovery_holds_the_right_hands_action),
    CASE(right_hand_recovery_hands_back_the_right_hands_release_when_it_ends),
    CASE(a_second_right_hand_press_while_forced_is_hidden_and_keeps_the_window),
    CASE(recovery_moved_to_the_other_action_releases_the_first),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv, start_log, show_log); }
