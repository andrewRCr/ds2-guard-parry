// SPDX-License-Identifier: MIT

// offline.cpp: whether the game's network is blocked

#include "core/offline.h"

#include <winsock2.h>
#include <windows.h>

namespace gp {

bool network_blocked() {
    // the game has the library loaded already. it is asked for by name, so the DLL doesn't import it.
    HMODULE sockets = GetModuleHandleW(L"ws2_32.dll");
    if (!sockets) return false;
    const auto start = (decltype(&WSAStartup))(void *)GetProcAddress(sockets, "WSAStartup");
    const auto end = (decltype(&WSACleanup))(void *)GetProcAddress(sockets, "WSACleanup");
    WSADATA data;
    if (!start || !end || start(MAKEWORD(2, 2), &data)) return start && end;
    end();
    return false;
}

}  // namespace gp
