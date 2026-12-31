// SPDX-License-Identifier: MIT

// leftover_test.cpp: tests of noticing another Guard Parry that Mod Engine is set to load. one that is loaded is
// load_test.cpp's.

#include "core/leftover.cpp"

#include "arc-modkit/test.h"

using namespace gp;

// a game folder of its own, with a modengine.ini and a DLL under DS2_GuardParry\ as the case gives them
struct Folder {
    wchar_t path[MAX_PATH], ini[MAX_PATH], sub[MAX_PATH], dll[MAX_PATH];
    Folder() {
        wchar_t temp[MAX_PATH];
        GetTempPathW(MAX_PATH, temp);
        _snwprintf(path, MAX_PATH, L"%lsgp_leftover_%lu\\", temp, GetCurrentProcessId());
        _snwprintf(ini, MAX_PATH, L"%lsmodengine.ini", path);
        _snwprintf(sub, MAX_PATH, L"%lsDS2_GuardParry", path);
        _snwprintf(dll, MAX_PATH, L"%ls\\DS2_GuardParry.dll", sub);
        CreateDirectoryW(path, nullptr);
        CreateDirectoryW(sub, nullptr);
    }
    ~Folder() {
        DeleteFileW(ini), DeleteFileW(dll);
        RemoveDirectoryW(sub), RemoveDirectoryW(path);
    }
    static void write(const wchar_t *to, const void *data, size_t n) {
        HANDLE f = CreateFileW(to, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD w;
        WriteFile(f, data, (DWORD)n, &w, nullptr);
        CloseHandle(f);
    }
    void chain(const char *to) const {
        char text[200];
        const int n = snprintf(text, sizeof text, "[misc]\r\nchainDInput8DLLPath=\"%s\"\r\n[online]\r\n", to);
        write(ini, text, (size_t)n);
    }
    OtherCopy find() const { return find_other_copy(GetModuleHandleW(nullptr), path); }
};

static constexpr char LINE[] = "\\DS2_GuardParry\\DS2_GuardParry.dll";
static constexpr wchar_t OLD[] = L"%lsDS2_GuardParry.ini\0%lsDS2_GuardParry.log";  // as 1.1's file holds them

static void a_folder_with_no_other_copy_has_none() {
    Folder f;
    CHECK(f.find().kind == OtherCopy::none);  // no modengine.ini
    f.chain("");
    CHECK(f.find().kind == OtherCopy::none);
    f.chain(LINE);  // the line is left, the DLL gone
    CHECK(f.find().kind == OtherCopy::none && !f.find().path[0]);
}

static void an_old_one_that_mod_engine_names_is_found() {
    Folder f;
    f.chain(LINE);
    Folder::write(f.dll, OLD, sizeof OLD);
    const OtherCopy c = f.find();
    CHECK(c.kind == OtherCopy::waiting && !_wcsicmp(c.path, f.dll));
    f.chain(LINE + 1);  // without the backslash
    CHECK(f.find().kind == OtherCopy::waiting);
}

static void an_old_one_that_nothing_loads_isnt_mentioned() {
    Folder f;
    f.chain("\\OtherMod.dll");
    Folder::write(f.dll, OLD, sizeof OLD);
    CHECK(f.find().kind == OtherCopy::none);
}

static void another_mod_in_the_chain_is_left_alone() {
    Folder f;
    f.chain(LINE);
    static constexpr wchar_t text[] = L"%lsOtherMod.log";
    Folder::write(f.dll, text, sizeof text);
    CHECK(f.find().kind == OtherCopy::none);
}

static void this_version_in_the_chain_isnt_an_old_one() {
    Folder f;
    f.chain(LINE);
    static constexpr wchar_t text[] = L"%lsDS2_GuardParry.log\0Local\\DS2_GuardParry_%lu";  // as 1.2's file holds them
    Folder::write(f.dll, text, sizeof text);
    CHECK(f.find().kind == OtherCopy::none);
}

static void only_the_first_copy_claims_the_process() {
    CHECK(claim_process());
    CHECK(!claim_process());
}

static const modkit::test::Case CASES[] = {
    CASE(a_folder_with_no_other_copy_has_none),
    CASE(an_old_one_that_mod_engine_names_is_found),
    CASE(an_old_one_that_nothing_loads_isnt_mentioned),
    CASE(another_mod_in_the_chain_is_left_alone),
    CASE(this_version_in_the_chain_isnt_an_old_one),
    CASE(only_the_first_copy_claims_the_process),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv); }
