// SPDX-License-Identifier: MIT

// offline_test.cpp: tests of noticing that the network is blocked

#include "core/offline.h"

#include <windows.h>

#include "arc-modkit/patch.h"
#include "arc-modkit/test.h"

using namespace gp;

static void sockets_that_start_arent_blocked() {
    CHECK(!network_blocked());  // no sockets library in this program yet
    CHECK(LoadLibraryW(L"ws2_32.dll") != nullptr);
    CHECK(!network_blocked());
}

static void sockets_that_cant_start_are_blocked() {
    HMODULE sockets = LoadLibraryW(L"ws2_32.dll");
    void *start = (void *)GetProcAddress(sockets, "WSAStartup");
    // mov eax, 10091 (WSASYSNOTREADY); ret: what Mod Engine's block makes of it
    static const uint8_t blocked[] = {0xb8, 0x6b, 0x27, 0, 0, 0xc3};
    uint8_t was[sizeof blocked];
    memcpy(was, start, sizeof was);
    CHECK(modkit::write_code(start, blocked, sizeof blocked));
    CHECK(network_blocked());
    CHECK(modkit::write_code(start, was, sizeof was));
    CHECK(!network_blocked());
}

static const modkit::test::Case CASES[] = {
    CASE(sockets_that_start_arent_blocked),
    CASE(sockets_that_cant_start_are_blocked),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv); }
