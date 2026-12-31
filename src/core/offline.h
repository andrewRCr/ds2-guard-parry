// SPDX-License-Identifier: MIT

// offline.h: whether the game's network is blocked, as Mod Engine's blockNetworkAccess=1 blocks it
//
// Guard Parry changes gameplay, so it is for offline play. Mod Engine makes Windows' sockets fail to start for the
// whole process, so starting them here shows whether it did.

#pragma once

namespace gp {

/// the process can't start Windows' sockets, so nothing in it reaches the network through them
bool network_blocked();

}  // namespace gp
