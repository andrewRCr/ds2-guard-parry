// SPDX-License-Identifier: MIT

// leftover.cpp: noticing a second Guard Parry

#include "core/leftover.h"

#include <stdint.h>
#include <string.h>
#include <wchar.h>

namespace gp {
namespace {

constexpr wchar_t LOG_NAME[] = L"DS2_GuardParry.log";      // every version's file holds it
constexpr wchar_t CLAIM[] = L"Local\\DS2_GuardParry_%lu";  // none before 1.2 does

// the file at path is a Guard Parry DLL, and is_old, whether it is from before 1.2
bool is_guard_parry(const wchar_t *path, bool *is_old) {
    constexpr DWORD MOST = 256 * 1024;  // 1.1 is 28,160 bytes
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size;
    auto *data = (uint8_t *)VirtualAlloc(nullptr, MOST, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    DWORD n = 0;
    const bool read = data && GetFileSizeEx(f, &size) && size.QuadPart <= MOST && ReadFile(f, data, MOST, &n, nullptr);
    CloseHandle(f);
    const auto holds = [&](const void *text, size_t bytes) {
        for (size_t i = 0; read && i + bytes <= n; i++)
            if (!memcmp(data + i, text, bytes)) return true;
        return false;
    };
    const bool found = holds(LOG_NAME, sizeof LOG_NAME);
    *is_old = found && !holds(CLAIM, sizeof CLAIM);
    if (data) VirtualFree(data, 0, MEM_RELEASE);
    return found;
}

// the DLL that modengine.ini chains, as a full path
bool chained(const wchar_t *game_dir, wchar_t *path, size_t size) {
    wchar_t ini[1100], line[MAX_PATH], joined[1100];
    _snwprintf(ini, 1100, L"%lsmodengine.ini", game_dir);
    GetPrivateProfileStringW(L"misc", L"chainDInput8DLLPath", L"", line, MAX_PATH, ini);
    if (!line[0]) return false;
    // Mod Engine takes the path from its own folder on, with or without a backslash first
    const wchar_t *from = line;
    while (*from == L'\\' || *from == L'/') from++;
    _snwprintf(joined, 1100, L"%ls%ls", game_dir, from);
    const DWORD n = GetFullPathNameW(joined, (DWORD)size, path, nullptr);
    return n && n < size;
}

}  // namespace

bool claim_process() {
    wchar_t name[64];
    _snwprintf(name, 64, CLAIM, GetCurrentProcessId());
    // kept open: the name stays taken until the game ends
    return CreateMutexW(nullptr, FALSE, name) && GetLastError() != ERROR_ALREADY_EXISTS;
}

OtherCopy find_other_copy(HMODULE self, const wchar_t *game_dir) {
    OtherCopy out;
    bool old = false;
    // a loaded one goes by its file's name, or by being the one that modengine.ini names
    HMODULE loaded = nullptr;
    const bool chain = chained(game_dir, out.path, 1024) && is_guard_parry(out.path, &old);
    if (chain) loaded = GetModuleHandleW(out.path);
    if (chain && !loaded && old) {
        out.kind = OtherCopy::waiting;
        return out;
    }
    if (!loaded || loaded == self) loaded = GetModuleHandleW(L"DS2_GuardParry.dll");
    if (!loaded || loaded == self) loaded = GetModuleHandleW(L"DS2_GuardParry.asi");
    if (!loaded || loaded == self || !GetModuleFileNameW(loaded, out.path, 1024) || !is_guard_parry(out.path, &old)) {
        out.path[0] = 0;
        return out;
    }
    out.kind = old ? OtherCopy::old : OtherCopy::same;
    return out;
}

}  // namespace gp
