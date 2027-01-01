// What takes the place of a file that the player's copy of the disc lacks (`borrowed` and `blank` in [disc] of game.txt). Nothing is written: the program makes it up while the game reads (files.cpp). The setup looks here too, to say what is missing (launcher/src/sources.cpp).
#pragma once
#include "game_file.h"
namespace tmx {
inline bool same_path(const std::string& a, const std::string& b) { auto low = [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }; if (a.size() != b.size()) return false; for (size_t i = 0; i < a.size(); i++) if (low(a[i]) != low(b[i])) return false; return true; }
// Some programs that copy a disc leave one dot in a name: VOICE.ENGLISH.PWS is VOICE_ENGLISH.PWS then. Empty: the name has only one
inline std::string one_dot(const std::string& path) { std::string s = path; const size_t name = s.rfind('/') + 1, dot = s.rfind('.'); if (dot == s.npos || dot < name) return {}; for (size_t i = name; i < dot; i++) if (s[i] == '.') s[i] = '_'; return s == path ? std::string() : s; }
struct Substitute { enum What { NONE, RENAMED, BORROWED, MADE } what = NONE; std::string from; const GameFile::StandIn* made = nullptr; };      // from: the file of the disc that is read instead
// For a file that is not there. there(path): is this one on the disc? Only for files that game.txt names; for any other one the game has to hear that it is missing
template <class F> Substitute substitute(const GameFile& g, const std::string& path, F there) {
    bool named = false; for (auto& x : g.needed) named |= same_path(x, path); for (auto& x : g.stand_ins) named |= same_path(x.path, path); if (!named) return {};
    if (const std::string o = one_dot(path); !o.empty() && there(o)) return { Substitute::RENAMED, o, nullptr };
    for (auto& x : g.stand_ins) if (same_path(x.path, path)) { if (x.from.empty()) return { Substitute::MADE, {}, &x }; if (there(x.from)) return { Substitute::BORROWED, x.from, nullptr }; if (const std::string o = one_dot(x.from); !o.empty() && there(o)) return { Substitute::BORROWED, o, nullptr }; } return {};
}
}
