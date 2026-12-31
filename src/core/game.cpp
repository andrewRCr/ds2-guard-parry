// SPDX-License-Identifier: MIT

// game.cpp: finding the game's code by class names, byte patterns and whole-function hashes

#include "core/game.h"

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "arc-modkit/scan.h"
#include "core/game_patterns.h"
#include "core/rtti.h"
#include "core/utf8.h"

namespace gp::game {
namespace {

enum Anchor { PARRY_UP, GUARD_POSE, PAD_OF, OFFLINE_START, ANCHORS };

constexpr const char *kAnchors[ANCHORS] = {pat::kParryUpAnchor, pat::kGuardPoseAnchor, pat::kPadOfAnchor,
                                           pat::kOfflineStart};

// one search: the image, what was found in it, and where the reason for a failure goes
struct Search {
    uint8_t *base, *text, *rdata;
    uint64_t loaded_at;
    uint32_t text_size, rdata_size;
    modkit::scan::Found found[ANCHORS];
    char *why;  // 256 bytes

    bool in_text(const uint8_t *p, size_t n) const {
        return p >= text && p < text + text_size && n <= (size_t)(text + text_size - p);
    }

    __attribute__((format(printf, 2, 3))) bool fail(const char *format, ...) const {
        va_list ap;
        va_start(ap, format);
        vsnprintf(why, 256, format, ap);
        va_end(ap);
        return false;
    }

    // a function the game's code or data leads to has been replaced: say by which file, where that can be told
    uint8_t *hooked(const char *what, const uint8_t *by) const {
        wchar_t path[MAX_PATH];
        HMODULE m;
        const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
        if (GetModuleHandleExW(flags, (LPCWSTR)by, &m) && GetModuleFileNameW(m, path, MAX_PATH)) {
            const wchar_t *name = wcsrchr(path, L'\\');
            fail("%s is already hooked by %s", what, Utf8(name ? name + 1 : path).text);
        } else {
            fail("%s is already hooked by another mod", what);
        }
        return nullptr;
    }

    // fn is f, byte for byte but for its masked groups
    uint8_t *check(uint8_t *fn, const pat::Function &f) const {
        if (!in_text(fn, f.size)) fail("%s runs out of the code", f.what);
        else if (modkit::scan::masked_hash(fn, f.size, f.masked, f.n_masked) != f.hash) fail("%s has changed", f.what);
        else return fn;
        return nullptr;
    }

    // the function whose pattern is a, checked to be f
    bool shown(Anchor a, const pat::Function &f) const {
        if (!found[a].count) return fail("%s not found", f.what);
        if (found[a].count > 1) return fail("%s found %u times", f.what, (unsigned)found[a].count);
        return check(text + found[a].at, f) != nullptr;
    }

    // the function a call at p goes to, checked to be f
    uint8_t *called(const uint8_t *p, const pat::Function &f) const {
        int32_t rel;
        memcpy(&rel, p + 1, 4);
        uint8_t *fn = (uint8_t *)p + 5 + rel;
        return in_text(fn, 1) ? check(fn, f) : hooked(f.what, fn);
    }

    // a class's vtable, with room for the slots up to `last`
    uint64_t *vtable(const char *name, int last) const {
        uint64_t *vt = rtti::vtable(base, loaded_at, name);
        const auto *p = (const uint8_t *)vt;
        if (vt && p + 8 * (last + 1) <= rdata + rdata_size) return vt;
        fail("the game's class %.*s not found", (int)strlen(name + 4) - 2, name + 4);  // without ".?AV" and "@@"
        return nullptr;
    }

    // the function in a vtable's slot, checked to be f
    bool in_slot(uint64_t *vt, int slot, const pat::Function &f, Slot *out) const {
        uint8_t *fn = base + (vt[slot] - loaded_at);
        fn = in_text(fn, 1) ? check(fn, f) : hooked(f.what, (const uint8_t *)vt[slot]);
        *out = {fn ? vt + slot : nullptr, fn};
        return fn != nullptr;
    }

    bool player(Code *out) const {
        uint64_t *vt = vtable(pat::kPlayerAction, pat::kUpdateSlot);
        return vt && in_slot(vt, pat::kUpdateSlot, pat::kUpdate, &out->update) &&
               shown(PARRY_UP, pat::kParryUp) && shown(GUARD_POSE, pat::kGuardPose);
    }

    bool input(Code *out) const {
        uint64_t *vt = vtable(pat::kPadManipulator, pat::kPadUpdateSlot);
        Slot update;
        if (!vt || !in_slot(vt, pat::kPadUpdateSlot, pat::kPadUpdate, &update)) return false;
        out->pad_manipulator = loaded_at + ((uint8_t *)vt - base);
        out->map_call = (uint8_t *)update.fn + pat::kMapCall;
        uint8_t *map = called(out->map_call, pat::kMap);
        out->map = map;
        return map && called(map + pat::kMapActionCall, pat::kMapAction) && shown(PAD_OF, pat::kPadOf);
    }

    bool hit(uint64_t *vt, Code *out) const {
        Slot guard;
        if (!in_slot(vt, pat::kHitSlot, pat::kHit, &out->hit) || !in_slot(vt, pat::kGuardSlot, pat::kGuard, &guard))
            return false;
        out->guard = guard.fn;
        return true;
    }

    bool damage(uint64_t *vt, Code *out) const {
        Slot hp;
        return in_slot(vt, pat::kDamageHpSlot, pat::kDamageHp, &hp) &&
               in_slot(vt, pat::kDamageSlot, pat::kDamage, &out->damage);
    }
};

}  // namespace

Code find(uint8_t *base, uint64_t loaded_at) {
    Code out;
    Search s = {};
    s.base = base, s.loaded_at = loaded_at, s.why = out.why;
    uint32_t text = 0, rdata = 0;
    if (!modkit::scan::section(base, ".text", &text, &s.text_size) ||
        !modkit::scan::section(base, ".rdata", &rdata, &s.rdata_size)) {
        s.fail("no code to search");
        return out;
    }
    s.text = base + text, s.rdata = base + rdata;
    modkit::scan::Pattern patterns[ANCHORS];
    for (int i = 0; i < ANCHORS; i++) modkit::scan::parse(kAnchors[i], &patterns[i]);
    modkit::scan::find(s.text, s.text_size, patterns, ANCHORS, s.found);
    out.offline_start = s.found[OFFLINE_START].count == 1;
    uint64_t *vt = s.vtable(pat::kPlayerDamage, pat::kDamageHpSlot);
    if (vt && s.player(&out) && s.input(&out)) s.hit(vt, &out);
    s.why = out.damage_why;
    if (vt) s.damage(vt, &out);
    return out;
}

}  // namespace gp::game
