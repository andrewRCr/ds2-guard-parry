// SPDX-License-Identifier: MIT

// fakes.h: what several tests share: the local player a frame at a time, the game's objects for a hit, what the rules
// log, and the game's own exe mapped as Windows maps it

#pragma once

#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "arc-modkit/log.h"
#include "arc-modkit/test.h"
#include "core/game_state.h"
#include "core/guard_raise.h"
#include "core/player.h"
#include "core/settings.h"
#include "features/guard_recovery.h"
#include "features/parry_window.h"

namespace game = gp::game;
using game::ACT_GUARD;
using game::ACT_RIGHT;

inline constexpr uint32_t ACT_ATTACK = 0x80;  ///< another mapped action
inline constexpr uint32_t MEDIUM = 45320010;  ///< a medium shield's raise: 4 frames in standard
inline constexpr uint32_t GREATSHIELD = 46320010;
inline constexpr uint64_t FRAME = 16667;      ///< one 60 fps update, in microseconds

// ---- the log --------------------------------------------------------------------------------------------------------

inline char g_log[8192];  ///< every line the running case has logged
inline size_t g_log_n;    ///< its length

/// the running case has logged this text
inline bool logged(const char *s) { return strstr(g_log, s) != nullptr; }

/// before each case: log at level 2 into g_log, from empty
inline void start_log() {
    g_log_n = 0, g_log[0] = 0;
    modkit::log::Options o;
    o.level = 2;
    o.max_lines = 0;
    o.output = {[](void *, const char *text, size_t n) {
                    if (g_log_n + n < sizeof g_log) memcpy(g_log + g_log_n, text, n), g_log_n += n, g_log[g_log_n] = 0;
                }, nullptr};
    modkit::log::open(o);
}

/// after each case: show what a failed one logged
inline void show_log() {
    if (modkit::test::case_failed() && g_log_n) printf("      what was logged:\n%s", g_log);
}

// ---- the local player -----------------------------------------------------------------------------------------------

/// the game's parry counter, as the rules see it
struct FakeCounter final : gp::ParryCounter {
    uint32_t value = 0;
    bool readable = true;   // raise can read the counter
    bool lowerable = true;  // lower finds the same state object and can read the counter
    int marked = 0, raised = 0, lowered = 0;
    bool mark() override { return marked++, true; }
    bool raise(uint32_t &before, uint32_t &after) override {
        if (!readable) return false;
        before = value++, after = value, raised++;
        return true;
    }
    void lower(uint32_t &before, uint32_t &after) override {
        if (lowerable && value) before = value--, after = value, lowered++;
    }
};

/// the local player, a frame at a time: each frame maps the input, then updates
struct Sim {
    gp::Player p = {};
    gp::Settings s;
    FakeCounter c;
    uint32_t stance = 0;
    uint64_t now = 10000000;  // 10 s in: the game's clock is well past 0 when anyone plays

    gp::Mapped map(uint32_t pressed, uint32_t held, uint32_t released) {
        return gp::guard_recovery::map(p, {pressed, held, released}, now, s.lock);
    }
    void update(uint32_t stance1, uint32_t guard_id = MEDIUM) {
        gp::Frame f = {now, stance, stance1, guard_id, stance1 ? 1u : 0u};
        gp::update(p, f, s, c);
        stance = stance1;
    }
    /// a frame on which the player raises their guard with the button (pressed and held)
    void press_and_raise(uint32_t guard_id = MEDIUM) {
        map(ACT_GUARD, ACT_GUARD, 0);
        update(2, guard_id);
    }
    void next(uint64_t frame = FRAME) { now += frame; }
};

/// a frame on which a shield in the right hand goes up with the right hand's action
inline void right_hand_rise(Sim &t) { t.map(ACT_RIGHT, ACT_RIGHT, 0), t.update(2, 45340010); }

// ---- a hit on the local player --------------------------------------------------------------------------------------

/// the game's objects for one hit on the local player, made up in memory: the damage controller, the character, its
/// state and guard objects, the attack record and the hit. as set up, a full hit 150 ms into the window, with the
/// counter up for the window only and the guard up.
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
};

// ---- memory standing in for the game --------------------------------------------------------------------------------

/// a page of memory of its own, which code can run in
struct CodePage {
    uint8_t *base;
    CodePage() { base = (uint8_t *)VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); }
    ~CodePage() { VirtualFree(base, 0, MEM_RELEASE); }
};

