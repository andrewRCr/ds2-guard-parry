// SPDX-License-Identifier: MIT

// rtti.cpp: finding a class's vtable by the class's name

#include "core/rtti.h"

#include <string.h>

#include "arc-modkit/scan.h"

namespace gp::rtti {
namespace {

constexpr uint32_t NAME_AT = 0x10;  // a type descriptor's name, after its own vtable pointer and a spare one

// an object locator, for a 64-bit image
struct Locator {
    uint32_t signature;   // 1
    uint32_t offset;      // the vtable's offset in the object: 0 for the class's first
    uint32_t cd_offset;
    uint32_t type;        // the type descriptor's RVA
    uint32_t hierarchy;
    uint32_t self;        // the locator's own RVA
};

// the one place in a section where test passes, looking every `step` bytes with room for `size`; its RVA, or 0
template <class Test>
uint32_t only(const uint8_t *base, const char *section, uint32_t step, uint32_t size, Test test) {
    uint32_t at = 0, n = 0, found = 0;
    if (!modkit::scan::section(base, section, &at, &n)) return 0;
    for (uint32_t end = at + n; at + size <= end; at += step) {
        if (!test(at)) continue;
        if (found) return 0;
        found = at;
    }
    return found;
}

}  // namespace

uint64_t *vtable(uint8_t *base, uint64_t loaded_at, const char *name) {
    const uint32_t length = (uint32_t)strlen(name) + 1;
    const uint32_t name_at =
        only(base, ".data", 8, length, [&](uint32_t at) { return !memcmp(base + at, name, length); });
    if (name_at < NAME_AT) return nullptr;
    const uint32_t locator = only(base, ".rdata", 4, sizeof(Locator), [&](uint32_t at) {
        Locator l;
        memcpy(&l, base + at, sizeof l);
        return l.type == name_at - NAME_AT && l.self == at && l.signature == 1 && !l.offset;
    });
    if (!locator) return nullptr;
    const uint32_t before = only(base, ".rdata", 8, 16, [&](uint32_t at) {
        uint64_t to;
        memcpy(&to, base + at, sizeof to);
        return to == loaded_at + locator;
    });
    return before ? (uint64_t *)(base + before + 8) : nullptr;
}

}  // namespace gp::rtti
