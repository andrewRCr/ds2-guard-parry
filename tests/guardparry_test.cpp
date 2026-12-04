// SPDX-License-Identifier: MIT

// guardparry_test.cpp: Guard Parry's tests, one function per case
//
//   guardparry_test.exe --dll <DS2_GuardParry.dll> [--exe <DarkSoulsII.exe>] [case ...]
//
// the rules (rules.hpp) are called with made-up frames and a stand-in parry counter, at 60 fps; the hit rule (hit.hpp)
// with made-up hits, and its reading of the game with made-up objects in memory and a stand-in guard check. the build
// checks (game.hpp) run against a made-up image of the game's memory, and against the real game's exe when --exe gives
// it, mapped here as Windows would map it. the built DLL is loaded the way the game loads it, by a child process of
// this program, each time from a folder of its own with the settings the case writes; on this program, which isn't the
// game, it must log its settings and change nothing. runs every case, or only the ones named; exit status 0 if all
// pass.

#include "../src/effects.hpp"
#include "../src/game.hpp"
#include "../src/hit.hpp"
#include "../src/rules.hpp"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int g_checks;
static const char *g_case;
static bool g_case_failed, g_skipped;
static const wchar_t *g_dll, *g_exe, *g_ini;

static void check(bool ok, const char *what, int line) {
    g_checks++;
    if (ok) return;
    g_case_failed = true;
    printf("FAIL  %s: %s (line %d)\n", g_case, what, line);
}
#define CHECK(cond) check((cond), #cond, __LINE__)

static void skip(const char *why) {
    g_skipped = true;
    printf("skip  %s: %s\n", g_case, why);
}

// ---- The rules ---------------------------------------------------------------------------------------------------

using game::ACT_GUARD;
using game::ACT_RIGHT;
constexpr uint32_t ACT_ATTACK = 0x80;     // another mapped action
constexpr uint32_t MEDIUM = 45320010;     // a medium shield's raise: 4 frames in standard
constexpr uint32_t GREATSHIELD = 46320010;
constexpr uint64_t FRAME = 16667;         // one 60 fps update, in microseconds

// every log line the rules write, for the cases that check what they said
static char g_log[8192];
static size_t g_log_n;
static void capture(void *, const char *text, size_t n) {
    if (g_log_n + n < sizeof g_log) memcpy(g_log + g_log_n, text, n), g_log_n += n, g_log[g_log_n] = 0;
}
static bool logged(const char *s) { return strstr(g_log, s) != nullptr; }

// the game's parry counter, as the rules see it
struct FakeCounter {
    uint32_t value = 0;
    bool readable = true;   // raise can read the counter
    bool lowerable = true;  // lower finds the same state object and can read the counter
    int marked = 0, raised = 0, lowered = 0;
    bool mark() { return marked++, true; }
    bool raise(uint32_t &before, uint32_t &after) {
        if (!readable) return false;
        before = value++, after = value, raised++;
        return true;
    }
    void lower(uint32_t &before, uint32_t &after) {
        if (lowerable && value) before = value--, after = value, lowered++;
    }
};

// the local player, a frame at a time: each frame maps the input, then updates
struct Sim {
    gp::Player p = {};
    gp::Settings s;
    FakeCounter c;
    uint32_t stance = 0;
    uint64_t now = 10000000;  // 10 s in: the game's clock is well past 0 when anyone plays

    gp::Mapped map(uint32_t pressed, uint32_t held, uint32_t released) {
        return gp::map_frame(p, {pressed, held, released}, now, s.lock);
    }
    void update(uint32_t stance1, uint32_t guard_id = MEDIUM) {
        gp::Frame f = {now, stance, stance1, guard_id, stance1 ? 1u : 0u};
        gp::update(p, f, s, c);
        stance = stance1;
    }
    // a frame on which the player raises their guard with the button (pressed and held)
    void press_and_raise(uint32_t guard_id = MEDIUM) {
        map(ACT_GUARD, ACT_GUARD, 0);
        update(2, guard_id);
    }
    void next(uint64_t frame = FRAME) { now += frame; }
};

static void raise_frames_follow_the_raise_family_in_standard() {
    CHECK(gp::raise_frames(44320010, false) == 6);
    CHECK(gp::raise_frames(MEDIUM, false) == 4);
    CHECK(gp::raise_frames(GREATSHIELD, false) == 0);
    CHECK(gp::raise_frames(25330010, false) == 5);
    CHECK(gp::raise_frames(29330010, false) == 6);
    CHECK(gp::raise_frames(36330010, false) == 4);
}

static void raise_frames_are_7_for_every_raise_in_extended() {
    for (const auto &r : gp::RAISES) CHECK(gp::raise_frames(r.anim, true) == 7);
}

static void raise_frames_reject_an_animation_that_isnt_a_raise() {
    CHECK(gp::raise_frames(12345678, false) == -1);
    CHECK(gp::raise_frames(12345678, true) == -1);
}

