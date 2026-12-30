// DLC that was bought: its files need the licence of the account that bought it, a file NAME.rap. This port has no keys: with that licence the player's own RPCS3 unlocks them (brought.cpp). Used by the runtime (brought.cpp) and by the setup, which copies an update (launcher/src/app.cpp).
#pragma once
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
namespace tmx::rt {
inline bool locked_dlc_left_out = false;                               // such files are not taken in without their licence from "updates or DLC", nor copied with an update, and the player is told: for a game that calls them damaged at every start. The game sets it before main
inline bool needs_licence(const std::filesystem::path& p) {            // the open head of a protected data file: "NPD", version, kind of licence (1 = asks the server, 2 = bought, 3 = free)
    char h[12] = {}; std::ifstream f(p, std::ios::binary); return f.read(h, 12) && !memcmp(h, "NPD", 4) && !h[8] && !h[9] && !h[10] && (h[11] == 1 || h[11] == 2);
}
inline std::string protected_content(const std::filesystem::path& p) { // the content that a protected data file, bought or free, belongs to: as a console names it, and nothing that leads elsewhere, for it becomes the name of a file. Else empty
    char h[0x40] = {}; std::ifstream f(p, std::ios::binary); if (!f.read(h, sizeof h) || memcmp(h, "NPD", 4)) return {}; const std::string s(h + 16, strnlen(h + 16, 48)); return s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == s.npos ? s : std::string();
}
struct Bought { std::string content; unsigned long long bytes = 0; };  // the content that the licence is for, which is the name of the .rap file, and how long the file is once it is unlocked
inline Bought bought(const std::filesystem::path& p) {                 // empty: no licence is needed
    Bought b; char h[0x90] = {}; if (!needs_licence(p)) return b; std::ifstream f(p, std::ios::binary); if (!f.read(h, sizeof h)) return b; b.content = protected_content(p); for (int i = 0; i < 8; i++) b.bytes = b.bytes << 8 | (unsigned char)h[0x88 + i]; return b;
}
}
