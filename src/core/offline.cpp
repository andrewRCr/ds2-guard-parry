// SPDX-License-Identifier: MIT

// offline.cpp: keeps the game offline
//
// the game's every connection goes through its exe's import table, where modkit's network.h refuses those that leave
// this computer. the sockets still start: with Mod Engine's own block they don't, and the game crashes over that as it
// quits. the game first looks for its server at the title screen, long after this has run.

#include "core/offline.h"

#include "arc-modkit/log.h"
#include "arc-modkit/network.h"

namespace gp {
namespace {

void on_refused(const char *call, const char *host) {
    modkit::log::line(1, "kept offline: refused the game's %s%s%s", call, host ? " of " : "", host ? host : "");
}

}  // namespace

void keep_offline(uint8_t *exe) {
    const char *open = modkit::network::block(exe, on_refused);
    // each tried through the game's own pointers, which sends nothing
    const modkit::network::Refused r = modkit::network::refused(exe);
    if (!open && r.calls && r.refused == r.calls)
        modkit::log::line(1, "the game is kept offline (its own connections, %d of %d refused)", r.refused, r.calls);
    else
        modkit::log::line(1, "the game is NOT kept offline (%s; %d of %d refused). Guard Parry is for offline play: "
                             "see \"Playing offline\" in its readme", open ? open : "changed by another mod",
                          r.refused, r.calls);
}

}  // namespace gp
