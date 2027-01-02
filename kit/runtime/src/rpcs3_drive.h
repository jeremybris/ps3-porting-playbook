// The hard disk of the player's RPCS3, its folder dev_hdd0: game/FOLDER is something that is installed, of any game, and home/USER/exdata/CONTENT.rap a licence. What is known of it here is used by the runtime (brought.cpp) and by the setup (launcher/src/sources.cpp) alike.
// Only read, never written. What RPCS3 goes by was read in its source: an update is game/TITLE_ID whose PARAM.SFO has the title id of the disc and CATEGORY GD; everything else of CATEGORY GD with that title id is DLC or what the game has installed itself
#pragma once
#include "licence.h"
#include <cstdint>
#include <system_error>
namespace tmx::rt {
inline bool on_disk_whole(const std::string& category) { return !category.empty() && category != "DG" && category != "GD"; }      // PARAM.SFO: DG is a disc, GD belongs to a disc game, and the others (HG mostly) are games that lie on the hard disk as a whole
inline bool from_package(const std::filesystem::path& folder) {        // or only made by the game itself, which the port does again? Seen in an installation of 16 games: what came out of a package has PS3LOGO.DAT, what a game has made itself never has. A program and protected files come out of packages only
    namespace fs = std::filesystem; std::error_code e; if (fs::is_regular_file(folder / "PS3LOGO.DAT", e) || fs::is_regular_file(folder / "USRDIR/EBOOT.BIN", e)) return true;
    for (auto i = fs::recursive_directory_iterator(folder, fs::directory_options::skip_permission_denied, e); !e && i != fs::recursive_directory_iterator(); i.increment(e)) { const std::wstring x = i->path().extension().wstring(); if (x.size() == 5 && (x[2] | 32) == L'd' && (x[3] | 32) == L'a' && (x[4] | 32) == L't' && ((x[1] | 32) == L'e' || (x[1] | 32) == L's') && !protected_content(i->path()).empty()) return true; } return false;
}
inline std::string program_content(const std::filesystem::path& p) {   // the content whose licence an encrypted program needs: one from the PlayStation Store that was bought. Empty: none, as for every disc. It stands in the open part: a list of blocks { kind, length, more }, of which kind 3 has the same head as a protected data file
    char h[0x68] = {}; std::ifstream f(p, std::ios::binary); if (!f.read(h, sizeof h) || memcmp(h, "SCE", 4)) return {}; auto number = [](const char* b, int n) { uint64_t v = 0; for (int i = 0; i < n; i++) v = v << 8 | (unsigned char)b[i]; return v; };
    uint64_t at = number(h + 0x58, 8); const uint64_t end = at + number(h + 0x60, 8); for (int k = 0; k < 16 && end > at && at + 0x50 <= end; k++) { char b[0x50] = {}; if (!f.seekg((std::streamoff)at) || !f.read(b, sizeof b)) return {}; const uint64_t n = number(b + 4, 4); if (number(b, 4) != 3) { if (n < 16) return {}; at += n; continue; }
        if (memcmp(b + 16, "NPD", 4) || (number(b + 24, 4) != 1 && number(b + 24, 4) != 2)) return {}; const std::string s(b + 32, strnlen(b + 32, 48)); return s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == s.npos ? s : std::string(); } return {};
}
inline std::filesystem::path find_licence(const std::filesystem::path& place, const std::string& content) {      // in a dev_hdd0, or in a folder where the player has put it (and a little below)
    namespace fs = std::filesystem; std::error_code e; if (place.empty() || content.empty()) return {}; const std::string name = content + ".rap"; auto right = [](const fs::path& p) { std::error_code x; return fs::is_regular_file(p, x) && fs::file_size(p, x) == 16; };
    for (auto i = fs::directory_iterator(place / "home", fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) if (right(i->path() / "exdata" / name)) return i->path() / "exdata" / name; if (right(place / name)) return place / name;
    std::error_code d; if (!fs::is_directory(place / "home", d)) { e.clear(); for (auto i = fs::recursive_directory_iterator(place, fs::directory_options::skip_permission_denied, e); !e && i != fs::recursive_directory_iterator(); i.increment(e)) { if (i.depth() > 2) i.disable_recursion_pending(); std::error_code x; if (i->is_directory(x) && right(i->path() / name)) return i->path() / name; } } return {};
}
}