/// an image with the headers of a 64-bit exe and three empty sections: .text at 0x1000, .rdata at 0x3000 and .data
/// at 0x4000
struct MadeUpImage {
    uint8_t *base;
    MadeUpImage() {
        base = (uint8_t *)VirtualAlloc(nullptr, 0x5000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        const uint32_t pe = 0x80;
        memcpy(base + 0x3c, &pe, 4);
        auto *nt = (IMAGE_NT_HEADERS64 *)(base + pe);
        nt->FileHeader.NumberOfSections = 3;
        nt->FileHeader.SizeOfOptionalHeader = sizeof nt->OptionalHeader;
        IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
        memcpy(s[0].Name, ".text", 6);
        s[0].VirtualAddress = 0x1000, s[0].Misc.VirtualSize = 0x2000;
        memcpy(s[1].Name, ".rdata", 7);
        s[1].VirtualAddress = 0x3000, s[1].Misc.VirtualSize = 0x1000;
        memcpy(s[2].Name, ".data", 6);
        s[2].VirtualAddress = 0x4000, s[2].Misc.VirtualSize = 0x1000;
    }
    ~MadeUpImage() { VirtualFree(base, 0, MEM_RELEASE); }
};

// ---- the game's exe --------------------------------------------------------------------------------------------------

/// where the exe is linked to load, which the pointers in a file mapped by hand are relative to
inline constexpr uint64_t EXE_BASE = 0x140000000ull;

/// the exe at path mapped as Windows maps it: its headers and sections at their RVAs, its relocations not applied
/// @return the image, or nullptr if it can't be read
inline uint8_t *map_exe(const char *path) {
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    DWORD n = GetFileSize(f, nullptr), got = 0;
    uint8_t *file = (uint8_t *)VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    bool ok = file && ReadFile(f, file, n, &got, nullptr) && got == n;
    CloseHandle(f);
    if (!ok) return nullptr;
    auto *nt = (IMAGE_NT_HEADERS64 *)(file + *(uint32_t *)(file + 0x3c));
    uint8_t *img = (uint8_t *)VirtualAlloc(nullptr, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT,
                                           PAGE_READWRITE);
    memcpy(img, file, nt->OptionalHeader.SizeOfHeaders);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        memcpy(img + sec[i].VirtualAddress, file + sec[i].PointerToRawData,
               sec[i].SizeOfRawData < sec[i].Misc.VirtualSize ? sec[i].SizeOfRawData : sec[i].Misc.VirtualSize);
    VirtualFree(file, 0, MEM_RELEASE);
    return img;
}

/// apply the relocations of an exe map_exe mapped, as Windows does when it loads an image away from EXE_BASE
/// @return how many
inline uint32_t relocate(uint8_t *img) {
    auto *nt = (IMAGE_NT_HEADERS64 *)(img + *(uint32_t *)(img + 0x3c));
    const IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    const uint64_t delta = (uint64_t)img - EXE_BASE;
    uint32_t done = 0;
    for (uint32_t at = 0; at + sizeof(IMAGE_BASE_RELOCATION) <= dir.Size;) {
        auto *block = (IMAGE_BASE_RELOCATION *)(img + dir.VirtualAddress + at);
        if (block->SizeOfBlock < sizeof *block) break;
        auto *entry = (uint16_t *)(block + 1);
        for (uint32_t i = 0; i < (block->SizeOfBlock - sizeof *block) / 2; i++) {
            if (entry[i] >> 12 != IMAGE_REL_BASED_DIR64) continue;
            uint8_t *p = img + block->VirtualAddress + (entry[i] & 0xfff);
            uint64_t v;
            memcpy(&v, p, 8);
            v += delta;
            memcpy(p, &v, 8);
            done++;
        }
        at += block->SizeOfBlock;
    }
    return done;
}

/// the game's own exe that --exe names, mapped, or nullptr with the case skipped if none is named
inline uint8_t *real_game() {
    const char *exe = modkit::test::option("--exe");
    if (!exe) return modkit::test::skip("no --exe: the real code isn't checked"), nullptr;
    uint8_t *img = map_exe(exe);
    modkit::test::check(img != nullptr, "the exe that --exe names is mapped");
    return img;
}
