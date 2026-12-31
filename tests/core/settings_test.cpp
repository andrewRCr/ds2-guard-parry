// SPDX-License-Identifier: MIT

// settings_test.cpp: tests of reading DS2_GuardParry.ini

#include "core/settings.h"

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "arc-modkit/test.h"

using namespace gp;

// the settings an ini of these bytes gives
static Settings read_file(const void *text, size_t n, UnknownValues *unknown) {
    wchar_t temp[MAX_PATH], path[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    _snwprintf(path, MAX_PATH, L"%lsgp_settings_%lu.ini", temp, GetCurrentProcessId());
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD w;
    WriteFile(f, text, (DWORD)n, &w, nullptr);
    CloseHandle(f);
    const Settings s = read_settings(path, unknown);
    DeleteFileW(path);
    return s;
}

// the settings an ini with these lines under [main] gives
static Settings read(const char *lines, UnknownValues *unknown) {
    char text[256];
    const int n = snprintf(text, sizeof text, "[main]\r\n%s", lines);
    return read_file(text, (size_t)n, unknown);
}

static void a_missing_line_or_file_gives_the_default() {
    UnknownValues u;
    const Settings both[] = {read("", &u), read_settings(L"C:\\no such folder\\DS2_GuardParry.ini", &u)};
    for (const Settings &s : both) {
        CHECK(s.parry_window == ParryWindow::standard && s.lock && s.mode == Mode::standard && s.log == 1);
        CHECK(!u.parry_window[0] && !u.mode[0]);
    }
}

static void each_setting_is_read() {
    UnknownValues u;
    Settings s = read("parry_window=extended\r\nlock=0\r\nmode=plus\r\nlog=2\r\n", &u);
    CHECK(s.parry_window == ParryWindow::extended && !s.lock && s.mode == Mode::plus && s.log == 2);
    s = read("parry_window=Standard\r\nlock=1\r\nmode=MINUS\r\nlog=0\r\n", &u);
    CHECK(s.parry_window == ParryWindow::standard && s.lock && s.mode == Mode::minus && s.log == 0);
    CHECK(!u.parry_window[0] && !u.mode[0]);
}

static void a_value_it_doesnt_know_gives_the_default_and_is_named() {
    UnknownValues u;
    Settings s = read("parry_window=wide\r\nmode=super\r\n", &u);
    CHECK(s.parry_window == ParryWindow::standard && s.mode == Mode::standard);
    CHECK(!strcmp(u.parry_window, "parry_window=wide isn't standard or extended; using standard"));
    CHECK(!strcmp(u.mode, "mode=super isn't standard, plus or minus; using standard"));
}

static void a_value_that_isnt_ascii_is_named_in_utf8() {
    UnknownValues u;
    static constexpr wchar_t text[] = L"\ufeff[main]\r\nmode=\u8a66\r\n";  // saved as UTF-16
    CHECK(read_file(text, sizeof text - 2, &u).mode == Mode::standard);
    CHECK(!strcmp(u.mode, "mode=\xe8\xa9\xa6 isn't standard, plus or minus; using standard"));
    // the longest value it reads, 31 characters, leaves room for the rest of the line
    wchar_t longest[64] = L"\ufeff[main]\r\nparry_window=";
    for (int i = 0; i < 31; i++) wcscat(longest, L"\u8a66");
    read_file(longest, wcslen(longest) * 2, &u);
    CHECK(strlen(u.parry_window) == 149 && strstr(u.parry_window, " isn't standard or extended; using standard"));
}

static void an_empty_value_is_named_too() {
    UnknownValues u;
    read("parry_window=\r\n", &u);
    CHECK(!strcmp(u.parry_window, "parry_window= isn't standard or extended; using standard"));
    CHECK(!u.mode[0]);
}

static void values_are_named_as_the_ini_writes_them() {
    CHECK(!strcmp(name(ParryWindow::standard), "standard") && !strcmp(name(ParryWindow::extended), "extended"));
    CHECK(!strcmp(name(Mode::standard), "standard") && !strcmp(name(Mode::plus), "plus") &&
          !strcmp(name(Mode::minus), "minus"));
}

static const modkit::test::Case CASES[] = {
    CASE(a_missing_line_or_file_gives_the_default),
    CASE(each_setting_is_read),
    CASE(a_value_it_doesnt_know_gives_the_default_and_is_named),
    CASE(a_value_that_isnt_ascii_is_named_in_utf8),
    CASE(an_empty_value_is_named_too),
    CASE(values_are_named_as_the_ini_writes_them),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv); }
