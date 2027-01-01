// SPDX-License-Identifier: MIT

// load_test.cpp: tests of the built DLL, loaded into another program as an ASI loader loads it
//
//   load_test.exe --dll <DS2_GuardParry.asi> --ini <DS2_GuardParry.ini> [case ...]
//
// each case runs a copy of this program in a folder of its own, holding the DLL and the files the case writes. the
// folder's name isn't ASCII, as a player's may not be. this program isn't the game, so there the DLL must log its
// settings and change nothing.

#include <winsock2.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "arc-modkit/test.h"

// a second copy of the DLL
struct Second {
    const wchar_t *path = nullptr;  // where, from the case's folder, or none
    bool old = false;               // it stands in for 1.1: it lacks what tells 1.2 and later apart
    bool loaded = false;            // it is loaded before the first
};

// what a case gives its folder
struct Setup {
    const char *name;            // the folder's, after the test's own
    const char *ini = nullptr;   // the settings file's text, or none
    Second second = {};          // a second copy of the DLL
    const char *chain = nullptr; // the DLL that modengine.ini chains, or no modengine.ini
    const wchar_t *program = L"host.exe";  // what the program that loads the DLL is called
};

// what came of it
struct Result {
    int status = -1;        // the child's exit status: 0 or BLOCKED if host()'s checks passed, -1 if it didn't run
    bool logged = false;    // the DLL wrote its log
    char log[4096] = {};    // DS2_GuardParry.log
    char log2[4096] = {};   // DS2_GuardParry_2.log
};

static bool write_file(const wchar_t *path, const void *data, size_t n) {
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD w = 0;
    WriteFile(f, data, (DWORD)n, &w, nullptr);
    CloseHandle(f);
    return w == n;
}

static DWORD read_file(const wchar_t *path, void *out, size_t size) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    DWORD got = 0;
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, out, (DWORD)size, &got, nullptr);
    CloseHandle(f);
    return got;
}

// a copy of the DLL standing in for 1.1: the name that claims the process is another, which 1.1 doesn't have
static bool write_old(const wchar_t *dll, const wchar_t *to) {
    static uint8_t data[256 * 1024];
    static constexpr wchar_t CLAIM[] = L"Local\\DS2_GuardParry_%lu";
    const DWORD n = read_file(dll, data, sizeof data);
    int found = 0;
    for (DWORD i = 0; i + sizeof CLAIM <= n; i++)
        if (!memcmp(data + i, CLAIM, sizeof CLAIM)) data[i + 2 * 6] = 'X', found++;
    return found == 1 && write_file(to, data, n);
}

