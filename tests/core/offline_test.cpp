// SPDX-License-Identifier: MIT

// offline_test.cpp: tests of keeping the game offline (core/offline.cpp), on this program's own imports and on the
// game's. which calls are refused is tested in arc-modkit
//
//   offline_test.exe [--exe <DarkSoulsII.exe>] [case ...]

#include <winsock2.h>

#include "core/offline.cpp"

#include "../fakes.h"

using namespace gp;

static void this_programs_connections_are_refused() {
    WSADATA data;
    CHECK(!WSAStartup(MAKEWORD(2, 2), &data));
    keep_offline((uint8_t *)GetModuleHandleW(nullptr));
    sockaddr_in a = {};
    a.sin_family = AF_INET, a.sin_port = htons(50031);
    a.sin_addr.s_addr = htonl(0xc0000201);  // 192.0.2.1, kept for examples
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(s != INVALID_SOCKET);
    CHECK(connect(s, (const sockaddr *)&a, sizeof a) == SOCKET_ERROR && WSAGetLastError() == WSAENETUNREACH);
    closesocket(s);
}

static void every_way_out_of_the_real_game_is_refused() {
    uint8_t *img = real_game();
    if (!img) return;
    CHECK(!modkit::network::block(img));
    // connect, sendto, getaddrinfo, gethostbyname and gethostbyaddr, all it imports that reach out
    const modkit::network::Refused r = modkit::network::refused(img);
    CHECK(r.calls == 5 && r.refused == 5);
    VirtualFree(img, 0, MEM_RELEASE);
}

static const modkit::test::Case CASES[] = {
    CASE(this_programs_connections_are_refused),
    CASE(every_way_out_of_the_real_game_is_refused),
};

int main(int argc, char **argv) { return modkit::test::run(CASES, argc, argv); }
