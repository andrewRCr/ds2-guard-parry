// SPDX-License-Identifier: MIT

// settings.cpp: reading DS2_GuardParry.ini

#include "core/settings.h"

#include <windows.h>
#include <stdio.h>

#include "arc-modkit/ini.h"
#include "core/utf8.h"

namespace gp {
namespace {

constexpr const char *WINDOWS[] = {"standard", "extended"};
constexpr const char *MODES[] = {"standard", "plus", "minus"};

// one of count values, or 0, the default, with the reason in out if the line holds anything else
int choice(const wchar_t *path, const wchar_t *key, const wchar_t *const *values, int count, const char *are,
           char *out, size_t size) {
    const int i = modkit::ini::get_choice(path, L"main", key, values, count, -1);
    if (i >= 0) return i;
    wchar_t text[32];
    GetPrivateProfileStringW(L"main", key, L"\x01", text, 32, path);  // \x01: there is no such line
    if (text[0] != 1) snprintf(out, size, "%ls=%s isn't %s; using standard", key, Utf8(text).text, are);
    return 0;
}

}  // namespace

Settings read_settings(const wchar_t *path, UnknownValues *unknown) {
    static constexpr const wchar_t *WINDOW_VALUES[] = {L"standard", L"extended"};
    static constexpr const wchar_t *MODE_VALUES[] = {L"standard", L"plus", L"minus"};
    Settings s;
    *unknown = {};
    s.parry_window = (ParryWindow)choice(path, L"parry_window", WINDOW_VALUES, 2, "standard or extended",
                                         unknown->parry_window, sizeof unknown->parry_window);
    s.lock = modkit::ini::get_int(path, L"main", L"lock", s.lock) != 0;
    s.mode = (Mode)choice(path, L"mode", MODE_VALUES, 3, "standard, plus or minus", unknown->mode,
                          sizeof unknown->mode);
    s.log = modkit::ini::get_int(path, L"main", L"log", s.log);
    return s;
}

const char *name(ParryWindow w) { return WINDOWS[(int)w]; }
const char *name(Mode m) { return MODES[(int)m]; }

}  // namespace gp