static void a_raise_with_guard_opens_the_window_and_starts_guard_recovery() {
    Sim t;
    t.press_and_raise();
    CHECK(t.c.value == 1 && t.c.raised == 1);
    CHECK(t.p.win_open && t.p.win_start == t.now && t.p.win_len == 133333);
    CHECK(t.p.lock_on && t.p.lock_until == t.now + 533000);
    CHECK(logged("window open, 4 frames (45320010), parry counter 0>1"));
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

static void a_tap_keeps_the_full_window_and_the_guard_up() {
    Sim t;
    t.press_and_raise();
    t.next();
    gp::Mapped m = t.map(0, ACT_GUARD, 0);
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

static void guard_recovery_hands_back_the_release_when_it_ends() {
    Sim t;
    t.press_and_raise();
    uint64_t start = t.now;
    t.next(), t.map(0, 0, ACT_GUARD), t.update(2);
    while (t.now + FRAME < start + gp::LOCK_US) {
        t.next();
        gp::Mapped m = t.map(0, 0, 0);
        CHECK(m.held == ACT_GUARD && m.released == 0);
        t.update(2);
    }
    t.next();
    gp::Mapped m = t.map(0, 0, 0);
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
    gp::Mapped m = t.map(ACT_GUARD, ACT_GUARD, 0);
    CHECK(m.pressed == 0 && m.held == ACT_GUARD);
}

static void another_action_lets_go_of_the_lock_and_closes_the_window() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    t.next();
    gp::Mapped m = t.map(ACT_ATTACK, ACT_GUARD | ACT_ATTACK, 0);  // attacking with guard still held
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
        gp::Mapped m = t.map(key, ACT_GUARD | key, 0);
        CHECK(t.p.lock_on && m.held == (ACT_GUARD | key));
        t.update(2);
        CHECK(t.p.win_open && t.c.value == 1);
    }
    CHECK(!logged("another action"));
}

static void an_attack_after_letting_go_gets_the_release_so_the_guard_stays_down() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    t.next(), t.map(0, 0, ACT_GUARD), t.update(2);  // let go while forced
    t.next();
    gp::Mapped m = t.map(ACT_ATTACK, ACT_ATTACK, 0);
    CHECK(m.held == ACT_ATTACK && m.released == ACT_GUARD);
    CHECK(!t.p.lock_on && !t.p.forced);
    t.update(2);
    t.next();
    m = t.map(0, 0, 0);
    CHECK(m.held == 0 && m.released == 0);  // nothing holds guard afterwards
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

static void letting_go_without_guard_recovery_keeps_the_window() {
    Sim t;
    t.s.lock = false;
    t.press_and_raise();
    t.next(), t.map(0, 0, ACT_GUARD), t.update(0);  // the guard comes down: not held, not forced
    CHECK(t.p.win_open && t.c.value == 1 && logged("guard let go at 16 ms"));
    CHECK(!t.p.lock_on);
}

static void guard_recovery_off_never_changes_the_input() {
    Sim t;
    t.s.lock = false;
    t.press_and_raise();
    t.next();
    gp::Mapped m = t.map(0, 0, ACT_GUARD);
    CHECK(m.held == 0 && m.released == ACT_GUARD && !t.p.forced);
}

static void a_raise_during_an_open_window_opens_no_second_one() {
    Sim t;
    t.s.lock = false;
    t.press_and_raise();
    t.next(), t.map(0, 0, ACT_GUARD), t.update(0);
    t.next(), t.press_and_raise();
    CHECK(t.c.raised == 1 && t.c.value == 1 && t.p.win_open);
}

static void guard_recovery_restarts_only_300_ms_after_it_started() {
    gp::Player p = {};
    CHECK(gp::lock_start(p, 1000000, ACT_GUARD, true));
    CHECK(!gp::lock_start(p, 1299999, ACT_GUARD, true) && p.lock_start == 1000000);
    CHECK(gp::lock_start(p, 1300000, ACT_GUARD, true) && p.lock_until == 1300000 + gp::LOCK_US);
    gp::Player off = {};
    CHECK(!gp::lock_start(off, 1000000, ACT_GUARD, false) && !off.lock_on);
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
    t.s.extended = true;
    t.press_and_raise();
    CHECK(t.p.win_len == 233333);
}

// a shield in the right hand, or held in both hands, guards with the right hand's action.
// a frame on which the player raises such a guard: the stance rises with the right hand's action pressed and held.
static void right_hand_rise(Sim &t) { t.map(ACT_RIGHT, ACT_RIGHT, 0), t.update(2, 45340010); }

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
    gp::Mapped m = t.map(0, 0, ACT_RIGHT);  // let go: the game doesn't see it, and guard is left alone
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
    while (t.now + FRAME < rise + gp::LOCK_US) {
        t.next();
        gp::Mapped m = t.map(0, 0, 0);
        CHECK(m.held == ACT_RIGHT && m.released == 0);
        t.update(2, 45340010);
    }
    t.next();
    gp::Mapped m = t.map(0, 0, 0);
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
    gp::Mapped m = t.map(ACT_RIGHT, ACT_RIGHT, 0);
    CHECK(m.pressed == 0 && m.held == ACT_RIGHT);
    t.update(2, 45340010);
    CHECK(t.p.win_open && t.p.lock_on);
}

