// SPDX-License-Identifier: MIT

// load_test.cpp: tests of the built DLL, loaded as the game loads it
//
//   load_test.exe --dll <DS2_GuardParry.dll> --ini <DS2_GuardParry.ini> [case ...]
//
// a child process of this program loads the DLL from a folder of its own, with the settings the case writes. this
// program isn't the game, so there the DLL must log its settings and change nothing.

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "arc-modkit/test.h"

static wchar_t g_dll[MAX_PATH], g_ini[MAX_PATH];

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
    if (!g_ini[0]) return modkit::test::skip("no --ini given");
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

static const modkit::test::Case CASES[] = {
    CASE(the_dll_logs_its_settings_and_changes_nothing_in_another_program),
    CASE(the_shipped_settings_file_reads_as_the_defaults),
    CASE(the_dll_uses_its_defaults_without_a_settings_file),
    CASE(the_dll_warns_about_a_parry_window_value_it_doesnt_know),
    CASE(the_dll_writes_no_log_with_log_0),
    CASE(the_dll_warns_about_an_empty_parry_window_value),
    CASE(the_dll_reads_mode_and_warns_about_a_mode_it_doesnt_know),
};

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--host")) {
        wchar_t dir[MAX_PATH];
        MultiByteToWideChar(CP_ACP, 0, argv[2], -1, dir, MAX_PATH);
        return host(dir);
    }
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], "--dll")) MultiByteToWideChar(CP_ACP, 0, argv[i + 1], -1, g_dll, MAX_PATH);
        if (!strcmp(argv[i], "--ini")) MultiByteToWideChar(CP_ACP, 0, argv[i + 1], -1, g_ini, MAX_PATH);
    }
    return modkit::test::run(CASES, argc, argv);
}
