// SPDX-License-Identifier: MIT

// rtti_test.cpp: tests of finding a vtable by its class's name, on a made-up image and, with --exe, on the real game

#include "core/rtti.h"

#include "../fakes.h"

using namespace gp;

static constexpr char NAME[] = ".?AVPlayerActionCtrl@@";
static constexpr uint32_t RDATA = 0x3000, DATA = 0x4000;  // the made-up image's

// a made-up image with one class: its type descriptor, its object locator, and the pointer to that before its vtable
struct OneClass : MadeUpImage {
    OneClass() {
        strcpy((char *)base + DATA + 0x110, NAME);
        locator(RDATA + 0x204, 0);
        pointer(RDATA + 0x400, RDATA + 0x204);
    }
    void locator(uint32_t at, uint32_t offset) const {
        const uint32_t l[] = {1, offset, 0, DATA + 0x100, 0, at};
        memcpy(base + at, l, sizeof l);
    }
    void pointer(uint32_t at, uint32_t to) const { *(uint64_t *)(base + at) = (uint64_t)base + to; }
    uint64_t *find(const char *name = NAME) const { return rtti::vtable(base, (uint64_t)base, name); }
};

static void finds_a_classs_vtable() {
    OneClass c;
    CHECK(c.find() == (uint64_t *)(c.base + RDATA + 0x408));
}

static void finds_no_class_that_isnt_there() {
    OneClass c;
    CHECK(!c.find(".?AVPlayerActionCtr@@"));
    CHECK(!c.find("PlayerActionCtrl@@"));
}

static void a_name_a_locator_or_a_vtable_found_twice_is_refused() {
    OneClass name, locator, vtable;
    strcpy((char *)name.base + DATA + 0x210, NAME);
    CHECK(!name.find());
    locator.locator(RDATA + 0x304, 0);
    CHECK(!locator.find());
    vtable.pointer(RDATA + 0x500, RDATA + 0x204);
    CHECK(!vtable.find());
}

static void the_vtable_of_a_second_base_doesnt_count() {
    OneClass c;
    c.locator(RDATA + 0x304, 8);  // 8 bytes into the object
    c.pointer(RDATA + 0x500, RDATA + 0x304);
    CHECK(c.find() == (uint64_t *)(c.base + RDATA + 0x408));
}

static void finds_the_real_games_classes() {
    uint8_t *img = real_game();
    if (!img) return;
    CHECK(rtti::vtable(img, EXE_BASE, NAME) == (uint64_t *)(img + 0x10e4968));
    CHECK(rtti::vtable(img, EXE_BASE, ".?AVPlayerDamageActionCtrl@@") == (uint64_t *)(img + 0x10c9ce8));
    CHECK(rtti::vtable(img, EXE_BASE, ".?AVChrPadManipulator@@") == (uint64_t *)(img + 0x10e3f18));
    VirtualFree(img, 0, MEM_RELEASE);
}

static const modkit::test::Case CASES[] = {
    CASE(finds_a_classs_vtable),
    CASE(finds_no_class_that_isnt_there),
    CASE(a_name_a_locator_or_a_vtable_found_twice_is_refused),
    CASE(the_vtable_of_a_second_base_doesnt_count),
    CASE(finds_the_real_games_classes),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv); }
