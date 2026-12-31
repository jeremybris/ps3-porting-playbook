// Two-player games between PCs: the player's choice (user/online.ini), the socket and the places of the game that need a hand. How it works as a whole: STATE.md, "Online".
#include "online.h"
#include "copies.h"
#include "game.h"
#include "net_wire.h"
#include "own.h"
#include "second.h"
#include "splitscreen.h"
#include <cstring>
#include <mutex>
#include <thread>
namespace tmx::rt::online {
constexpr u32 PORT = 27856; static std::mutex m; static Choice now; static const char* const FITS = "Mercenaries 2 BLUS30056, 2";      // copies whose messages differ get another number here
static std::string file_name() { return paths.user + "/online.ini"; }
static std::string name_of(const std::string& s) { std::string r; for (char c : s) if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_') r += c; return r.substr(0, 16); }      // as names on the console were
static std::string address_of(const std::string& s) { std::string r; for (char c : s) if (c > 32 && c < 127 && c != ';' && c != '=') r += c; return r.size() > 100 ? "" : r; }
static void read() {
    Choice c; if (FILE* f = fopen(file_name().c_str(), "rb")) { char b[512]; while (fgets(b, sizeof b, f)) { std::string l = b; l = l.substr(0, l.find(';')); const size_t e = l.find('='); if (e == l.npos) continue; const std::string n = name_of(l.substr(0, e)), v = l.substr(e + 1); if (n == "play") c.play = atoi(v.c_str()) == 1; if (n == "name") c.name = name_of(v); if (n == "address") c.address = address_of(v); if (n == "port") c.port = (u32)atoi(v.c_str()); } fclose(f); }
    if (const char* e = getenv("TMX_ONLINE")) c.play = *e == '1'; if (const char* e = getenv("TMX_ONLINE_NAME")) c.name = name_of(e); if (const char* e = getenv("TMX_ONLINE_ADDRESS")) c.address = address_of(e); if (const char* e = getenv("TMX_ONLINE_PORT")) c.port = (u32)atoi(e);
    if (c.name.size() < 3) c.name = "Merc" + std::to_string(1000 + (micros() ^ GetCurrentProcessId()) % 9000); if (c.port < 1024 || c.port > 65000) c.port = PORT; now = c;
}
static void write(const Choice& c) {
    FILE* f = fopen(file_name().c_str(), "wb"); if (!f) { log("online.ini cannot be written"); return; }
    fprintf(f, "; Mercenaries 2: games for two between PCs. Also in the game: Options, Recomp.\nplay = %d                  ; 1: this copy can be found by others and can join them. 0: nothing is sent or received\nname = %s           ; 3 to 16 letters, digits, - or _: what the other player sees. Counts from the next start on\naddress = %s                 ; the other player's address, for playing over the internet. Empty: only the local network\nport = %u              ; UDP. For the internet the one who hosts lets it through the router (or both enter each other's address)\n", c.play, c.name.c_str(), c.address.c_str(), c.port); fclose(f);
}
Choice choice() { std::lock_guard l(m); return now; }
// Split-screen needs the same service, but only inside this PC: with Online Play off nobody else hears of it, and Windows has nothing to ask
static std::atomic<bool> waits_; static void apply() { if (second::step() != second::NOBODY) { waits_ = true; return; } const Choice c = choice(); if ((c.play || split::hosts()) && copies::start({ FITS, c.name, c.play ? c.address : "", c.port, !c.play || getenv("TMX_ONLINE_HERE") != nullptr })) { static std::once_flag once; std::call_once(once, [] { net_out = copies::packet; std::thread(serve).detach(); }); net_online(true, c.name); } else { net_online(false); copies::stop(); } }
void split_changed() { if (!choice().play && split::hosts() && !net_is_online()) apply(); }      // switched off, the service stays: it sends nothing out of this PC, and a level that is hosted on it must not lose it
void later() { if (second::step() == second::NOBODY && waits_.exchange(false)) apply(); }
void change(const Choice& c) {
    bool only_address; { std::lock_guard l(m); only_address = now.play == c.play && now.name == c.name && now.port == c.port; if (now.play == c.play && now.name == c.name && now.address == c.address && now.port == c.port) return; now = c; } write(c); if (!c.play && second::step() != second::NOBODY) copies::stay_here(); if (!only_address) apply(); else if (c.play) copies::friend_at(c.address);
}
// "a.b.c.d", and perhaps ":port". Anything else in the clipboard is not looked at any further: "report.docx" could be a name on the internet too, and would be asked for there. Such a name can be written into online.ini
static std::string in_clipboard() {
    std::string s; if (!OpenClipboard(nullptr)) return s; if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (const wchar_t* w = (const wchar_t*)GlobalLock(h)) { for (; *w && s.size() < 128; w++) if (*w < 128) s += (char)*w; else { s.clear(); break; } GlobalUnlock(h); } CloseClipboard();
    while (!s.empty() && (u8)s.back() <= 32) s.pop_back(); while (!s.empty() && (u8)s[0] <= 32) s.erase(0, 1); std::string host = s, port; if (const size_t c = s.find(':'); c != s.npos) host = s.substr(0, c), port = s.substr(c + 1);
    bool digits = !host.empty(); u32 points = 0, part = 0, value = 0; for (char x : host) { const bool d = x >= '0' && x <= '9'; if (!d && x != '.' && x != '-' && !((x | 32) >= 'a' && (x | 32) <= 'z')) return {}; if (x == '.') { if (!part) return {}; points++; part = value = 0; } else part++, value = value * 10 + (d ? x - '0' : 0), digits &= d && part < 4 && value < 256; }
    if (points != 3 || !part || !digits) return {}; if (s.find(':') != s.npos) { if (port.empty() || port.size() > 5) return {}; for (char x : port) if (x < '0' || x > '9') return {}; const int n = atoi(port.c_str()); if (n < 1 || n > 65535) return {}; } return s;
}
std::string shown_address() { const Choice c = choice(); return c.address.empty() ? "Local network" : c.address.size() > 22 ? c.address.substr(0, 20) + ".." : c.address; }
bool step_address(int way) {
    static std::string kept; Choice c = choice(); if (!c.address.empty() && c.address != in_clipboard()) kept = c.address; std::vector<std::string> all{ "" }; if (!kept.empty()) all.push_back(kept); if (const std::string s = in_clipboard(); !s.empty() && s != kept) all.push_back(s);
    size_t i = 0; for (size_t k = 0; k < all.size(); k++) if (all[k] == c.address) i = k; c.address = all[(i + all.size() + way) % all.size()]; const bool other = c.address != choice().address; if (other) change(c); return other;
}
std::string state() { if (!choice().play) return "off"; if (!net_is_online()) return "no port is free"; const std::string s = serving(); const size_t n = copies::neighbours().size(); const u32 p = copies::port(); return (s.empty() ? "not signed in yet" : s) + (p && p != choice().port ? ", on UDP port " + std::to_string(p) : "") + (n ? ", " + std::to_string(n) + (n == 1 ? " other player found" : " other players found") : ", no other player found yet"); }

// ---- the game's places. EA's library stays as it is and talks to the service
static Own start_ea, login, may_come;
static TM_FUNC(own_start_ea) {                                        // (client, ...): makes EA's library and says where its servers are. [client] -> +6C port, +B8 name[64], +178 without encryption
    const u32 client = (u32)c.r[3]; start_ea(c, m); const u32 ea = ld32(m + client); if (!ea) return; strcpy((char*)m + ea + 0xB8, "127.0.0.1"); st32(m + ea + 0x6C, FESL); m[ea + 0x178] = 1;
}
static TM_FUNC(own_login) {                                           // (client + C, language, country). The name was read at the start of the program, when the player may not have been online yet
    const u32 at = (u32)c.r[3] - 0xC + 0x1C7; const std::string n = net_player(); if (!n.empty()) { memset(m + at, 0, 17); memcpy(m + at, n.data(), n.size()); } login(c, m);
}
static u64 virtual_call(Ppu& c, u8* m, u32 object, u32 slot, std::initializer_list<u64> more = {}) {      // a virtual function of the game
    const u32 f = ld32(m + ld32(m + object) + slot); int i = 3; c.r[i++] = object; for (u64 x : more) c.r[i++] = x; c.r[2] = ld32(m + f + 4); g_code[(ld32(m + f) - g_code_begin) / 4](c, m); return c.r[3];
}
// (listener, name, number, player): the host's game says who may come in. "Friends", which is how every profile begins, asks the list of friends, which knows somebody only after a while.
// Whoever finds this copy is on the same network or was told its address and counts as a friend, so everybody may come; "invitation only" is seen to by the service (JOIN)
static TM_FUNC(own_may_come) {
    u64 r[32], lr = c.lr; memcpy(r, c.r, sizeof r); const u32 player = (u32)c.r[6]; c.r[1] -= 0x100; const u64 toc = c.r[2]; g_code[(0xBAF7A0 - g_code_begin) / 4](c, m); const u32 hub = (u32)c.r[3]; u32 games = 0, game_ = 0; if (hub) games = (u32)virtual_call(c, m, hub, 0x44); if (games) game_ = (u32)virtual_call(c, m, games, 0x48);
    if (game_) virtual_call(c, m, game_, 0x64, { (u64)(s64)(s32)player, 1, 0 }); c.r[2] = toc; memcpy(c.r, r, sizeof r); c.lr = lr; if (!game_) may_come(c, m);
}
void ready() { start_ea.take(0x880BD8, own_start_ea); login.take(0x87FCF8, own_login); may_come.take(0x8874C8, own_may_come); read(); { FILE* f = fopen(file_name().c_str(), "rb"); if (f) fclose(f); else write(now); } apply(); }
}
