// Split-screen in the campaign. The game has a campaign for two, but only for two consoles. So player 2 gets a second copy of this program (the kit's second.h) that joins player 1's game over the game's own network play, inside this PC.
//
// Player 1's copy always hosts its campaign, for this PC only (src/online.cpp): a game that was begun without the login cannot be opened later. Alone in it everything is as before, also the pause.
// Player 2's copy finds its way by itself: START, one CROSS for the notice about saving, the login, then the function behind JOIN GAME of the friends' list with player 1's name. No list, no page of the menu.
// What the two halves show in their shape: src/shape.cpp. TMX_TRACE_SPLIT=1: each step goes into the log.
#include "splitscreen.h"
#include "copies.h"
#include "dialogs.h"
#include "game.h"
#include "input_second.h"
#include "online.h"
#include "own.h"
#include "pads.h"
#include "second.h"
#include "sound.h"
#include "../../launcher/src/pc_settings.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>
namespace tmx::rt { void stop_program(); void finish(int code, const char* why); }
namespace tmx::rt::split {
static std::mutex m_; static Choice now;
static std::string file_name() { return paths.user + "/splitscreen.ini"; }
static void read() { if (FILE* f = fopen(file_name().c_str(), "rb")) { char b[256]; while (fgets(b, sizeof b, f)) { u32 v; if (sscanf(b, " layout = %u", &v) == 1 && v < 3) now.layout = v; if (sscanf(b, " player2_sound = %u", &v) == 1) now.sound = v == 1; } fclose(f); } if (const char* e = getenv("TMX_SPLIT_LAYOUT")) now.layout = std::min(atoi(e), 2); if (const char* e = getenv("TMX_SPLIT_SOUND")) now.sound = *e == '1'; }
Choice choice() { std::lock_guard l(m_); return now; }
bool second() { return second::is(); } bool hosts() { return !second() && choice().layout; }
const std::string& key() { static const std::string k = [] { if (const char* e = getenv("TMX_SPLIT_KEY")) return std::string(e); if (second()) return std::string(); char b[17]; snprintf(b, sizeof b, "%016llX", (unsigned long long)copies::random()); return std::string(b); }(); return k; }
void change(const Choice& c) {
    bool turned; { std::lock_guard l(m_); turned = !now.layout != !c.layout; now = c; } if (FILE* f = fopen(file_name().c_str(), "wb")) { fprintf(f, "; Mercenaries 2: split-screen in the campaign. Also in the game: Options, Recomp.\nlayout = %u          ; 0: off. 1: side by side. 2: top and bottom\nplayer2_sound = %d   ; 1: player 2's half plays its sound effects too. Both hear the same world, so near each other it sounds double\n", c.layout, c.sound); fclose(f); }
    if (second()) { sound_set(c.sound && second::shown()); return; } if (c.layout) second::layout_set(c.layout); else second::end(); input::one_player(c.layout != 0); if (turned) online::split_changed();
}
static bool traced() { static const bool on = getenv("TMX_TRACE_SPLIT") != nullptr; return on; }

// ---- the game's places
static constexpr u32 NET = 0x115EDD0, GAME_STATE = 0x19B7288, PROFILE = 0x12BEE98, TOC = 0x104EB98; enum : u32 { SHELL = 0x51BFF7B1, IN_GAME = 0x57B5E35A, PAUSE = 0xC8192FE5, PDA = 0xFA62754E };      // the states: hashes of their names
static Own net_tick, session_lost, join_result, port_test, volumes; static std::atomic<bool> shell_open, menu_open; static std::string wanted_host;
static u32 word(const u8* m, u32 at) { return at ? (u32)ld32(m + at) : 0; }
static u32 state_of(const u8* m) { const u32 p = word(m, GAME_STATE); return p ? word(m, p + 4) : 0; }
bool in_shell(const u8* m) { return state_of(m) == SHELL; }
static u64 call(Ppu& c, u8* m, u32 at, u64 a, u64 b) {                 // a function of the game, from inside another one
    u64 r[32], lr = c.lr, ctr = c.ctr; double f[14]; memcpy(r, c.r, sizeof r); for (int i = 0; i < 14; i++) f[i] = c.f[i]; c.r[1] -= 0x100; c.r[2] = TOC; c.r[3] = a; c.r[4] = b; g_code[(at - g_code_begin) / 4](c, m); const u64 result = c.r[3]; memcpy(c.r, r, sizeof r); c.lr = lr; c.ctr = ctr; for (int i = 0; i < 14; i++) c.f[i] = f[i]; return result;
}
struct Net { u32 at, match, step; bool logged_in, hosts; };
static Net net(const u8* m) {
    Net n{}; n.at = word(m, NET); if (!n.at) return n; n.match = word(m, n.at + 0x144); if (!n.match) return n; n.step = word(m, n.match + 0x1C); const u32 login = word(m, n.match + 0x3C); n.logged_in = login && word(m, login + 0x24) == 2; n.hosts = n.logged_in && m[n.match + 0x7448] == 1 && m[n.at + 0xF189] == 1; return n;
}

// ---- player 1's copy
static std::atomic<bool> preparing, prepared;      // the second copy's folder: is being made, is ready
static std::string saves_of_player() { const std::string own = "/dev_hdd0/home/00000001"; return (paths.saves.empty() ? paths.user + own : paths.saves) + "/savedata"; }

// Player 2's own saved games lie in user/player2. The first time they begin with a copy of player 1's newest one: money, fuel and options, but another character
static void prepare() {
    namespace fs = std::filesystem; std::error_code e; const fs::path to = fs::path(paths.user) / "player2/dev_hdd0/home/00000001/savedata"; fs::create_directories(to, e); bool there = false; for (auto& x : fs::directory_iterator(to, e)) there |= x.path().filename().string().starts_with("BLUS30056") && x.path().filename().string().find('~') == std::string::npos;
    for (int round = 0; !there && round < 5; round++) {                 // player 1's game may be saving right now
        fs::path newest; fs::file_time_type at{}; for (auto& x : fs::directory_iterator(saves_of_player(), e)) { const std::string n = x.path().filename().string(); if (!n.starts_with("BLUS30056") || n.find('~') != n.npos) continue; std::error_code e2; const auto t = fs::last_write_time(x.path() / "SYS-DATA", e2); if (!e2 && fs::file_size(x.path() / "SYS-DATA", e2) == 0x3458 && (newest.empty() || t > at)) newest = x.path(), at = t; }
        if (newest.empty()) break; const fs::path half = to / "~half"; std::error_code e3; fs::remove_all(half, e3); e3.clear(); fs::copy(newest, half, fs::copy_options::recursive, e3); if (e3 || fs::file_size(half / "SYS-DATA", e3) != 0x3458 || e3) { Sleep(300); continue; }
        if (FILE* f = fopen((half / "SYS-DATA").string().c_str(), "r+b")) { u8 was = 0; fseek(f, 0x49, SEEK_SET); if (fread(&was, 1, 1, f) == 1) { const u8 other = was == 1 ? 2 : 1; fseek(f, 0x49, SEEK_SET); fwrite(&other, 1, 1, f); } fclose(f); } fs::rename(half, to / newest.filename(), e3); if (!e3) { there = true; log("player 2: the saved game %s is the beginning of player 2's own", newest.filename().string().c_str()); }
    }
    fs::remove_all(to / "~half", e); if (!there) log("player 2: player 1 has no saved game yet, so player 2 begins without one"); prepared = true;
}
bool reserved() { return preparing || second::step() == second::STARTS; }
static void launch() {
    const online::Choice o = online::choice(); second::Variables v{ { "TMX_ONLINE", "1" }, { "TMX_ONLINE_HERE", "1" }, { "TMX_ONLINE_NAME", "Player2" }, { "TMX_ONLINE_ADDRESS", "" }, { "TMX_ONLINE_PORT", std::to_string(o.port) }, { "TMX_SPLIT_KEY", key() }, { "TMX_SPLIT_SOUND", choice().sound ? "1" : "0" }, { "TMX_SOUND", "0" } };
    for (auto [variable, name] : { std::pair{ "TMX_RESOLUTION", "resolution" }, { "TMX_VSYNC", "vsync" }, { "TMX_SCALE", "supersampling" }, { "TMX_LANGUAGE", "language" } }) if (const std::string x = pc::value(name); !x.empty()) v.push_back({ variable, x }); v.push_back({ "TMX_FPS", "60" });
    for (const char* n : { "TMX_TRACE_SPLIT", "TMX_TRACE_ONLINE", "TMX_STATS", "TMX_PICTURES", "TMX_SHOT_AT", "TMX_SHOT_WINDOW" }) if (const char* e = getenv(n)) v.push_back({ n, e }); if (const char* e = getenv("TMX_SHOT")) v.push_back({ "TMX_SHOT", std::string(e) + "/player2" });      // for tests
    if (!second::begin(v, choice().layout)) { notice("Player 2 cannot join: the second copy does not start"); input::second_end(); }
}
static u32 row_waits_until; static u32 seconds_now() { return (u32)(micros() / 1000000); }
static void trace(const Net& n, u32 s) { static u32 a, b; static bool l, h; if (traced() && (n.step != a || s != b || n.logged_in != l || n.hosts != h)) { a = n.step; b = s; l = n.logged_in; h = n.hosts; log("split-screen: step %u, state %08X, logged in %d, hosts %d", n.step, s, l, h); } }
static void first_tick(Ppu& c, u8* m) {
    static u32 joins; static second::Step was; static bool told_wait; const u32 s = state_of(m); const Net n = net(m); trace(n, s); const Choice o = choice(); const second::Step step = second::step(); const input::SecondState p = input::second_state();
    const bool in_level = s == IN_GAME || s == PAUSE || s == PDA; static bool open, armed; const bool any = seconds_now() < row_waits_until; if (const bool want = o.layout && in_level; want != open || any != armed) { open = want; armed = any; input::second_wanted(want, any); }
    if (p.joins != joins) {
        joins = p.joins; row_waits_until = 0; if (!n.hosts) { notice(n.logged_in ? "Player 2 can join after the next loading" : "Player 2 cannot join: this game was started before the sign-in. Load it again"); log("player 2: START, but this game is not open (step %u, logged in %d)", n.step, n.logged_in); input::second_end(); }
        else if (online::place_taken()) { notice("Player 2 cannot join: another player is in this game"); input::second_end(); }
        else if (!preparing.exchange(true)) { notice_stays("Player 2 is joining..."); told_wait = true; prepared = false; std::thread(prepare).detach(); }
    }
    if (preparing && prepared) { preparing = false; if (p.joined) launch(); }
    if (step != second::NOBODY && (p.leaves || s == SHELL)) second::end();      // SHELL: player 1 is in the main menu again
    if (step == second::PLAYS && was != step) { notice_stays(""); told_wait = false; notice("Player 2 has joined"); }
    if (step == second::NOBODY && was != step) { if (told_wait) notice_stays(""); told_wait = false; const std::string w = second::last_word(); notice(w.empty() || w == "bye" ? "Player 2 has left" : "Player 2 has left: " + w); }
    if (told_wait && second::step() == second::NOBODY && !preparing) { notice_stays(""); told_wait = false; } was = step; if (step == second::NOBODY) online::later(); (void)c;
}

// ---- player 2's copy
static enum { TITLE, NOTICE, LOGIN, JOIN, WAITS, PLAY, LEAVING, GONE } at = TITLE; static double since, pressed; static u32 tries, refused; static bool left_well;
static void to(int next, const char* what) { at = (decltype(at))next; since = seconds(); log("player 2: %s", what); }
static void leave(Ppu& c, u8* m, const char* why) { if (at >= LEAVING) return; const Net n = net(m); second::goodbye(why); if (n.logged_in && n.step == 0xC) call(c, m, 0xE3B38, n.at, 0); else left_well = true; to(LEAVING, "leaves the game"); }
static void second_tick(Ppu& c, u8* m) {
    const Net n = net(m); const u32 s = state_of(m); const double t = seconds(), here = t - since;
    trace(n, s);
    if (at < LEAVING && second::leave_asked()) return leave(c, m, "bye"); if (at < PLAY && t > 150) return leave(c, m, "it took too long");
    switch (at) {
    case TITLE: if (menu_open) return to(NOTICE, "the main menu is there"); if (shell_open && t - pressed > 0.5) { pressed = t; pads_tap(PAD_START, 0); } return;
    case NOTICE: if (n.step >= 2) return to(LOGIN, "signs in"); if (here > 0.7 && t - pressed > 1.5) { pressed = t; pads_tap(PAD_CROSS, 0); } return;
    case LOGIN: if (n.step == 1 && here > 1) return leave(c, m, "the sign-in failed"); wanted_host = online::split_host(); if (!(n.step == 4 && n.logged_in && m[n.at + 0x158] && !wanted_host.empty())) { pressed = t; return; } if (t - pressed > 0.3) to(JOIN, "is signed in"); return;
    case JOIN: { if (here < (tries ? 4 : 0)) return; if (tries++ == 3) return leave(c, m, "the game did not let player 2 in"); static const u32 text = library_memory.take(0x40, 16); snprintf((char*)m + text, 0x40, "%s", wanted_host.c_str()); call(c, m, 0xEB820, n.at, text); if (net(m).step == 0xB) to(WAITS, "asks to come in"); else to(JOIN, "the game does not begin to join yet"); return; }
    case WAITS: if (n.step == 0xC && s == IN_GAME) { if (t - pressed < 1) return; to(PLAY, "is in the game"); second::plays(); if (choice().sound) sound_set(true); return; } pressed = t; if (refused) { refused = 0; to(JOIN, "was not let in"); } return;
    case PLAY: if (s == SHELL) leave(c, m, "bye"); return;
    case LEAVING: if (left_well ? here > 0.1 : (n.step != 0xC && here > 0.5) || here > 2) { to(GONE, "is out"); std::thread([] { finish(0, "player 2 has left"); }).detach(); } return;
    default: return; }
}
static TM_FUNC(own_tick) { net_tick(c, m); if (second()) second_tick(c, m); else first_tick(c, m); }
static TM_FUNC(own_lost) {                                            // (kind, more): the box "You have been disconnected" and its like. Player 2's copy has nothing to say to it: it ends
    const u32 kind = (u32)c.r[3]; if (second()) { log("player 2: the session is over, kind %u", kind); if (kind == 1 || kind == 2) { left_well = true; if (at < LEAVING) { second::goodbye(at == PLAY ? "bye" : "the connection was lost"); to(LEAVING, "the game is over"); } return; } } session_lost(c, m); }
static TM_FUNC(own_result) { if (second()) { const u32 r = (u32)c.r[4]; if (r && !m[r]) { refused = 1; log("player 2: not let in, reason %u", word(m, r + 4)); } } join_result(c, m); }
// The game asks the router for four seconds at each login, and player 1's copy asks for this PC only. A shorter wait: nobody answers there anyway, and the login is over before a level can be started
static TM_FUNC(own_port_test) { if ((u32)c.r[5] == 0xFA0 && (second() || !online::choice().play)) c.r[5] = 50; port_test(c, m); }
static TM_FUNC(own_volumes) { if (second()) { const u32 v = (u32)c.r[4]; st32(m + v + 4, 0); st32(m + v + 8, 0); } volumes(c, m); }      // (sound, { effects, music, speech }): music and speech come from player 1's copy
void film(const std::string& name) { if (second() && name.find("shell.gfx") != name.npos) shell_open = true; }
void file(const std::string& guest) { if (second() && !menu_open && guest.find("SHELL_MAINMENU") != guest.npos) menu_open = true; }
u32 rate_most() { return second() || second::step() == second::NOBODY ? 0 : 60; }
std::string state() { if (second()) return "Leave"; const second::Step s = second::step(); return s == second::NOBODY && !preparing && !choice().layout ? "Split-Screen is off" : s == second::PLAYS ? "Playing" : s == second::LEAVES ? "Leaving" : s == second::STARTS || preparing ? "Joining" : seconds_now() < row_waits_until ? "Press START now" : "Press START"; }
void press() { if (second()) { if (auto* s = input::second_shared()) s->leaves = 1; return; } const second::Step s = second::step(); if (s == second::NOBODY) { if (choice().layout && !preparing) row_waits_until = seconds_now() + 15; } else second::end(); }
void ready() {
    if (second() && (!paths.saves.empty() || paths.user.find("/player2") == std::string::npos)) stop("player 2's copy has no folder of its own");      // it must never write player 1's saved games
    read(); if (!second()) input::one_player(now.layout != 0); net_tick.take(0xEA468, own_tick); session_lost.take(0x5C2B98, own_lost); join_result.take(0xEDFE8, own_result); port_test.take(0xC86C14, own_port_test); volumes.take(0x584140, own_volumes);
}
}
