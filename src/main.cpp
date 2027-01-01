// SPDX-License-Identifier: MIT

// main.cpp: Guard Parry for Dark Souls II: Scholar of the First Sin: the DLL's entry point, its start-up and its log
//
// the parry window (parry_window.cpp), guard recovery (guard_recovery.cpp) and, with mode=plus and minus, what a
// blocked hit takes (plus_minus.cpp), for the player's own character only. the start-up runs on a thread of its own: it
// reads the settings, finds the game's code (game.cpp), makes sure no other Guard Parry is running (leftover.cpp) and
// puts the hooks in place (install.cpp). everything it changes is only used in play, so it needs no early start. no
// game files are replaced. log: DS2_GuardParry.log beside the DLL (log=1 or 2), rewritten at each launch.
//
// Ultimate ASI Loader calls nothing in the DLL. DirectInput8Create is there for Mod Engine, which loaded versions up to
// 1.1 in place of the game's dinput8.dll: a chain line pointed at this file would otherwise leave the game calling
// a null pointer.

#define WIN32_LEAN_AND_MEAN
#include "arc-modkit/check.h"
#include "arc-modkit/ini.h"
#include "arc-modkit/log.h"
#include "core/game.h"
#include "core/install.h"
#include "core/leftover.h"
#include "core/offline.h"
#include "core/settings.h"
#include "core/utf8.h"

#include <windows.h>
#include <stdint.h>
#include <wchar.h>

#define VERSION "1.2.1"

