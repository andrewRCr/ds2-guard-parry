// SPDX-License-Identifier: MIT

// main.cpp: Guard Parry for Dark Souls II: Scholar of the First Sin: the DLL's start-up and its hooks
//
// two things, for the player's own character only, and only on the game build in game.h (on any other, nothing is
// changed). no game files are replaced.
//
// 1. the parry window. on the frame the player's guard stance goes up (set in PlayerActionCtrl's update), the game has
//    already chosen the guard animation: its ID is the character's guard ID, which the game also splits into the
//    guard-animation inputs GuardID_Category and GuardID_Number, and it names the raise animation that plays. the
//    window is the game's own parry counter, raised on that frame for the raise animation's frames and lowered once
//    they have passed in real time (rules.h). while that counter is up, the game's hit check tries only the parry,
//    so a full hit that met the parry only because of the window is given the game's own guard checks instead
//    (hit.h, through PlayerDamageActionCtrl's hit check).
//
// 2. guard recovery (lock=1): for 533 ms after the player raises their guard, the action that raised it reads as held
//    (the game's guard action, or the right hand's action for a shield in the right hand or held in both hands), so
//    letting go of block early doesn't lower the guard until then. it is forced in the player's mapped actions, after
//    the key config (controller and keyboard alike, any binding), the moment the pad manipulator maps the frame's
//    input, so all the game's input handling that frame sees it.
//
// 3. mode=plus and minus. the window also guards: a hit in it that the guard check takes is blocked even before the
//    game's guard is up (hit.h), and a blocked hit takes none of its physical damage, a quarter of its elemental
//    damage and no stamina (effects.h, through PlayerDamageActionCtrl's damage record). minus raises no parry counter,
//    so the window doesn't parry.
//
// Mod Engine loads it through its chainDInput8DLLPath setting, so it is also a dinput8 proxy: DirectInput8Create
// forwards to the system dinput8.dll. its settings and log are DS2_GuardParry.ini and DS2_GuardParry.log beside it,
// whatever the DLL itself is called. game memory is read through modkit::read, so a bad pointer fails the read instead
// of the game.

#define WIN32_LEAN_AND_MEAN
#include "features/effects.h"
#include "core/game.h"
#include "features/hit.h"
#include "arc-modkit/check.h"
#include "arc-modkit/hook.h"
#include "arc-modkit/ini.h"
#include "arc-modkit/log.h"
#include "arc-modkit/mem.h"
#include "arc-modkit/patch.h"
#include "core/rules.h"

#include <windows.h>
#include <stdint.h>
#include <wchar.h>

#define VERSION "1.1"

namespace {

using PlayerUpdate = void (*)(void *self, float *dt);
using MapInput = void (*)(void *mapped, void *device, void *config);
using HitResult = void (*)(void *self, uint32_t *result, uint64_t a3, uint64_t a4, void *rec, void *hit);
using Damage = uint64_t (*)(void *self, uint8_t *res, void *ctx, uint64_t a4, void *react, void *numbers);
using DI8Create = HRESULT(WINAPI *)(HINSTANCE, DWORD, REFIID, LPVOID *, void *);

HMODULE g_self;
LARGE_INTEGER g_qpf;
uint64_t g_base;
gp::Settings g_settings;
PlayerUpdate o_player_update;
MapInput o_map;
HitResult o_hit_result;
Damage o_damage;
gp::GuardCheck g_guard_check;

// the local player (game thread): the character, its rules state, and the state object whose parry counter the open
// window raised
uint64_t g_local_chr;
gp::Player g_player;
uint64_t g_win_chr, g_win_b8;

uint64_t now_us() {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (uint64_t)(c.QuadPart / g_qpf.QuadPart) * 1000000ull +
           (uint64_t)(c.QuadPart % g_qpf.QuadPart) * 1000000ull / (uint64_t)g_qpf.QuadPart;
}

// a failed read gives 0, which every caller treats as "not there"
uint64_t rq(uint64_t a) {
    uint64_t v;
    modkit::read((const void *)a, &v);
    return v;
}
uint32_t rdw(uint64_t a) {
    uint32_t v;
    modkit::read((const void *)a, &v);
    return v;
}
void write32(uint64_t a, uint32_t v) { *(volatile uint32_t *)a = v; }

// the parry counter of this update's character, for the rules
struct Counter {
    uint64_t chr, b8;  // this update's character and its state object

    bool mark() {
        g_win_chr = chr, g_win_b8 = b8;
        return chr && b8;
    }

    bool raise(uint32_t &before, uint32_t &after) {
        if (!modkit::read((const void *)(b8 + game::STATE_PARRY), &before)) return false;
        write32(b8 + game::STATE_PARRY, before + 1);
        after = rdw(b8 + game::STATE_PARRY);
        return true;
    }