static void the_guard_action_pressed_during_a_right_hand_guard_is_another_action() {
    Sim t;
    right_hand_rise(t);
    t.next(), t.map(0, ACT_RIGHT, 0), t.update(2, 45340010);
    t.next(), t.map(0, 0, ACT_RIGHT), t.update(2, 45340010);  // let go: guard recovery holds the right hand's action
    t.next();
    gp::Mapped m = t.map(ACT_GUARD, ACT_GUARD, 0);  // the left hand's attack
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
    gp::Mapped m = t.map(0, 0, ACT_RIGHT);  // let go before the next update: the game sees it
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

static void recovery_moved_to_the_other_action_releases_the_first() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, 0, ACT_GUARD), t.update(2);  // let go: guard recovery holds guard
    t.next(gp::RELOCK_US);
    CHECK(gp::lock_start(t.p, t.now, ACT_RIGHT, true));
    gp::Mapped m = t.map(0, 0, 0);
    CHECK(m.held == ACT_RIGHT && m.released == ACT_GUARD);
}

static void a_new_character_forgets_the_window_and_the_lock() {
    Sim t;
    t.press_and_raise();
    t.next(), t.map(0, ACT_GUARD, 0), t.update(2);  // guard recovery forcing guard
    gp::new_character(t.p);
    CHECK(!t.p.win_open && !t.p.lock_on);
    t.next();
    gp::Mapped m = t.map(0, 0, 0);
    CHECK(m.released == 0);  // no release edge carried over from the old character
}

static void a_new_character_forgets_the_old_ones_input() {
    Sim t;
    t.map(0, ACT_RIGHT, 0);  // the old character's last mapping, holding the right hand's action
    gp::new_character(t.p);
    t.update(2, 45340010);  // the new character's guard comes up before any of its mappings is seen
    t.next(), t.update(2, 45340010);
    CHECK(t.p.held == 0 && t.p.lock_act != ACT_RIGHT && !logged("right-hand"));
}

static void a_new_character_forgets_a_pending_rise() {
    Sim t;
    t.map(0, 0, 0), t.update(2);
    CHECK(t.p.rise_pending);
    gp::new_character(t.p);
    t.next(), t.map(0, 0, 0), t.update(2);
    CHECK(!t.p.win_open && !t.p.lock_on && t.c.raised == 0);
}

// ---- A hit inside the window --------------------------------------------------------------------------------------

// a full hit the game's hit check found while Guard Parry's window held the parry counter, 150 ms into the window
static gp::Hit window_hit(bool guard_up) {
    gp::Hit h = {};
    h.result = game::RESULT_HIT, h.ours = true, h.guard_up = guard_up, h.into = 150000;
    return h;
}

// ---- Plus and minus: the window ------------------------------------------------------------------------------------

static void plus_raises_and_lowers_the_parry_counter_as_normal_does() {
    Sim t;
    t.s.mode = gp::Mode::plus;
    t.press_and_raise();
    CHECK(t.p.win_open && t.p.win_raised && t.c.value == 1 && t.c.marked == 1);
    for (int i = 0; i < 10; i++) t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(!t.p.win_open && t.c.value == 0 && t.c.lowered == 1);
}

static void minus_opens_and_closes_its_window_without_the_parry_counter() {
    Sim t;
    t.s.mode = gp::Mode::minus;
    t.press_and_raise();
    CHECK(t.p.win_open && !t.p.win_raised && t.c.value == 0 && t.c.raised == 0 && t.c.marked == 1);
    CHECK(logged("window open, 4 frames (45320010), no parry (mode=minus)"));
    for (int i = 0; i < 10; i++) t.next(), t.map(0, ACT_GUARD, 0), t.update(2);
    CHECK(!t.p.win_open && t.c.lowered == 0);
    CHECK(logged("window closed at ") && !logged("parry counter"));
}

static void minus_still_opens_no_window_for_a_greatshield_in_standard() {
    Sim t;
    t.s.mode = gp::Mode::minus;
    t.press_and_raise(46320010);
    CHECK(!t.p.win_open && t.c.marked == 0);
}

// the game's guard check, standing in: what it answers, and how often it was asked
struct FakeGuard {
    bool takes = true;
    int asked = 0;
    bool operator()() { return asked++, takes; }
};

static void a_hit_in_the_window_is_blocked_once_the_guard_is_up_and_takes_it() {
    FakeGuard g;
    CHECK(gp::window_hit(window_hit(true), [&] { return g(); }) == game::RESULT_BLOCKED);
    CHECK(g.asked == 1);
    CHECK(logged("  hit at 150 ms not parried: blocked by the guard"));
}

static void a_hit_in_the_window_before_the_guard_is_up_stays_a_hit() {
    FakeGuard g;
    CHECK(gp::window_hit(window_hit(false), [&] { return g(); }) == game::RESULT_HIT);
    CHECK(g.asked == 0);
    CHECK(logged("  hit at 150 ms not parried: the guard isn't up yet"));
}

static void a_hit_in_the_window_the_guard_doesnt_take_stays_a_hit() {
    FakeGuard g;
    g.takes = false;
    CHECK(gp::window_hit(window_hit(true), [&] { return g(); }) == game::RESULT_HIT);
    CHECK(g.asked == 1);
    CHECK(logged("  hit at 150 ms not parried: the guard doesn't take it"));
}