namespace gp {
namespace {

using DI8Create = HRESULT(WINAPI *)(HINSTANCE, DWORD, REFIID, LPVOID *, void *);

HMODULE g_self;

// the log beside the DLL. a copy that stays off (not first) writes one of its own, so the usual one is always the
// running copy's; and so does this one if a version before 1.2 in the same folder holds it.
void open_log(const wchar_t *dir, int level, bool first) {
    wchar_t path[1100];
    modkit::log::Options lo;
    lo.path = path;
    lo.level = level;
    _snwprintf(path, 1100, L"%lsDS2_GuardParry.log", dir);
    if ((first && modkit::log::open(lo)) || level < 1) return;
    _snwprintf(path, 1100, L"%lsDS2_GuardParry_2.log", dir);
    modkit::log::open(lo);
}

// whether this copy is the one to run; if it isn't, the log says what to delete
bool alone(bool first, const OtherCopy &other) {
    const Utf8 path(other.path);
    if (other.kind == OtherCopy::old) {
        modkit::log::line(1, "an older Guard Parry is running, so this one changed nothing. delete the older one, %s, "
                             "and empty the chainDInput8DLLPath line in modengine.ini", path.text);
        return false;
    }
    if (!first) {
        modkit::log::line(1, "a second copy of Guard Parry is running, so this one changed nothing. keep only one "
                             "DS2_GuardParry.asi%s%s", path.text[0] ? "; the other is " : "", path.text);
        return false;
    }
    if (other.kind == OtherCopy::same)
        modkit::log::line(1, "a second copy of Guard Parry is loaded and stays off: delete %s", path.text);
    if (other.kind == OtherCopy::waiting)
        modkit::log::line(1, "an older Guard Parry is still installed: delete %s, and empty the chainDInput8DLLPath "
                             "line in modengine.ini", path.text);
    return true;
}

// what keeps the game offline, and a warning if nothing that can be told does. the mod runs either way.
void log_offline(const game::Code &code) {
    const bool blocked = network_blocked();
    modkit::log::line(1, "Mod Engine's network block %s; DS2 Clean Launch's offline start %s",
                      blocked ? "on" : "not on", code.offline_start ? "on" : "not on");
    if (!blocked && !code.offline_start)
        modkit::log::line(1, "nothing found that keeps the game offline. Guard Parry is for offline play: see "
                             "\"Playing offline\" in its readme");
}

DWORD WINAPI worker(LPVOID) {
    const bool first = claim_process();
    // if the DLL's folder can't be found (a path of 1,024 characters or more), the defaults apply and there is no log,
    // rather than reading or writing somewhere else
    wchar_t dir[1024], path[1100], game_dir[1024];
    const bool found = modkit::ini::module_dir(g_self, dir, 1024);
    Settings settings;
    UnknownValues unknown;
    _snwprintf(path, 1100, L"%lsDS2_GuardParry.ini", dir);
    if (found) settings = read_settings(path, &unknown);
    open_log(dir, found ? settings.log : 0, first);
    modkit::log::line(1, "Guard Parry %s for DS2 SotFS: parry_window=%s lock=%d mode=%s log=%d", VERSION,
                      name(settings.parry_window), settings.lock, name(settings.mode), settings.log);
    if (unknown.parry_window[0]) modkit::log::line(1, "%s", unknown.parry_window);
    if (unknown.mode[0]) modkit::log::line(1, "%s", unknown.mode);
    if (!modkit::ini::module_dir(nullptr, game_dir, 1024)) game_dir[0] = 0;

    auto *exe = (uint8_t *)GetModuleHandleW(nullptr);
    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    const game::Code code = game::find(exe);
    QueryPerformanceCounter(&end);
    // right before the hooks go in. one that Mod Engine chains is loaded by now: it is loaded while the process starts,
    // before any thread runs.
    const OtherCopy other = find_other_copy(g_self, game_dir);
    if (!alone(first, other)) {
        // up to 1.1 there was no such warning
        if (other.kind == OtherCopy::old) log_offline(code);
        return 0;
    }
    const uint32_t timestamp = modkit::pe_timestamp(exe);
    const char *why = code.why[0] ? code.why : settings.mode != Mode::standard ? code.damage_why : "";
    if (why[0]) {
        modkit::log::line(1, "%s (game timestamp %08x); nothing changed", why, timestamp);
        return 0;
    }
    modkit::log::line(1, "game timestamp %08x%s, searched in %.1f ms", timestamp,
                      timestamp == game::KNOWN_TIMESTAMP ? "" : " (not the build tested)",
                      (double)(end.QuadPart - start.QuadPart) * 1000.0 / (double)frequency.QuadPart);
    const char *failed = install(code, settings);
    if (failed) modkit::log::line(1, "couldn't hook %s", failed);
    modkit::log::line(1, "parry window %s; guard recovery %s", failed ? "FAILED" : "on",
                      failed ? "FAILED" : !settings.lock ? "off (lock=0)" : "on");
    log_offline(code);
    return 0;
}

}  // namespace
}  // namespace gp

extern "C" __declspec(dllexport) HRESULT WINAPI DirectInput8Create(HINSTANCE inst, DWORD ver, REFIID riid,
                                                                   LPVOID *out, void *outer) {
    static gp::DI8Create real;
    if (!real) {
        wchar_t sys[MAX_PATH], p[MAX_PATH], got[MAX_PATH];
        UINT ns = GetSystemDirectoryW(sys, MAX_PATH);
        _snwprintf(p, MAX_PATH, L"%ls\\dinput8.dll", sys);
        HMODULE m = LoadLibraryW(p);
        DWORD ng = m ? GetModuleFileNameW(m, got, MAX_PATH) : 0;
        // only the system's own dinput8: Mod Engine's, or the loader's, would call straight back into this function
        if (m && ng > ns && _wcsnicmp(got, sys, ns) == 0 && m != gp::g_self)
            real = (gp::DI8Create)(void *)GetProcAddress(m, "DirectInput8Create");
        if (!real) modkit::log::line(1, "system dinput8.dll not found");
    }
    if (!real) return E_FAIL;
    return real(inst, ver, riid, out, outer);
}

extern "C" BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        gp::g_self = inst;
        DisableThreadLibraryCalls(inst);
        HANDLE t = CreateThread(nullptr, 0, gp::worker, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
