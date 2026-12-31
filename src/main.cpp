// SPDX-License-Identifier: MIT

// main.cpp: Guard Parry for Dark Souls II: Scholar of the First Sin: the DLL's start-up and the export Mod Engine calls
//
// the parry window (parry_window.cpp), guard recovery (guard_recovery.cpp) and, with mode=plus and minus, what a
// blocked hit takes (plus_minus.cpp), for the player's own character only. the start-up runs on a thread of its own: it
// reads the settings, checks the game's code and puts the hooks in place (install.cpp). no game files are replaced.
// log: DS2_GuardParry.log beside the DLL (log=1 or 2), rewritten at each launch.

#define WIN32_LEAN_AND_MEAN
#include "arc-modkit/check.h"
#include "arc-modkit/ini.h"
#include "arc-modkit/log.h"
#include "core/game.h"
#include "core/install.h"
#include "core/settings.h"

#include <windows.h>
#include <stdint.h>
#include <wchar.h>

#define VERSION "1.1"

namespace {

using DI8Create = HRESULT(WINAPI *)(HINSTANCE, DWORD, REFIID, LPVOID *, void *);

HMODULE g_self;

DWORD WINAPI worker(LPVOID) {
    // if the DLL's folder can't be found (a path of 1,024 characters or more), the defaults apply and there is no log,
    // rather than reading or writing somewhere else
    wchar_t dir[1024], path[1100];
    const bool found = modkit::ini::module_dir(g_self, dir, 1024);
    gp::Settings settings;
    gp::Unknown unknown;
    _snwprintf(path, 1100, L"%lsDS2_GuardParry.ini", dir);
    if (found) settings = gp::read_settings(path, &unknown);
    _snwprintf(path, 1100, L"%lsDS2_GuardParry.log", dir);
    modkit::log::Options lo;
    lo.path = path;
    lo.level = found ? settings.log : 0;
    modkit::log::open(lo);
    auto *base = (uint8_t *)GetModuleHandleW(nullptr);
    const uint32_t timestamp = modkit::pe_timestamp(base);
    modkit::log::line(1, "Guard Parry %s for DS2 SotFS: game timestamp %08x, parry_window=%s lock=%d mode=%s log=%d",
                      VERSION, timestamp, gp::name(settings.parry_window), settings.lock, gp::name(settings.mode),
                      settings.log);
    if (unknown.parry_window[0]) modkit::log::line(1, "%s", unknown.parry_window);
    if (unknown.mode[0]) modkit::log::line(1, "%s", unknown.mode);
    if (timestamp != gp::game::EXPECT_TIMESTAMP) {
        modkit::log::line(1, "not the supported game version (timestamp %08x); nothing changed",
                          gp::game::EXPECT_TIMESTAMP);
        return 0;
    }
    if (!gp::game::matches(base) || (settings.mode != gp::Mode::standard && !gp::game::damage_matches(base))) {
        modkit::log::line(1, "game code differs from the supported version; nothing changed");
        return 0;
    }
    const char *failed = gp::install(gp::game::locate(base), settings);
    if (failed) modkit::log::line(1, "couldn't hook %s", failed);
    modkit::log::line(1, "parry window %s; guard recovery %s", failed ? "FAILED" : "on",
                      failed ? "FAILED" : !settings.lock ? "off (lock=0)" : "on");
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