static void the_forced_guard_blocks_a_hit_in_the_window_before_the_guard_is_up() {
    FakeGuard g;
    gp::Hit h = window_hit(false);
    h.forced = true;
    CHECK(gp::window_hit(h, [&] { return g(); }) == game::RESULT_BLOCKED);
    CHECK(g.asked == 0);
}

static void a_hit_with_the_games_own_parry_up_is_left_as_the_game_found_it() {
    FakeGuard g;
    gp::Hit h = window_hit(true);
    h.ours = false;
    CHECK(gp::window_hit(h, [&] { return g(); }) == game::RESULT_HIT);
    CHECK(g.asked == 0);
    CHECK(g_log_n == 0);
}

static void a_parry_or_a_block_in_the_window_is_left_as_the_game_found_it() {
    FakeGuard g;
    gp::Hit h = window_hit(true);
    h.result = 5;
    CHECK(gp::window_hit(h, [&] { return g(); }) == 5);
    h.result = game::RESULT_BLOCKED;
    CHECK(gp::window_hit(h, [&] { return g(); }) == game::RESULT_BLOCKED);
    CHECK(g.asked == 0);
    CHECK(g_log_n == 0);
}

// the game's objects for one hit on the local player, made up in memory: the damage controller, the character, its
// state and guard objects, the attack record and the hit. as set up, a full hit 150 ms into the window, with the
// counter up for the window only and the guard up.
struct FakeHit {
    uint8_t *mem;
    uint64_t self, chr, state, guard, rec, attack, hit;
    uint32_t result[2] = {game::RESULT_HIT, 0x77};
    gp::Window w;
    FakeHit() {
        mem = (uint8_t *)VirtualAlloc(nullptr, 0x8000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        uint64_t b = (uint64_t)mem;
        self = b, chr = b + 0x1000, state = b + 0x2000, guard = b + 0x3000, rec = b + 0x4000, attack = b + 0x5000,
        hit = b + 0x6000;
        q(self + game::DMG_CHR) = chr, q(chr + game::CHR_STATE) = state, q(chr + game::CHR_GUARD) = guard;
        d(state + game::STATE_PARRY) = 1, d(state + game::STATE_GUARD) = 1;
        q(rec + game::REC_ATTACK) = attack, q(hit + game::HIT_SOURCE) = 0x51515151;
        for (int i = 0; i < 16; i++) mem[hit - b + game::HIT_DIR + i] = (uint8_t)(0xa0 + i);
        w = {chr, state, true, 10000000, gp::Mode::standard};
    }
    ~FakeHit() { VirtualFree(mem, 0, MEM_RELEASE); }
    uint64_t &q(uint64_t a) { return *(uint64_t *)a; }
    uint32_t &d(uint64_t a) { return *(uint32_t *)a; }
    void run(gp::GuardCheck g);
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

void FakeHit::run(gp::GuardCheck g) {
    g_guard = {};
    g_guard.takes = true;
    gp::fix_hit((void *)self, result, (const void *)rec, (const void *)hit, w, 10150000, g);
}

static void the_hook_blocks_a_full_hit_in_the_window_and_gives_the_guard_check_the_games_arguments() {
    FakeHit f;
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_BLOCKED && f.result[1] == 0x77);
    CHECK(g_guard.calls == 1 && g_guard.self == f.self && g_guard.attack == f.attack && g_guard.source == 0x51515151);
    CHECK(g_guard.dir[0] == 0xa0 && g_guard.dir[15] == 0xaf && g_guard.aligned);
    CHECK(logged("  hit at 150 ms not parried: blocked by the guard"));
}

static void the_hook_leaves_another_characters_hit_alone() {
    FakeHit f;
    f.q(f.self + game::DMG_CHR) = f.chr + 0x800;
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hook_leaves_a_hit_alone_once_the_window_is_closed() {
    FakeHit f;
    f.w.open = false;
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hook_leaves_a_hit_alone_on_a_state_object_the_window_didnt_raise() {
    FakeHit f;
    f.w.state = f.state + 0x800;
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hook_leaves_a_hit_alone_while_the_games_own_parry_is_up_too() {
    FakeHit f;
    f.d(f.state + game::STATE_PARRY) = 2;
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hooks_forced_guard_blocks_only_a_hit_it_blocks() {
    FakeHit a, b;
    a.d(a.state + game::STATE_GUARD) = 0, a.d(a.guard + game::GUARD_FLAGS) = game::GUARD_FORCED;
    a.run(fake_guard);
    CHECK(a.result[0] == game::RESULT_BLOCKED && g_guard.calls == 0);
    b.d(b.state + game::STATE_GUARD) = 0, b.d(b.guard + game::GUARD_FLAGS) = game::GUARD_FORCED;
    b.mem[b.hit - (uint64_t)b.mem + game::HIT_UNFORCED] = 1;
    b.run(fake_guard);
    CHECK(b.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void the_hook_asks_the_guard_check_only_about_an_attack_it_has() {
    FakeHit a, b;
    a.q(a.rec + game::REC_ATTACK) = 0;
    a.run(fake_guard);
    CHECK(a.result[0] == game::RESULT_HIT && g_guard.calls == 0);
    b.q(b.rec + game::REC_ATTACK) = 0;
    b.d(b.state + game::STATE_GUARD) = 0, b.d(b.guard + game::GUARD_FLAGS) = game::GUARD_FORCED;
    b.run(fake_guard);
    CHECK(b.result[0] == game::RESULT_BLOCKED && g_guard.calls == 0);
}

static void the_hook_leaves_a_hit_alone_if_it_cant_read_the_hit() {
    FakeHit f;
    f.hit = 0x100;
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
    FakeHit g;
    g.q(g.chr + game::CHR_GUARD) = 0;
    g.run(fake_guard);
    CHECK(g.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

// ---- Plus and minus: the hit check ---------------------------------------------------------------------------------

static void plus_blocks_a_hit_in_the_window_before_the_guard_is_up_if_the_guard_takes_it() {
    FakeGuard g;
    gp::Hit h = window_hit(false);
    h.mode = gp::Mode::plus;
    CHECK(gp::window_hit(h, [&] { return g(); }) == game::RESULT_BLOCKED);
    CHECK(g.asked == 1);
    CHECK(logged("  hit at 150 ms not parried: blocked by the window, before the guard is up"));
}

static void plus_leaves_a_hit_the_guard_doesnt_take_a_hit() {
    FakeGuard g;
    g.takes = false;
    gp::Hit h = window_hit(false);
    h.mode = gp::Mode::plus;
    CHECK(gp::window_hit(h, [&] { return g(); }) == game::RESULT_HIT);
    CHECK(g.asked == 1);
}

static void minus_hook_blocks_a_full_hit_with_the_parry_counter_down() {
    FakeHit f;
    f.d(f.state + game::STATE_PARRY) = 0, f.d(f.state + game::STATE_GUARD) = 0;
    f.w.mode = gp::Mode::minus;
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_BLOCKED && g_guard.calls == 1);
}

static void minus_hook_leaves_a_hit_alone_while_the_games_own_parry_is_up() {
    FakeHit f;
    f.w.mode = gp::Mode::minus;  // the counter is 1: the game's own parry, since minus raised none
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

static void normal_hook_still_needs_the_guard_up() {
    FakeHit f;
    f.d(f.state + game::STATE_GUARD) = 0;
    f.run(fake_guard);
    CHECK(f.result[0] == game::RESULT_HIT && g_guard.calls == 0);
}

// ---- Plus and minus: the damage --------------------------------------------------------------------------------------

static void window_hp_takes_no_physical_and_a_quarter_of_each_element() {
    float d[6] = {60, 40, 0, 0, 0, 0};
    CHECK(gp::window_hp(d, 100) == 10);
    float e[6] = {0, 10, 10, 10, 10, 0};
    CHECK(gp::window_hp(e, 80) == 20);  // the game's own multiplier (2 here) carries over
    float p[6] = {50, 0, 0, 0, 0, 0};
    CHECK(gp::window_hp(p, 50) == 0);
}

static void window_hp_keeps_the_fixed_part() {
    float d[6] = {50, 0, 0, 0, 0, 7};
    CHECK(gp::window_hp(d, 57) == 7);
}

static void window_hp_leaves_a_total_it_cant_split() {
    float none[6] = {0, 0, 0, 0, 0, 0};
    CHECK(gp::window_hp(none, 12) == 12);
    float only_fixed[6] = {10, 0, 0, 0, 0, 30};
    CHECK(gp::window_hp(only_fixed, 30) == 30);
}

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
        w.mode = gp::Mode::plus;
    }
    bool soften() {
        return gp::soften((void *)self, (uint8_t *)res, (const void *)ctx, (const void *)react, w, 10150000);
    }
    int32_t hp() { return *(int32_t *)(res + game::RES_HP); }
    float stamina() { return *(float *)(res + game::RES_STAMINA); }
};

static void soften_takes_the_physical_and_the_stamina_off_a_blocked_hit_in_the_window() {
    FakeDamage f;
    CHECK(f.soften() && f.hp() == 10 && f.stamina() == 0.0f);
    CHECK(logged("  blocked at 150 ms in the window: HP damage 100 > 10, stamina damage 96 > 0"));
    FakeDamage m;
    m.w.mode = gp::Mode::minus;
    CHECK(m.soften() && m.hp() == 10);
}

static void soften_leaves_a_hit_that_isnt_a_block_in_a_plus_or_minus_window() {
    FakeDamage hit, standard, closed, other, state, kill, unreadable;
    hit.d(hit.react + game::REACT_RESULT) = game::RESULT_HIT;
    standard.w.mode = gp::Mode::standard;
    closed.w.open = false;
    other.q(other.self + game::DMG_CHR) = other.chr + 0x800;
    state.w.state = state.state + 0x800;
    kill.mem[kill.data - (uint64_t)kill.mem + game::ATTACK_KILL] = 1;
    unreadable.q(unreadable.ctx + game::CTX_ATTACK) = 0x100;
    FakeDamage *all[] = {&hit, &standard, &closed, &other, &state, &kill, &unreadable};
    for (FakeDamage *f : all) CHECK(!f->soften() && f->hp() == 100 && f->stamina() == 96.75f);
}

// ---- The build checks --------------------------------------------------------------------------------------------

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

// the exe mapped as Windows maps it, at an address of its own: its headers and sections at their RVAs, and its base
// relocations applied, so a pointer in its data (the vtable slot) holds the address it would at run time
static uint8_t *map_exe(const wchar_t *path, size_t *size) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    DWORD n = GetFileSize(f, nullptr), got = 0;
    uint8_t *file = (uint8_t *)VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    bool ok = file && ReadFile(f, file, n, &got, nullptr) && got == n;
    CloseHandle(f);
    if (!ok) return nullptr;
    auto *nt = (IMAGE_NT_HEADERS64 *)(file + *(uint32_t *)(file + 0x3c));
    *size = nt->OptionalHeader.SizeOfImage;
    uint8_t *img = (uint8_t *)VirtualAlloc(nullptr, *size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    memcpy(img, file, nt->OptionalHeader.SizeOfHeaders);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        memcpy(img + sec[i].VirtualAddress, file + sec[i].PointerToRawData,
               sec[i].SizeOfRawData < sec[i].Misc.VirtualSize ? sec[i].SizeOfRawData : sec[i].Misc.VirtualSize);
    int64_t delta = (int64_t)((uint64_t)img - nt->OptionalHeader.ImageBase);
    IMAGE_DATA_DIRECTORY rd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    for (uint8_t *b = img + rd.VirtualAddress; b < img + rd.VirtualAddress + rd.Size;) {
        auto *blk = (IMAGE_BASE_RELOCATION *)b;
        if (!blk->SizeOfBlock) break;
        auto *e = (uint16_t *)(blk + 1);
        for (size_t i = 0; i < (blk->SizeOfBlock - sizeof *blk) / 2; i++)
            if (e[i] >> 12 == IMAGE_REL_BASED_DIR64) *(int64_t *)(img + blk->VirtualAddress + (e[i] & 0xfff)) += delta;
        b += blk->SizeOfBlock;
    }
    VirtualFree(file, 0, MEM_RELEASE);
    return img;
}

static void the_checks_pass_on_the_real_game() {
    if (!g_exe) return skip("no --exe given");
    size_t size = 0;
    uint8_t *img = map_exe(g_exe, &size);
    CHECK(img != nullptr);
    if (!img) return;
    CHECK(modkit::pe_timestamp(img) == game::EXPECT_TIMESTAMP);
    CHECK(game::matches(img));
    CHECK(game::damage_matches(img));
    VirtualFree(img, 0, MEM_RELEASE);
}

// ---- The built DLL -----------------------------------------------------------------------------------------------

// load the DLL from a folder of its own holding the settings given (none if ini is null), in a child process of this
// program, and read back its log. the child waits half a second for the DLL's start-up thread, then exits.
// @return the child's exit status (0: it loaded the DLL and found DirectInput8Create), or -1 if it couldn't run;
//         *exists says whether the DLL wrote a log file at all
static int load_dll(const char *name, const char *ini, char *log, size_t size, bool *exists) {
    wchar_t self[MAX_PATH], dir[MAX_PATH], path[MAX_PATH], cmd[3 * MAX_PATH];
    log[0] = 0;
    *exists = false;
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    GetTempPathW(MAX_PATH, path);
    _snwprintf(dir, MAX_PATH, L"%lsgp_test_%hs_%lu", path, name, GetCurrentProcessId());
    CreateDirectoryW(dir, nullptr);
    _snwprintf(path, MAX_PATH, L"%ls\\DS2_GuardParry.dll", dir);
    if (!CopyFileW(g_dll, path, FALSE)) return -1;
    _snwprintf(path, MAX_PATH, L"%ls\\DS2_GuardParry.ini", dir);
    DeleteFileW(path);
    if (ini) {
        HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD w;
        WriteFile(f, ini, (DWORD)strlen(ini), &w, nullptr);
        CloseHandle(f);
    }
    _snwprintf(path, MAX_PATH, L"%ls\\DS2_GuardParry.log", dir);
    DeleteFileW(path);
    _snwprintf(cmd, 3 * MAX_PATH, L"\"%ls\" --host \"%ls\"", self, dir);
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return -1;
    DWORD status = (DWORD)-1;
    if (WaitForSingleObject(pi.hProcess, 10000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &status);
    CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD got = 0;
        *exists = true;
        ReadFile(f, log, (DWORD)size - 1, &got, nullptr);
        log[got] = 0;
        CloseHandle(f);
    }
    return (int)status;
}

static int host(const wchar_t *dir) {
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%ls\\DS2_GuardParry.dll", dir);
    HMODULE m = LoadLibraryW(path);
    if (!m) return 2;
    if (!GetProcAddress(m, "DirectInput8Create")) return 3;
    Sleep(500);
    return 0;
}

static void the_dll_logs_its_settings_and_changes_nothing_in_another_program() {
    char log[4096];
    bool exists;
    const char *ini = "[main]\r\nparry_window=extended\r\nlock=0\r\nlog=2\r\n";
    CHECK(load_dll("settings", ini, log, sizeof log, &exists) == 0);
    CHECK(strstr(log, "Guard Parry 1.1 for DS2 SotFS: game timestamp ") != nullptr);
    CHECK(strstr(log, "parry_window=extended lock=0 mode=standard log=2\n") != nullptr);
    CHECK(strstr(log, "not the supported game version (timestamp 6322ef1d); nothing changed\n") != nullptr);
}

// the settings file the release ships (DS2_GuardParry.ini in the project), read by the DLL as written
static void the_shipped_settings_file_reads_as_the_defaults() {
    if (!g_ini) return skip("no --ini given");
    static char ini[4096];
    HANDLE f = CreateFileW(g_ini, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    DWORD got = 0;
    CHECK(f != INVALID_HANDLE_VALUE && ReadFile(f, ini, sizeof ini - 1, &got, nullptr) && got > 0);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    ini[got] = 0;
    char log[4096];
    bool exists;
    CHECK(load_dll("shipped", ini, log, sizeof log, &exists) == 0 && exists);
    CHECK(strstr(log, "parry_window=standard lock=1 mode=standard log=1\n") != nullptr);
    CHECK(strstr(log, "isn't standard or extended") == nullptr && strstr(log, "isn't standard, plus or minus") == nullptr);
}

static void the_dll_uses_its_defaults_without_a_settings_file() {
    char log[4096];
    bool exists;
    CHECK(load_dll("defaults", nullptr, log, sizeof log, &exists) == 0);
    CHECK(strstr(log, "parry_window=standard lock=1 mode=standard log=1\n") != nullptr);
    CHECK(strstr(log, "isn't standard or extended") == nullptr);
}

static void the_dll_warns_about_a_parry_window_value_it_doesnt_know() {
    char log[4096];
    bool exists;
    CHECK(load_dll("badwindows", "[main]\r\nparry_window=wide\r\n", log, sizeof log, &exists) == 0);
    CHECK(strstr(log, "parry_window=standard lock=1 mode=standard log=1\n") != nullptr);
    CHECK(strstr(log, "parry_window=wide isn't standard or extended; using standard\n") != nullptr);
}

static void the_dll_writes_no_log_with_log_0() {
    char log[4096];
    bool exists;
    CHECK(load_dll("nolog", "[main]\r\nlog=0\r\n", log, sizeof log, &exists) == 0);
    CHECK(!exists);
}

static void the_dll_warns_about_an_empty_parry_window_value() {
    char log[4096];
    bool exists;
    CHECK(load_dll("emptywindows", "[main]\r\nparry_window=\r\n", log, sizeof log, &exists) == 0);
    CHECK(strstr(log, "parry_window= isn't standard or extended; using standard\n") != nullptr);
}

static void the_dll_reads_mode_and_warns_about_a_mode_it_doesnt_know() {
    char log[4096];
    bool exists;
    CHECK(load_dll("modeplus", "[main]\r\nmode=plus\r\n", log, sizeof log, &exists) == 0);
    CHECK(strstr(log, "parry_window=standard lock=1 mode=plus log=1\n") != nullptr);
    CHECK(load_dll("modebad", "[main]\r\nmode=both\r\n", log, sizeof log, &exists) == 0);
    CHECK(strstr(log, "mode=standard log=1\n") != nullptr);
    CHECK(strstr(log, "mode=both isn't standard, plus or minus; using standard\n") != nullptr);
}

// ---- Running -----------------------------------------------------------------------------------------------------

struct Case {
    const char *name;
    void (*fn)();
};
#define CASE(f) {#f, f}

static const Case CASES[] = {
    CASE(raise_frames_follow_the_raise_family_in_standard),
    CASE(raise_frames_are_7_for_every_raise_in_extended),
    CASE(raise_frames_reject_an_animation_that_isnt_a_raise),
    CASE(a_raise_with_guard_opens_the_window_and_starts_guard_recovery),
    CASE(the_window_closes_on_the_update_nearest_its_length),
    CASE(the_window_closes_up_to_half_a_frame_early_rather_than_a_frame_late),
    CASE(a_late_update_closes_the_window_late),
    CASE(a_tap_keeps_the_full_window_and_the_guard_up),
    CASE(guard_recovery_hands_back_the_release_when_it_ends),
    CASE(a_second_press_while_forced_is_hidden),
    CASE(another_action_lets_go_of_the_lock_and_closes_the_window),
    CASE(a_movement_key_neither_lets_go_of_the_lock_nor_closes_the_window),
    CASE(an_attack_after_letting_go_gets_the_release_so_the_guard_stays_down),
    CASE(a_guard_break_closes_the_window_and_ends_guard_recovery),
    CASE(a_stance_drop_with_guard_only_forced_is_taken_over),
    CASE(another_action_from_any_mapping_since_the_last_update_counts),
    CASE(letting_go_without_guard_recovery_keeps_the_window),
    CASE(guard_recovery_off_never_changes_the_input),
    CASE(a_raise_during_an_open_window_opens_no_second_one),
    CASE(guard_recovery_restarts_only_300_ms_after_it_started),
    CASE(the_games_one_frame_twitch_gets_no_window_and_no_lock),
    CASE(a_rise_without_guard_that_stays_up_counts_from_the_rise),
    CASE(a_raise_with_another_action_pressed_opens_and_closes_at_once_with_no_lock),
    CASE(a_rise_in_an_attacks_frame_without_guard_gets_a_window_but_no_lock),
    CASE(another_action_in_the_guard_press_frame_counts_as_part_of_it),
    CASE(a_greatshield_gets_no_window_but_still_guard_recovery),
    CASE(an_unknown_guard_animation_gets_no_window_but_still_guard_recovery),
    CASE(a_counter_that_cant_be_read_opens_no_window),
    CASE(a_window_whose_counter_cant_be_lowered_is_forgotten_not_retried),
    CASE(extended_gives_a_medium_shield_7_frames),
    CASE(a_right_hand_raise_counts_from_the_rise_and_recovery_holds_the_right_hands_action),
    CASE(right_hand_recovery_hands_back_the_right_hands_release_when_it_ends),
    CASE(a_second_right_hand_press_while_forced_is_hidden_and_keeps_the_window),
    CASE(the_guard_action_pressed_during_a_right_hand_guard_is_another_action),
    CASE(a_right_hand_rise_for_one_frame_only_gets_no_window_and_no_lock),
    CASE(a_right_hand_guard_held_from_before_the_rise_counts_too),
    CASE(a_right_hand_tap_let_go_before_the_raise_is_confirmed_gets_a_window_but_no_lock),
    CASE(another_action_with_a_right_hand_rise_closes_its_window_at_once),
    CASE(a_raise_with_the_other_hand_closes_the_open_window),
    CASE(a_raise_with_both_hands_actions_is_the_guard_actions),
    CASE(recovery_moved_to_the_other_action_releases_the_first),
    CASE(a_new_character_forgets_the_window_and_the_lock),
    CASE(a_new_character_forgets_the_old_ones_input),
    CASE(a_new_character_forgets_a_pending_rise),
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
    CASE(window_hp_takes_no_physical_and_a_quarter_of_each_element),
    CASE(window_hp_keeps_the_fixed_part),
    CASE(window_hp_leaves_a_total_it_cant_split),
    CASE(soften_takes_the_physical_and_the_stamina_off_a_blocked_hit_in_the_window),
    CASE(soften_leaves_a_hit_that_isnt_a_block_in_a_plus_or_minus_window),
    CASE(the_checks_pass_on_a_made_up_image_of_the_game),
    CASE(the_checks_fail_if_another_mod_hooked_the_update_slot),
    CASE(the_checks_fail_if_another_mod_hooked_the_hit_check),
    CASE(the_checks_fail_if_the_guard_check_slot_holds_another_function),
    CASE(the_checks_fail_if_the_mapping_call_goes_elsewhere),
    CASE(the_checks_fail_if_the_hooked_code_differs),
    CASE(the_checks_fail_if_the_hit_check_or_the_guard_check_differs),
    CASE(the_damage_checks_pass_on_a_made_up_image_and_fail_if_it_differs),
    CASE(the_checks_pass_on_the_real_game),
    CASE(the_dll_logs_its_settings_and_changes_nothing_in_another_program),
    CASE(the_shipped_settings_file_reads_as_the_defaults),
    CASE(the_dll_uses_its_defaults_without_a_settings_file),
    CASE(the_dll_warns_about_a_parry_window_value_it_doesnt_know),
    CASE(the_dll_writes_no_log_with_log_0),
    CASE(the_dll_warns_about_an_empty_parry_window_value),
    CASE(the_dll_reads_mode_and_warns_about_a_mode_it_doesnt_know),
};

int main() {
    int argc;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc == 3 && !wcscmp(argv[1], L"--host")) return host(argv[2]);
    static char names[96][96];
    int named = 0;
    for (int i = 1; i < argc; i++) {
        if (!wcscmp(argv[i], L"--dll") && i + 1 < argc) g_dll = argv[++i];
        else if (!wcscmp(argv[i], L"--exe") && i + 1 < argc) g_exe = argv[++i];
        else if (!wcscmp(argv[i], L"--ini") && i + 1 < argc) g_ini = argv[++i];
        else if (named < 96) snprintf(names[named++], sizeof names[0], "%ls", argv[i]);
    }
    modkit::log::Options o;
    o.level = 2;
    o.max_lines = 0;
    o.output = {capture, nullptr};
    modkit::log::open(o);
    int run = 0, cases_failed = 0;
    for (const Case &c : CASES) {
        bool want = !named;
        for (int i = 0; i < named; i++) want |= !strcmp(names[i], c.name);
        if (!want) continue;
        if (!g_dll && !strncmp(c.name, "the_dll_", 8)) {
            printf("skip  %s: no --dll given\n", c.name);
            continue;
        }
        g_case = c.name, g_case_failed = false, g_skipped = false, g_log_n = 0, g_log[0] = 0;
        c.fn();
        run++;
        if (g_case_failed) cases_failed++;
        if (g_case_failed && g_log_n) printf("      what the rules logged:\n%s", g_log);
        else if (!g_skipped) printf("ok    %s\n", c.name);
    }
    printf("%d cases, %d checks, %d failed\n", run, g_checks, cases_failed);
    return cases_failed || !run ? 1 : 0;
}
