// DLC that was bought: its files need the licence of the account that bought it, and this port has no keys and cannot use one (np.cpp). Used by the runtime (brought.cpp) and by the setup, which copies an update (launcher/src/app.cpp).
#pragma once
#include <cstring>
#include <filesystem>
#include <fstream>
namespace tmx::rt {
inline bool locked_dlc_left_out = false;                               // such files are not taken in from "updates or DLC" nor copied with an update, and the player is told: for a game that calls them damaged at every start. The game sets it before main
inline bool needs_licence(const std::filesystem::path& p) {            // the open head of a protected data file: "NPD", version, kind of licence (1 = asks the server, 2 = bought, 3 = free)
    char h[12] = {}; std::ifstream f(p, std::ios::binary); return f.read(h, 12) && !memcmp(h, "NPD", 4) && !h[8] && !h[9] && !h[10] && (h[11] == 1 || h[11] == 2);
}
}