    // only on the state object the window raised, still in place: after a load the old one is freed memory
    void lower(uint32_t &before, uint32_t &after) {
        if (rq(g_win_chr + game::CHR_STATE) == g_win_b8 &&
            modkit::read((const void *)(g_win_b8 + game::STATE_PARRY), &before) && before) {
            write32(g_win_b8 + game::STATE_PARRY, before - 1);
            after = rdw(g_win_b8 + game::STATE_PARRY);
        }
    }
};

// PlayerActionCtrl::Update, for every character each frame
void h_player_update(void *self, float *dt) {
    uint64_t chr = rq((uint64_t)self + game::CTRL_CHR);
    uint64_t b8 = rq(chr + game::CHR_STATE);
    uint32_t stance0 = rdw(b8 + game::STATE_STANCE);
    o_player_update(self, dt);
    if (!chr) return;
    // the locally controlled character is the one whose input comes from the pad manipulator
    if (rq(rq(rq(chr + game::CHR_CTRL) + game::CTRL_MANIP)) != g_base + game::RVA_PAD_MANIP_VT) return;
    if (chr != g_local_chr) {
        g_local_chr = chr;
        gp::new_character(g_player);
    }
    uint64_t guard = rq(chr + game::CHR_GUARD);
    uint32_t stance1 = rdw(b8 + game::STATE_STANCE);
    gp::Frame f = {now_us(), stance0, stance1, rdw(guard + game::GUARD_ID), rdw(guard + game::GUARD_TRACK)};
    Counter c = {chr, b8};
    gp::update(g_player, f, g_settings, c);
}

// the hit check, for each hit on a player character
void h_hit_result(void *self, uint32_t *result, uint64_t a3, uint64_t a4, void *rec, void *hit) {
    o_hit_result(self, result, a3, a4, rec, hit);
    if (!g_local_chr || g_win_chr != g_local_chr) return;
    gp::Window w = {g_win_chr, g_win_b8, g_player.win_open, g_player.win_start, g_settings.mode};
    gp::fix_hit(self, result, rec, hit, w, now_us(), g_guard_check);
}

// the damage record, for each hit on a player character (mode=plus and minus only)
uint64_t h_damage(void *self, uint8_t *res, void *ctx, uint64_t a4, void *react, void *numbers) {
    uint64_t r = o_damage(self, res, ctx, a4, react, numbers);
    if (g_local_chr && g_win_chr == g_local_chr) {
        gp::Window w = {g_win_chr, g_win_b8, g_player.win_open, g_player.win_start, g_settings.mode};
        gp::soften(self, res, ctx, react, w, now_us());
    }
    return r;
}

// the pad manipulator's one call to the mapping function: the local player's input, as the game will read it
void h_map(void *mapped, void *device, void *config) {
    o_map(mapped, device, config);
    uint64_t mp = (uint64_t)mapped;
    if (!g_local_chr || !mp ||
        rq(rq(rq(g_local_chr + game::CHR_CTRL) + game::CTRL_MANIP) + game::MANIP_MAPPED) != mp)
        return;
    gp::Mapped in;
    if (!modkit::read((const void *)(mp + game::MAPPED_PRESSED), &in.pressed) ||
        !modkit::read((const void *)(mp + game::MAPPED_HELD), &in.held) ||
        !modkit::read((const void *)(mp + game::MAPPED_RELEASED), &in.released))
        return;
    gp::Mapped out = gp::map_frame(g_player, in, now_us(), g_settings.lock);
    if (out.held != in.held) write32(mp + game::MAPPED_HELD, out.held);
    if (out.released != in.released) write32(mp + game::MAPPED_RELEASED, out.released);
    if (out.pressed != in.pressed) write32(mp + game::MAPPED_PRESSED, out.pressed);
}

// start-up, on a thread of its own so nothing runs under the loader lock
DWORD WINAPI worker(LPVOID) {
    // if the DLL's folder can't be found (a path of 1,024 characters or more), the defaults apply and there is no log,
    // rather than reading or writing somewhere else
    wchar_t dir[1024], path[1100], win[32] = L"";
    bool found = modkit::ini::module_dir(g_self, dir, 1024);
    _snwprintf(path, 1100, L"%lsDS2_GuardParry.ini", dir);
    int window = 0, mode = 0, level = 1;  // level 1: start-up and problems; 2: also every window and lock
    wchar_t mode_in[32] = L"";
    static const char *const MODES[] = {"standard", "plus", "minus"};
    if (found) {
        static const wchar_t *const WINDOWS[] = {L"standard", L"extended"};
        static const wchar_t *const MODE_NAMES[] = {L"standard", L"plus", L"minus"};
        window = modkit::ini::get_choice(path, L"main", L"parry_window", WINDOWS, 2, -1);
        GetPrivateProfileStringW(L"main", L"parry_window", L"\x01", win, 32, path);  // \x01: no parry_window= line
        g_settings.extended = window == 1;
        mode = modkit::ini::get_choice(path, L"main", L"mode", MODE_NAMES, 3, -1);
        GetPrivateProfileStringW(L"main", L"mode", L"\x01", mode_in, 32, path);
        g_settings.mode = mode > 0 ? (gp::Mode)mode : gp::Mode::standard;
        g_settings.lock = modkit::ini::get_int(path, L"main", L"lock", 1) != 0;
        level = modkit::ini::get_int(path, L"main", L"log", 1);
    }
    _snwprintf(path, 1100, L"%lsDS2_GuardParry.log", dir);
    modkit::log::Options lo;
    lo.path = path;
    lo.level = found ? level : 0;
    modkit::log::open(lo);
    QueryPerformanceFrequency(&g_qpf);
    uint8_t *base = (uint8_t *)GetModuleHandleW(nullptr);
    g_base = (uint64_t)base;
    uint32_t ts = modkit::pe_timestamp(base);
    modkit::log::line(1, "Guard Parry %s for DS2 SotFS: game timestamp %08x, parry_window=%s lock=%d mode=%s log=%d",
                      VERSION, ts, g_settings.extended ? "extended" : "standard", g_settings.lock,
                      MODES[(int)g_settings.mode], level);
    if (window < 0 && win[0] != 1)
        modkit::log::line(1, "parry_window=%ls isn't standard or extended; using standard", win);
    if (mode < 0 && mode_in[0] != 1)
        modkit::log::line(1, "mode=%ls isn't standard, plus or minus; using standard", mode_in);
    if (ts != game::EXPECT_TIMESTAMP) {
        modkit::log::line(1, "not the supported game version (timestamp %08x); nothing changed",
                          game::EXPECT_TIMESTAMP);
        return 0;
    }
    bool effects = g_settings.mode != gp::Mode::standard;
    if (!game::matches(base) || (effects && !game::damage_matches(base))) {
        modkit::log::line(1, "game code differs from the supported version; nothing changed");
        return 0;
    }
    // the input first: the windows and the lock read it
    o_map = (MapInput)(void *)(base + game::RVA_MAP);
    if (!modkit::redirect_call(base + game::RVA_MAP_CALL, (const void *)h_map)) {
        o_map = nullptr;
        modkit::log::line(1, "couldn't hook the input mapping; nothing changed");
        return 0;
    }
    // the hit check before the windows, which without it would turn some blocks into hits. both slots are swapped
    // only if they still hold the game's own functions, so another mod's hook stays in place.
    uint64_t *dmg = (uint64_t *)(base + game::RVA_PLAYER_DMG_VT);
    o_hit_result = (HitResult)(void *)(base + game::RVA_HIT_RESULT);
    g_guard_check = (gp::GuardCheck)(void *)(base + game::RVA_GUARD_CHECK);
    bool hit_ok =
        modkit::swap_slot(dmg + game::SLOT_HIT_RESULT, (const void *)h_hit_result, (const void *)o_hit_result);
    if (!hit_ok) modkit::log::line(1, "couldn't hook the hit check");
    if (hit_ok && effects) {
        o_damage = (Damage)(void *)(base + game::RVA_DAMAGE);
        hit_ok = modkit::swap_slot(dmg + game::SLOT_DAMAGE, (const void *)h_damage, (const void *)o_damage);
        if (!hit_ok) modkit::log::line(1, "couldn't hook the damage record");
    }
    uint64_t *slot = (uint64_t *)(base + game::RVA_PLAYER_ACT_VT) + game::SLOT_PLAYER_UPDATE;
    o_player_update = (PlayerUpdate)(void *)(base + game::RVA_PLAYER_UPDATE);
    bool ok = hit_ok && modkit::swap_slot(slot, (const void *)h_player_update, (const void *)o_player_update);
    modkit::log::line(1, "parry window %s; guard recovery %s", ok ? "on" : "FAILED",
                      !ok ? "FAILED" : !g_settings.lock ? "off (lock=0)" : "on");
    return 0;
}

}  // namespace

extern "C" __declspec(dllexport) HRESULT WINAPI DirectInput8Create(HINSTANCE inst, DWORD ver, REFIID riid,
                                                                   LPVOID *out, void *outer) {
    static DI8Create real;
    if (!real) {
        wchar_t sys[MAX_PATH], p[MAX_PATH], got[MAX_PATH];
        UINT ns = GetSystemDirectoryW(sys, MAX_PATH);
        _snwprintf(p, MAX_PATH, L"%ls\\dinput8.dll", sys);
        HMODULE m = LoadLibraryW(p);
        DWORD ng = m ? GetModuleFileNameW(m, got, MAX_PATH) : 0;
        // only the system's own dinput8: Mod Engine's dinput8.dll would call straight back into this function
        if (m && ng > ns && _wcsnicmp(got, sys, ns) == 0 && m != g_self)
            real = (DI8Create)(void *)GetProcAddress(m, "DirectInput8Create");
        if (!real) modkit::log::line(1, "system dinput8.dll not found");
    }
    if (!real) return E_FAIL;
    return real(inst, ver, riid, out, outer);
}

extern "C" BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = inst;
        DisableThreadLibraryCalls(inst);
        HANDLE t = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