// run the copy of this program in the case's folder, and read back what the DLL logged
static Result load(const Setup &setup) {
    Result r;
    wchar_t dll[MAX_PATH], self[MAX_PATH], temp[MAX_PATH], dir[MAX_PATH], sub[MAX_PATH], path[MAX_PATH],
        cmd[3 * MAX_PATH];
    const char *given = modkit::test::option("--dll");
    if (!given || !MultiByteToWideChar(CP_ACP, 0, given, -1, dll, MAX_PATH)) return r;
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    GetTempPathW(MAX_PATH, temp);
    _snwprintf(dir, MAX_PATH, L"%lsgp_test_\u8a66\u00e9_%hs_%lu", temp, setup.name, GetCurrentProcessId());
    _snwprintf(sub, MAX_PATH, L"%ls\\DS2_GuardParry", dir);
    CreateDirectoryW(dir, nullptr);
    CreateDirectoryW(sub, nullptr);
    _snwprintf(path, MAX_PATH, L"%ls\\DS2_GuardParry.asi", dir);
    if (!CopyFileW(dll, path, FALSE)) return r;
    if (setup.second.path) {
        _snwprintf(path, MAX_PATH, L"%ls\\%ls", dir, setup.second.path);
        if (!(setup.second.old ? write_old(dll, path) : CopyFileW(dll, path, FALSE) != 0)) return r;
    }
    _snwprintf(path, MAX_PATH, L"%ls\\DS2_GuardParry.ini", dir);
    if (setup.ini) write_file(path, setup.ini, strlen(setup.ini));
    if (setup.chain) {
        char text[200];
        const int n = snprintf(text, sizeof text, "[misc]\r\nchainDInput8DLLPath=\"%s\"\r\n", setup.chain);
        _snwprintf(path, MAX_PATH, L"%ls\\modengine.ini", dir);
        write_file(path, text, (size_t)n);
    }
    _snwprintf(path, MAX_PATH, L"%ls\\%ls", dir, setup.program);
    if (!CopyFileW(self, path, FALSE)) return r;
    _snwprintf(cmd, 3 * MAX_PATH, L"\"%ls\" --host %ls", path,
               setup.second.loaded ? setup.second.path : L"DS2_GuardParry.asi");
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return r;
    DWORD status = (DWORD)-1;
    if (WaitForSingleObject(pi.hProcess, 10000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &status);
    CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
    r.status = (int)status;
    _snwprintf(path, MAX_PATH, L"%ls\\DS2_GuardParry.log", dir);
    r.logged = GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
    read_file(path, r.log, sizeof r.log - 1);
    _snwprintf(path, MAX_PATH, L"%ls\\DS2_GuardParry_2.log", dir);
    read_file(path, r.log2, sizeof r.log2 - 1);
    static const wchar_t *const files[] = {
        L"DS2_GuardParry.asi",   L"DS2_GuardParry.ini",   L"DS2_GuardParry.log",
        L"DS2_GuardParry_2.log", L"DS2_GuardParry_b.asi", L"DS2_GuardParry\\DS2_GuardParry.dll",
        L"modengine.ini",        L"host.exe",             L"DS2_GuardParry\\DS2_GuardParry.log",
        L"DS2_GuardParry\\DS2_GuardParry.asi",              L"DarkSoulsII.exe",
    };
    for (const wchar_t *name : files) {
        _snwprintf(path, MAX_PATH, L"%ls\\%ls", dir, name);
        DeleteFileW(path);
    }
    RemoveDirectoryW(sub);
    RemoveDirectoryW(dir);
    return r;
}

static constexpr int BLOCKED = 20;  // the child's exit status if its connections are refused

// the child: load the DLL (the second copy before it, if one is named), check its one export, give the DLLs' threads
// half a second to log, and see whether a connection is refused
static int host(const char *first) {
    if (strcmp(first, "DS2_GuardParry.asi")) {
        if (!LoadLibraryA(first)) return 2;
        Sleep(250);
    }
    HMODULE m = LoadLibraryW(L".\\DS2_GuardParry.asi");
    if (!m) return 3;
    const auto *b = (const uint8_t *)m;
    const auto *nt = (const IMAGE_NT_HEADERS64 *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
    const DWORD at = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
    if (!at) return 4;
    const auto *e = (const IMAGE_EXPORT_DIRECTORY *)(b + at);
    if (e->NumberOfFunctions != 1 || e->NumberOfNames != 1) return 5;
    // the export gives the system's DirectInput
    using Create = HRESULT(WINAPI *)(HINSTANCE, DWORD, const GUID &, void **, void *);
    static constexpr GUID DIRECT_INPUT_8W = {0xbf798031, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0}};
    const auto create = (Create)(void *)GetProcAddress(m, "DirectInput8Create");
    void *input = nullptr;
    if (!create || create(GetModuleHandleW(nullptr), 0x0800, DIRECT_INPUT_8W, &input, nullptr) || !input) return 6;
    Sleep(500);
    // with no socket, Windows' own connect says so, and the mod's stand-in says there is no network
    WSADATA data;
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    if (WSAStartup(MAKEWORD(2, 2), &data) || !connect(INVALID_SOCKET, (const sockaddr *)&a, sizeof a)) return 7;
    return WSAGetLastError() == WSAENETUNREACH ? BLOCKED : 0;
}

static bool has(const char *log, const char *text) { return strstr(log, text) != nullptr; }

static void logs_its_settings_and_changes_nothing_in_another_program() {
    Result r = load({"settings", "[main]\r\nparry_window=extended\r\nlock=0\r\nmode=plus\r\nlog=2\r\n"});
    CHECK(r.status == 0);
    CHECK(has(r.log, "Guard Parry 1.2.1 for DS2 SotFS: parry_window=extended lock=0 mode=plus log=2\n"));
    CHECK(has(r.log, "the game's class PlayerDamageActionCtrl not found (game timestamp "));
    CHECK(has(r.log, "); no parry window or guard recovery\n"));
    CHECK(!has(r.log, "parry window on") && !has(r.log, "offline"));
}

static void the_shipped_settings_are_the_defaults() {
    static char ini[4096];
    wchar_t path[MAX_PATH];
    const char *given = modkit::test::option("--ini");
    CHECK(given && MultiByteToWideChar(CP_ACP, 0, given, -1, path, MAX_PATH) && read_file(path, ini, sizeof ini - 1));
    const Setup both[] = {{"shipped", ini}, {"noini"}};
    for (const Setup &s : both) {
        Result r = load(s);
        CHECK(r.status == 0);
        CHECK(has(r.log, ": parry_window=standard lock=1 mode=standard log=1\n") && !has(r.log, "isn't"));
    }
}

static void warns_about_values_it_doesnt_know() {
    Result r = load({"unknown", "[main]\r\nparry_window=wide\r\nmode=super\r\n"});
    CHECK(r.status == 0);
    CHECK(has(r.log, "parry_window=wide isn't standard or extended; using standard\n"));
    CHECK(has(r.log, "mode=super isn't standard, plus or minus; using standard\n"));
}

static void writes_no_log_with_log_0() {
    Result r = load({"nolog", "[main]\r\nlog=0\r\n"});
    CHECK(r.status == 0);
    CHECK(!r.logged && !r.log2[0]);
}

// 1.1's place in Mod Engine's chain, and how the log says to clear it
static constexpr char CHAINED[] = "\\DS2_GuardParry\\DS2_GuardParry.dll";
static constexpr char EMPTY_THE_LINE[] =
    "\\DS2_GuardParry\\DS2_GuardParry.dll, and empty the chainDInput8DLLPath line in modengine.ini\n";

static void stays_out_while_an_older_one_runs_and_says_what_to_delete() {
    Result r = load({"older", nullptr, {L"DS2_GuardParry\\DS2_GuardParry.dll", true, true}, CHAINED});
    CHECK(r.status == 0);
    CHECK(has(r.log, "an older Guard Parry is running, so this one only keeps the game offline. "
                     "delete the older one, "));
    CHECK(has(r.log, "gp_test_\xe8\xa9\xa6\xc3\xa9_older_"));  // the folder's name, in UTF-8
    CHECK(has(r.log, EMPTY_THE_LINE));
    CHECK(!has(r.log, "timestamp"));  // it went no further
}

static void keeps_the_game_offline_even_where_it_finds_nothing_to_change() {
    Result r = load({"offline", nullptr, {}, nullptr, L"DarkSoulsII.exe"});
    CHECK(r.status == BLOCKED);
    CHECK(has(r.log, "the game is kept offline (its own connections, 1 of 1 refused)\n"));
    CHECK(has(r.log, "; no parry window or guard recovery\n"));
}

static void keeps_the_game_offline_while_an_older_one_runs() {
    Result r = load({"online", nullptr, {L"DS2_GuardParry\\DS2_GuardParry.dll", true, true}, CHAINED,
                     L"DarkSoulsII.exe"});
    CHECK(r.status == BLOCKED);
    CHECK(has(r.log, "the game is kept offline (its own connections, 1 of 1 refused)\n"));
    CHECK(has(r.log, "an older Guard Parry is running, so this one only keeps the game offline."));
}

static void goes_on_beside_an_older_one_not_loaded_but_says_to_delete_it() {
    Result r = load({"waiting", nullptr, {L"DS2_GuardParry\\DS2_GuardParry.dll", true, false}, CHAINED});
    CHECK(r.status == 0);
    CHECK(has(r.log, "an older Guard Parry is still installed: delete "));
    CHECK(has(r.log, EMPTY_THE_LINE));
    CHECK(has(r.log, "timestamp"));
}

static void of_two_copies_in_one_folder_the_second_stays_out_in_a_log_of_its_own() {
    Result r = load({"twice", nullptr, {L"DS2_GuardParry_b.asi", false, true}});
    CHECK(r.status == 0);
    CHECK(has(r.log, "timestamp") && !has(r.log, "second copy"));
    CHECK(has(r.log2, "a second copy of Guard Parry is running, so this one stays off. keep only one "
                      "DS2_GuardParry.asi\n"));
    CHECK(!has(r.log2, "timestamp"));
}

static void a_copy_that_stays_out_leaves_the_usual_log_to_the_one_that_runs() {
    Result r = load({"apart", nullptr, {L"DS2_GuardParry\\DS2_GuardParry.asi", false, true}});
    CHECK(r.status == 0);
    CHECK(!r.logged && has(r.log2, "a second copy of Guard Parry is running"));
    CHECK(has(r.log2, "; the other is ") && has(r.log2, "\\DS2_GuardParry\\DS2_GuardParry.asi\n"));
}

static const modkit::test::Case CASES[] = {
    CASE(logs_its_settings_and_changes_nothing_in_another_program),
    CASE(the_shipped_settings_are_the_defaults),
    CASE(warns_about_values_it_doesnt_know),
    CASE(writes_no_log_with_log_0),
    CASE(stays_out_while_an_older_one_runs_and_says_what_to_delete),
    CASE(keeps_the_game_offline_even_where_it_finds_nothing_to_change),
    CASE(keeps_the_game_offline_while_an_older_one_runs),
    CASE(goes_on_beside_an_older_one_not_loaded_but_says_to_delete_it),
    CASE(of_two_copies_in_one_folder_the_second_stays_out_in_a_log_of_its_own),
    CASE(a_copy_that_stays_out_leaves_the_usual_log_to_the_one_that_runs),
};

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--host")) {
        // the case's folder, where this copy is
        wchar_t dir[MAX_PATH];
        GetModuleFileNameW(nullptr, dir, MAX_PATH);
        *wcsrchr(dir, L'\\') = 0;
        SetCurrentDirectoryW(dir);
        return host(argv[2]);
    }
    return modkit::test::run(CASES, argc, argv);
}
