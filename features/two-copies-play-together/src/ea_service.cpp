// What EA's servers used to answer, for this one player and inside this program: the login (Fesl), the list of games and joining (Theater) and the messages (Messenger). The game talks to it over connections that exist
// only in memory (net_wire.h). Each copy has its own service; two of them talk to each other through copies.h, and only about hosting, inviting, joining and leaving. Every copy that is found counts as a friend. Once two are connected, the game's own packets go from copy to copy.
//
// The meaning of the messages: read in the game's own program (analysis/online), and server.py of github.com/loganw234/Mercenaries2 (MIT licence, by loganw234), the server for the PC version, as a second source. No code of it is used.
//
// A message: 4 letters, a word (Fesl: number of the question in the lower 24 bits; the others: 0, or an error), the whole length, all big endian; then lines "key=value" and a zero.
#include "splitscreen.h"
#include "online.h"
#include "copies.h"
#include "net_wire.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
namespace tmx::rt::online {
using Fields = std::vector<std::pair<std::string, std::string>>;
static std::string get(const Fields& f, const std::string& k, const std::string& otherwise = {}) { for (auto& x : f) if (x.first == k) return x.second; return otherwise; }
static std::string lines(const Fields& f) { std::string s; for (auto& x : f) s += x.first + "=" + x.second + "\n"; return s; }
static Fields fields(const std::string& s) { Fields f; for (size_t a = 0; a < s.size();) { const size_t b = std::min(s.find('\n', a), s.size()), e = s.find('=', a); if (e < b) { std::string v = s.substr(e + 1, b - e - 1); if (v.size() > 1 && v[0] == '"' && v.back() == '"') v = v.substr(1, v.size() - 2); f.push_back({ s.substr(a, e - a), v }); } a = b + 1; } return f; }
static bool clean(const std::string& s) { for (u8 c : s) if (c < 32 || c > 126) return false; return true; }
static u32 number(const std::string& s) { return (u32)strtoul(s.c_str(), nullptr, 10); }
static constexpr u32 word(const char (&s)[5]) { return (u32)(u8)s[0] << 24 | (u32)(u8)s[1] << 16 | (u32)(u8)s[2] << 8 | (u8)s[3]; }
static bool traced() { static const bool on = getenv("TMX_TRACE_ONLINE") != nullptr; return on; }
struct Message { std::string kind; u32 code; Fields f; };
struct Line { NetEndPtr end; std::string in; const char* what; };       // one connection of the game
static void send(Line& l, const std::string& kind, u32 code, const Fields& f) {
    if (!l.end) return; const std::string body = lines(f); std::string o = kind; const u32 size = (u32)body.size() + 13; for (u32 x : { code, size }) for (int i = 24; i >= 0; i -= 8) o += (char)(x >> i); o += body; o += '\0'; net_give(l.end, o);
    if (traced()) { std::string t = body; for (char& x : t) if (x == '\n') x = ' '; log("online: %s < %s %X %s", l.what, kind.c_str(), code, t.c_str()); }
}
static bool next(Line& l, Message& m) {
    if (l.in.size() < 12) return false; const u8* p = (const u8*)l.in.data(); const u32 size = (u32)ld32(p + 8); if (size < 12 || size > 1 << 20) { log("online: a message of %u bytes from the game, the connection ends", size); net_drop(l.end); l.in.clear(); return false; }
    if (l.in.size() < size) return false; m.kind = l.in.substr(0, 4); m.code = (u32)ld32(p + 4); m.f = fields(std::string(l.in.data() + 12, strnlen(l.in.data() + 12, size - 12))); l.in.erase(0, size);
    if (traced()) { std::string t = lines(m.f); for (char& x : t) if (x == '\n') x = ' '; log("online: %s > %s %X %s", l.what, m.kind.c_str(), m.code, t.c_str()); } return true;
}
static Line fesl{ nullptr, {}, "login" }, theater{ nullptr, {}, "games" }, messenger{ nullptr, {}, "messages" };
static u32 uid; static std::mutex state_lock; static std::string state_text; static void state(const char* s) { std::lock_guard l(state_lock); state_text = s; }
std::string serving() { std::lock_guard l(state_lock); return state_text; }
static u32 random31() { return (u32)(copies::random() % 2000000000u) + 1000; }
static std::string random_key() { char k[17]; snprintf(k, sizeof k, "%016llX", (unsigned long long)copies::random()); return k; }

// This player's number: the same at every start, because the others' games remember it, and another one on every PC, even if the whole folder was copied there. A second copy from the same folder at the same time is told apart by its port. The name comes from the choice: net_player() may not know it yet
static u32 own_number() { wchar_t pc[64]{}; DWORD n = 64; GetComputerNameW(pc, &n); std::string s = "mercs2 " + choice().name + " " + std::filesystem::absolute(paths.user).generic_string() + " "; for (DWORD i = 0; i < n && i < 64; i++) s += std::to_string((u32)pc[i]) + ","; if (const u32 k = copies::port() - choice().port; k && k < copies::PORTS) s += "copy " + std::to_string(k); u64 h = 0xCBF29CE484222325ull; for (u8 c : s) h = (h ^ c) * 0x100000001B3ull; h ^= h >> 29; return (u32)(h % 2000000000u) + 1000; }

static const char* const ENDLESS = getenv("TMX_ONLINE_SILENCE") ? getenv("TMX_ONLINE_SILENCE") : "2000000";      // seconds without a message after which the game hangs up; 23 days, the most that its milliseconds can hold. 0 would be its own 240 seconds, and in play nobody says anything for longer than that
// ---- the game that this player hosts, and the one of somebody else that this player is in
constexpr const char* LOBBY = "257";
struct Guest { u32 pid, ip; std::string ticket; bool in; u64 since; u32 id; std::string name; u64 place; bool let_in = false; };
struct Asked { std::string told, key; u32 ip = 0; bool split = false; };                  // an invited player: what that copy was told last about the game, where it is, and the secret that it shows when it comes. Its number alone proves nothing, for everybody can read it
static struct { bool on = false; u32 gid = 0, next_pid = 2; std::string port, most, key, ugid; Fields info; std::vector<Guest> guests; std::map<u32, Asked> invited; } host;
static struct { bool on = false; u32 ip = 0; std::string gid; } joined;
struct Tries { u64 last = 0; u32 without = 0; }; static std::map<u64, Tries> tries;      // by the PC it comes from, for its address here is another one after every goodbye: when it last wanted to come in, and how often in a row it then did not
// Whose packets reach the game: the players that it let in, and the host whom this player joins; ten seconds longer than that, so that both can hang up properly
static void partners() {
    static std::map<u32, u64> last; static std::vector<u32> told; static bool first = true; const u64 t = micros(); for (auto& g : host.guests) if (g.let_in) last[g.ip] = t; if (joined.on) last[joined.ip] = t;
    std::erase_if(last, [&](auto& x) { return t - x.second > 10000000; }); std::vector<u32> v; for (auto& x : last) v.push_back(x.first); if (first || v != told) { first = false; copies::play_with(v); told = v; }
}
static bool same(const std::string& a, const std::string& b) { return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return tolower((u8)x) == tolower((u8)y); }); }
// The game tells players apart by their names, so nobody gets the player's own or one that another has: "Name_2". A number keeps its name for as long as this program runs, for the game remembers both
static std::map<u32, std::string> names;                              // number of the player -> name in this copy
struct Owner { u32 id = 0; std::string gid; }; static std::map<u32, Owner> owners;      // address of a copy -> the first number that it named, which stays its own as long as it is there, and its game
struct Invited { Fields f; bool say; u64 seen = 0, other = 0; }; static std::map<u32, Invited> invited_by;      // invitations to this player. other: since when the one who invited plays another game or none
static bool needed(u32 id) { return invited_by.count(id) || host.invited.count(id) || std::any_of(owners.begin(), owners.end(), [&](auto& x) { return x.second.id == id; }) || std::any_of(host.guests.begin(), host.guests.end(), [&](auto& x) { return x.id == id; }); }
static std::string shown_name(u32 id, const std::string& name) {
    if (auto i = names.find(id); i != names.end()) return i->second; if (name.empty() || !clean(name)) return {}; if (names.size() >= 500) std::erase_if(names, [](auto& x) { return !needed(x.first); });
    std::string s = name.substr(0, 16); for (int k = 2;; k++) { bool taken = same(s, net_player()); for (auto& x : names) taken |= same(x.second, s); if (!taken) break; const std::string end = "_" + std::to_string(k); s = name.substr(0, 16 - end.size()) + end; } return names[id] = s;
}
struct Offer { u32 ip; Fields f; std::string name; u32 id = 0; u64 place = 0; };
static std::vector<Offer> others() {                                  // the other players, whether they host or not. Nobody can take the number or the game of another who is there
    const auto all = copies::neighbours(); std::erase_if(owners, [&](auto& x) { return std::none_of(all.begin(), all.end(), [&](auto& n) { return n.ip == x.first; }); }); std::vector<Offer> r;
    for (auto& n : all) {
        Fields f = fields(n.about); std::erase_if(f, [](auto& x) { return !clean(x.first) || !clean(x.second) || x.second.size() > 128; }); for (auto& x : f) for (const char* k : { "GID", "PORT", "MP", "AP", "NOW" }) if (x.first == k) x.second = std::to_string(number(x.second));
        if (!owners.count(n.ip)) { const u32 id = number(get(f, "UID")); if (!id || id == uid || std::any_of(owners.begin(), owners.end(), [&](auto& x) { return x.second.id == id; })) continue; owners[n.ip].id = id; }
        Owner& own = owners[n.ip]; const std::string gid = get(f, "GID"); if (gid != own.gid && !gid.empty() && std::any_of(owners.begin(), owners.end(), [&](auto& x) { return x.first != n.ip && x.second.gid == gid; })) std::erase_if(f, [](auto& x) { return x.first == "GID"; }); else own.gid = gid;
        if (const std::string s = shown_name(own.id, n.name); !s.empty()) r.push_back({ n.ip, std::move(f), s, own.id, n.place }); }
    return r;
}
static bool is_game(const Fields& f) { return number(get(f, "GID")) && number(get(f, "PORT")); }
static std::vector<Offer> offers() { auto r = others(); std::erase_if(r, [](auto& x) { return !is_game(x.f); }); return r; }
static bool find(const Message& q, Offer& o) {                         // the game that a question is about: by its number, by its host's number or by his name. An invitation counts for a host who shows no game to everybody
    const std::string gid = get(q.f, "GID"), user = get(q.f, "USER"); const u32 id = number(get(q.f, "UID")); auto all = others(); for (size_t i = 0, n = all.size(); i < n; i++) if (auto v = invited_by.find(all[i].id); v != invited_by.end() && !is_game(all[i].f)) { Offer x = all[i]; x.f = v->second.f; all.push_back(x); }
    for (auto& x : all) if (is_game(x.f) && (!gid.empty() ? get(x.f, "GID") == gid : (id && x.id == id) || (!user.empty() && x.name == user))) { o = x; return true; } return false;
}
static u32 players() { u32 n = 1; for (auto& g : host.guests) n += g.in; return n; }
static Fields game_fields() {                                         // what others need to know of the hosted game. What the game cannot do without stands in front: a long text loses its end
    Fields f{ { "GID", std::to_string(host.gid) }, { "UID", std::to_string(uid) }, { "PORT", host.port }, { "UGID", host.ugid }, { "AP", std::to_string(players()) }, { "MP", host.most } }; for (auto& g_ : host.guests) if (g_.in) { f.push_back({ "GUEST", g_.name }); f.push_back({ "GUESTID", std::to_string(g_.id) }); }
    const auto first = [](const std::string& k) { return k == "B-version" || k == "B-U-AcceptType"; }; for (bool now : { true, false }) for (auto& x : host.info) if (first(x.first) == now && x.first.starts_with("B-") && x.second.size() < 100) f.push_back(x); while (lines(f).size() > 900) f.pop_back(); return f;
}
static bool only_invited() { return get(host.info, "B-U-AcceptType") == "3"; }
static void tell_all() { Fields f = host.on && !only_invited() ? game_fields() : Fields{ { "UID", std::to_string(uid) } }; f.insert(f.begin(), { "NOW", std::to_string(host.on ? host.gid : 0) }); copies::about(lines(f)); }      // what everybody may know: who this is, and the hosted game unless it is by invitation only. NOW: an invitation to another game than this one is over, also when the program ended without a word
static std::string invitation(const Asked& a, const char* more = "") { return "DO=INVITE\n" + std::string(more) + "KEY=" + a.key + "\n" + a.told; }
static void tell_invited() {                                          // each invited player hears of every change, but only where the invitation went: another copy with the same number must not get it
    if (!host.on || host.invited.empty()) return; const std::string t = lines(game_fields()); for (auto& [id, a] : host.invited) if (a.told != t) { a.told = t; copies::tell(a.ip, invitation(a)); }
}
static void no_more_invited() { for (auto& [id, a] : host.invited) copies::tell(a.ip, lines({ { "DO", "UNINVITE" } })); host.invited.clear(); }
static std::string ip_text(u32 ip) { return std::to_string(ip >> 24) + "." + std::to_string(ip >> 16 & 255) + "." + std::to_string(ip >> 8 & 255) + "." + std::to_string(ip & 255); }
static void end_host() { no_more_invited(); if (host.on) log("online: the hosted game is over"); host = {}; tell_all(); if (!joined.on) state("ready"); }

// ---- Fesl: who you are
// The game asks for its friends' numbers once, at the end of the login. One who appears while it does so would stay without a number for ever, so friends come before the login or after it
static u64 quiet_since; static u64 ready_since;                     // since when the login goes on, 0: it does not; and since when it is over
static void feed_friends() { static u64 fed; const u64 t = micros(); if ((quiet_since && t - quiet_since < 30000000) || t - fed < 1000000) return; quiet_since = 0; fed = t; std::vector<std::string> v; for (auto& o : others()) v.push_back(o.name); net_friends(v); }
static void answer_fesl(const Message& q) {
    const std::string txn = get(q.f, "TXN"); Fields a{ { "TXN", txn } }; const u32 code = 0x80000000u | (q.code & 0xFFFFFF); const auto reply = [&](const Fields& more = {}) { a.insert(a.end(), more.begin(), more.end()); send(fesl, q.kind, code, a); }; const std::string id = std::to_string(uid);
    if (q.kind == "fsys") {
        if (txn == "Hello") { reply({ { "theaterIp", "127.0.0.1" }, { "theaterPort", std::to_string(THEATER) }, { "messengerIp", "127.0.0.1" }, { "messengerPort", std::to_string(MESSENGER) }, { "activityTimeoutSecs", ENDLESS }, { "curTime", "\"Dec-29-2026 12:00:00 UTC\"" }, { "domainPartition.domain", "eagames" }, { "domainPartition.subDomain", "MERCS2" } });
            send(fesl, "fsys", 0x80000000u, { { "TXN", "MemCheck" }, { "memcheck.[]", "0" }, { "type", "0" }, { "salt", "5" } }); return; }      // the game does not go on without it
        if (txn == "GetPingSites") return reply({ { "minPingSitesToPing", "0" }, { "pingSite.[]", "0" } }); if (txn == "MemCheck" || txn == "Ping" || txn == "Goodbye") return;
    } else if (q.kind == "acct") {
        if (txn == "PS3Login" || txn == "PS3AddAccount") { log("online: %s is signed in", net_player().c_str()); quiet_since = micros(); return reply({ { "lkey", "ThisCopyOnly." }, { "userId", id }, { "profileId", id }, { "displayName", net_player() } }); }
        if (txn == "LookupUserInfo") {                                 // many at once: every friend's name or number. One that nobody has gets the number 0; an error would cost the whole list
            Fields f; u32 n = 0; others(); for (u32 i = 0; i < std::min(number(get(q.f, "userInfo.[]", "1")), 600u); i++) {
                const std::string at = "userInfo." + std::to_string(i) + ".", want = get(q.f, at + "userName"); const u32 by = number(get(q.f, at + "userId")); std::string name; u32 who = 0; if (want == net_player() || by == uid) who = uid, name = net_player(); for (auto& x : names) if (x.second == want || (by && x.first == by)) who = x.first, name = x.second; if (!who && want.empty()) continue;
                const std::string to = "userInfo." + std::to_string(n++) + "."; for (auto& x : Fields{ { to + "userName", who ? name : want }, { to + "userId", std::to_string(who) }, { to + "xuid", "0" }, { to + "namespace", "MAIN" } }) f.push_back(x); }
            f.insert(f.begin(), { "userInfo.[]", std::to_string(n) }); return reply(f); }
    } else if (q.kind == "subs" && (quiet_since = 0, ready_since = micros())) return reply({ { "entitlement.[]", "0" } });      // nothing was bought here
    else if (q.kind == "asso") return reply({ { "members.[]", "0" }, { "maxListSize", "0" } });
    else if (q.kind == "rank") return reply(txn == "UpdateStats" ? Fields{} : Fields{ { "stats.[]", "0" } });      // no ranking lists
    else if (q.kind == "pres") return reply();
    else if (q.kind == "pnow" && txn == "Start") {
        const std::string part = get(q.f, "partition.partition", "/eagames/MERCS2"), number_ = "605"; reply({ { "id.id", number_ }, { "id.partition", part } }); std::vector<Offer> o = offers(); std::erase_if(o, [&](auto& x) {
            if (number(get(x.f, "AP")) >= number(get(x.f, "MP"))) return true;
            for (const char* k : { "Mission", "FriendlyFire" }) if (const std::string want = get(q.f, std::string("players.0.props.{filter-") + k + "}"); !want.empty() && ("|" + want + "|").find("|" + get(x.f, std::string("B-U-") + k) + "|") == std::string::npos) return true; return false; });      // the choices of CUSTOM MATCH
        Fields s{ { "TXN", "Status" }, { "id.id", number_ }, { "id.partition", part }, { "sessionState", "COMPLETE" }, { "props.{}", "3" }, { "props.{resultType}", "LIST" }, { "props.{availableServerCount}", std::to_string(o.size()) }, { "props.{games}.[]", std::to_string(o.size()) } };
        for (size_t i = 0; i < o.size(); i++) { const std::string at = "props.{games}." + std::to_string(i); s.push_back({ at + ".lid", LOBBY }); s.push_back({ at + ".gid", get(o[i].f, "GID") }); s.push_back({ at + ".fit", "1000" }); } log("online: a search, %u games found", (u32)o.size()); return send(fesl, "pnow", 0x80000000u, s);
    } else if (q.kind == "pnow") return reply({ { "id.id", get(q.f, "id.id") }, { "id.partition", get(q.f, "id.partition") } });
    log("online: the game asks %s %s, which nobody answers here", q.kind.c_str(), txn.c_str()); reply({ { "errorCode", "99" }, { "localizedMessage", "\"not available\"" }, { "errorContainer.[]", "0" } });
}
// ---- Messenger: friends and messages. The list of friends comes from the console (feed_friends), and nothing else is said here, but the login waits for the answers
static void answer_messenger(const Message& q) {
    Fields a{ { "ID", get(q.f, "ID") } }; if (q.kind == "AUTH") { a.push_back({ "USER", net_player() + "@messaging.ea.com/eagames/MERCS2" }); a.push_back({ "TITL", "Mercenaries 2" }); a.push_back({ "TIID", "0" }); } else if (q.kind == "RGET") a.push_back({ "SIZE", "0" }); else if (q.kind == "EPGT") { a.push_back({ "ENAB", "F" }); a.push_back({ "ADDR", "" }); }
    if (!get(q.f, "ID").empty()) send(messenger, q.kind, 0, a);
}
// ---- Theater: games
static void refuse(const Message& q, u32 error) { send(theater, q.kind, error, { { "TID", get(q.f, "TID") } }); }
static void ask_host(u32 pid, const std::string& name, const std::string& id, u32 ip, const std::string& port, const std::string& ticket, const Fields& from) {      // "may this player come in?"
    Fields f{ { "LID", LOBBY }, { "GID", std::to_string(host.gid) }, { "NAME", name }, { "UID", id }, { "PID", std::to_string(pid) }, { "TICKET", ticket }, { "IP", ip_text(ip) }, { "PORT", port }, { "R-INT-IP", ip_text(ip) }, { "R-INT-PORT", port }, { "PTYPE", "P" } }; for (auto& x : from) if (x.first.starts_with("R-U-") && clean(x.second)) f.push_back(x); send(theater, "EGRQ", 0, f);
}
static void go_in(const Fields& f) { send(theater, "EGEG", 0, f); }     // "go in", or without a ticket: refused
static void answer_theater(const Message& q) {
    const std::string gid = get(q.f, "GID"); Fields a{ { "TID", get(q.f, "TID") } }; const auto reply = [&](const Fields& more = {}) { a.insert(a.end(), more.begin(), more.end()); send(theater, q.kind, 0, a); }; const Fields place{ { "LID", LOBBY }, { "GID", gid } }; const bool mine = host.on && gid == std::to_string(host.gid);
    if (q.kind == "CONN") return reply({ { "TIME", "0" }, { "activityTimeoutSecs", ENDLESS }, { "PROT", "2" } });
    if (q.kind == "USER") { reply({ { "NAME", net_player() } }); if (!host.on && !joined.on) state("ready"); return; }
    if (q.kind == "LLST") { reply({ { "NUM-LOBBIES", "1" } }); return send(theater, "LDAT", 0, { a[0], { "LID", LOBBY }, { "NAME", "copies" }, { "PASSING", std::to_string(offers().size()) }, { "FAVORITE-GAMES", "0" }, { "FAVORITE-PLAYERS", "0" }, { "LOCALE", "en_US" }, { "MAX-GAMES", "1000" }, { "NUM-GAMES", std::to_string(offers().size()) } }); }
    const auto guest_of = [](const Offer& o) { const u32 id = number(get(o.f, "GUESTID")); return !id || id == uid || id == o.id ? std::pair<u32, std::string>{} : std::pair{ id, shown_name(id, get(o.f, "GUEST")) }; };
    const auto about = [&](const Offer& o) { const std::string at = ip_text(o.ip), port = get(o.f, "PORT"), n = !guest_of(o).second.empty() ? "2" : "1"; Fields f{ a[0], { "LID", LOBBY }, { "GID", get(o.f, "GID") }, { "TYPE", "G" }, { "N", "\"" + o.name + "\"" }, { "I", at }, { "P", port }, { "INT-IP", at }, { "INT-PORT", port }, { "PL", "ps3" }, { "V", "1.0" }, { "HN", o.name }, { "HU", std::to_string(o.id) }, { "J", "O" }, { "JP", "0" }, { "QP", "0" }, { "AP", n }, { "MP", get(o.f, "MP") }, { "PW", "0" }, { "F", "0" }, { "NF", "0" } }; for (auto& x : o.f) if (x.first.starts_with("B-")) f.push_back({ x.first, x.first == "B-U-AcceptType" && x.second == "3" ? "2" : x.second }); return f; };      // 3, by invitation only, is seen here only by who is invited, and the game would show it as closed
    if (q.kind == "GLST") { const auto o = offers(); reply({ { "LID", LOBBY }, { "LOBBY-NUM-GAMES", std::to_string(o.size()) }, { "LOBBY-MAX-GAMES", "1000" }, { "NUM-GAMES", std::to_string(o.size()) } }); for (auto& x : o) send(theater, "GDAT", 0, about(x)); return; }
    if (q.kind == "GDAT") {
        if (Offer o; find(q, o)) { const Fields at{ a[0], { "LID", LOBBY }, { "GID", get(o.f, "GID") } }; const auto more = [&](const char* kind, const Fields& x) { Fields f = at; f.insert(f.end(), x.begin(), x.end()); send(theater, kind, 0, f); }; const auto [guest_id, guest] = guest_of(o);
            send(theater, "GDAT", 0, about(o)); more("GDET", { { "UGID", get(o.f, "UGID").substr(0, 36) } }); more("PDAT", { { "NAME", o.name }, { "UID", std::to_string(o.id) }, { "PID", "1" } }); if (!guest.empty()) more("PDAT", { { "NAME", guest }, { "UID", std::to_string(guest_id) }, { "PID", "2" } }); return; }      // one PDAT for each of the AP players, or the game waits for ever
        return refuse(q, word("ngam")); }
    if (q.kind == "CGAM") {
        no_more_invited(); host = {}; host.on = true; host.gid = random31(); host.port = get(q.f, "INT-PORT", get(q.f, "PORT")); host.most = std::to_string(std::clamp<u32>(number(get(q.f, "MAX-PLAYERS")), 1, 2)); host.key = random_key(); host.ugid = "M2-" + std::to_string(random31()); joined = {};
        for (auto& x : q.f) if (x.first.starts_with("B-")) host.info.push_back(x); log("online: %s hosts a game", net_player().c_str()); state("hosting"); tell_all();
        return reply({ { "LID", LOBBY }, { "GID", std::to_string(host.gid) }, { "MAX-PLAYERS", host.most }, { "EKEY", host.key }, { "UGID", host.ugid }, { "SECRET", "none" }, { "JOIN", "O" }, { "J", "O" } }); }
    if (q.kind == "UGAM" || q.kind == "UGDE") { if (mine) { for (auto& x : q.f) if (x.first.starts_with("B-")) { std::erase_if(host.info, [&](auto& y) { return y.first == x.first; }); host.info.push_back(x); } tell_all(); } return; }
    if (q.kind == "EGAM") {
        if (mine) { reply(place); return ask_host(1, net_player(), std::to_string(uid), NET_ME, host.port, "1", q.f); }      // the host is the first player of its own game
        if (Offer o; find(q, o)) {
            if (host.on) end_host(); joined = { true, o.ip, get(o.f, "GID") }; partners(); Fields f{ { "DO", "JOIN" }, { "GID", joined.gid }, { "UID", std::to_string(uid) }, { "PORT", get(q.f, "R-INT-PORT", get(q.f, "PORT")) } }; if (auto v = invited_by.find(o.id); v != invited_by.end()) f.push_back({ "KEY", get(v->second.f, "KEY") }); for (auto& x : q.f) if (x.first.starts_with("R-U-")) f.push_back(x); copies::tell(o.ip, lines(f)); log("online: joining the game of %s", o.name.c_str()); return reply({ { "LID", LOBBY }, { "GID", joined.gid } }); }
        log("online: the game to join is not there any more"); return refuse(q, word("ngam")); }
    if (q.kind == "EGRS") {
        const u32 pid = number(get(q.f, "PID")); const std::string yes = get(q.f, "ALLOWED"); reply(place); if (!mine) return; const Fields in{ { "LID", LOBBY }, { "GID", gid }, { "HUID", std::to_string(uid) }, { "PID", std::to_string(pid) }, { "EKEY", host.key }, { "UGID", host.ugid }, { "PL", "ps3" } };
        if (pid == 1) { if (yes != "1") return; Fields f = in; for (auto& x : Fields{ { "TICKET", "1" }, { "I", ip_text(NET_ME) }, { "P", host.port }, { "INT-IP", ip_text(NET_ME) }, { "INT-PORT", host.port } }) f.push_back(x); return go_in(f); }
        for (auto& x : host.guests) if (x.pid == pid) { Fields f{ { "DO", "ANSWER" } }; f.insert(f.end(), in.begin(), in.end()); if (yes == "1") { x.let_in = true; partners(); f.push_back({ "TICKET", x.ticket }); f.push_back({ "PORT", host.port }); } else f.push_back({ "REASON", get(q.f, "REASON", "0") }); copies::tell(x.ip, lines(f)); log("online: player %u %s", pid, yes == "1" ? "may come in" : "is refused by the game"); if (yes != "1") std::erase_if(host.guests, [&](auto& y) { return y.pid == pid; }); return; } return; }
    if (q.kind == "PENT") { const u32 pid = number(get(q.f, "PID")); for (auto& x : host.guests) if (x.pid == pid && !x.in) { x.in = true; tries.erase(x.place); log("online: player %u is in", pid); state("playing"); tell_all(); } return reply({ { "LID", LOBBY }, { "GID", gid }, { "PID", get(q.f, "PID") } }); }
    if (q.kind == "PLVT") { const u32 pid = number(get(q.f, "PID")); if (mine && std::erase_if(host.guests, [&](auto& x) { return x.pid == pid; })) { log("online: player %u has left", pid); state("hosting"); tell_all(); } return; }
    if (q.kind == "ECNL") { if (joined.on) { copies::tell(joined.ip, lines({ { "DO", "LEAVE" }, { "GID", joined.gid } })); joined = {}; state("ready"); } return reply(place); }
    if (q.kind == "RGAM") { if (mine) end_host(); return reply(place); } if (q.kind == "UBRA" || q.kind == "UPLA") return;
    log("online: the game says %s, which means nothing here", q.kind.c_str()); if (!get(q.f, "TID").empty()) reply();
}
// ---- player 2 of this PC (src/splitscreen.cpp). Its copy shows the secret that only the two know, and is invited without a word on the screen. So "invitation only" and the waiting after a failure do not keep it out, and it knows which game is player 1's
static std::mutex split_lock; static std::string split_name; static std::atomic<bool> taken;
bool place_taken() { return taken; } std::string split_host() { std::lock_guard l(split_lock); return split_name; }
static void split_turn() {
    if (split::second()) { static u64 last; if (split_host().empty() && micros() - last > 500000) { last = micros(); for (auto& o : others()) copies::tell(o.ip, lines({ { "DO", "SPLIT" }, { "KEY", split::key() } })); } return; }
    bool t = false; for (auto& x : host.guests) { const auto a = host.invited.find(x.id); t |= a == host.invited.end() || !a->second.split; } taken = t;
}
// ---- what another copy says. Nothing in it is believed: numbers are made numbers, texts must be plain
static void heard(u32 ip, const Fields& f) {
    for (auto& x : f) if (!clean(x.first) || !clean(x.second) || x.second.size() > 128) return; const std::string what = get(f, "DO"), gid = get(f, "GID"); const bool mine = host.on && gid == std::to_string(host.gid);
    if (what == "SPLIT") { if (split::second() || !host.on || get(f, "KEY") != split::key()) return; for (auto& o : others()) if (o.ip == ip) { Asked& a = host.invited[o.id]; a = { lines(game_fields()), random_key(), ip, true }; copies::tell(ip, invitation(a, ("SPLIT=" + split::key() + "\n").c_str())); log("online: player 2 of this PC is there"); } return; }
    if (what == "JOIN") {
        std::string name; u32 id = 0; u64 place = 0; for (auto& o : others()) if (o.ip == ip) name = o.name, id = o.id, place = o.place; const auto no = [&](const char* why) { copies::tell(ip, lines({ { "DO", "ANSWER" }, { "GID", gid }, { "REASON", why } })); }; if (name.empty() || !mine || number(get(f, "UID")) != id) return no("0"); const auto a = host.invited.find(id); const bool invited = a != host.invited.end() && get(f, "KEY") == a->second.key; const u64 t = micros(); const bool own = invited && a->second.split; if (own) tries.erase(place); else if (split::reserved()) return no("1");      /* the place is kept for player 2 of this PC, whose copy is starting */
        for (auto& x : host.guests) if (x.ip == ip && !x.in && t - x.since < 10000000) return;      // it is being asked already
        std::erase_if(tries, [&](auto& x) { return t - x.second.last > 1200000000; }); Tries& y = tries[place]; if (y.last && t - y.last < (y.without < 2 ? 3000000ull : 30000000ull << std::min(y.without - 2, 4u))) return no("1"); y.last = t; if (only_invited() && !invited) { log("online: %s was not invited", name.c_str()); return no("2"); }      // who asks again and again and never comes in waits longer each time, so that nobody keeps the place from others
        const auto near_ = others(); std::erase_if(host.guests, [&](auto& x) { return !x.in && (x.ip == ip || t - x.since > 12000000 || (invited && !host.invited.count(x.id)) || std::none_of(near_.begin(), near_.end(), [&](auto& n) { return n.ip == x.ip; })); }); if (host.guests.size() + 1 >= number(host.most)) return no("1");      // one that is in stays until the game itself has noticed that it is gone
        y.without++; if (invited) a->second.ip = ip; const u32 pid = host.next_pid++; const std::string ticket = std::to_string(random31()); host.guests.push_back({ pid, ip, ticket, false, t, id, name, place });      // a number never comes twice: what the game still says about an older guest must not meet a new one
        log("online: %s wants to come in", name.c_str()); ask_host(pid, name, std::to_string(id), ip, std::to_string(number(get(f, "PORT")) & 0xFFFF), ticket, f);
    } else if (what == "ANSWER" && joined.on && ip == joined.ip && gid == joined.gid) {
        const std::string ticket = get(f, "TICKET"), port = std::to_string(number(get(f, "PORT")) & 0xFFFF), at = ip_text(ip); if (ticket.empty()) { log("online: the host said no"); joined = {}; return go_in({ { "LID", LOBBY }, { "GID", gid }, { "PID", "0" }, { "REASON", std::to_string(number(get(f, "REASON"))) } }); }
        log("online: the host said yes"); state("playing"); go_in({ { "LID", LOBBY }, { "GID", gid }, { "HUID", std::to_string(number(get(f, "HUID"))) }, { "PID", std::to_string(number(get(f, "PID"))) }, { "TICKET", ticket }, { "EKEY", get(f, "EKEY") }, { "UGID", get(f, "UGID") }, { "I", at }, { "P", port }, { "INT-IP", at }, { "INT-PORT", port }, { "PL", "ps3" } });
    } else if (what == "LEAVE" && mine) { std::erase_if(host.guests, [&](auto& x) { return x.ip == ip && !x.in; }); }      // one that is in leaves by the game's own way: PLVT
    else if (what == "INVITE" || what == "UNINVITE") {
        Offer o; for (auto& x : others()) if (x.ip == ip) o = x; if (!o.id) return; const auto i = invited_by.find(o.id); if (what == "UNINVITE") { if (i != invited_by.end()) { invited_by.erase(i); net_uninvited(o.name); } return; }
        if (!is_game(f) || number(get(f, "UID")) != o.id) return; const bool again = i == invited_by.end() || get(i->second.f, "GID") != gid || !get(f, "NEW").empty(); if (i == invited_by.end() && invited_by.size() >= 32) return; Invited& v = invited_by[o.id]; v.f = f; v.seen = micros(); v.other = 0; if (split::second()) { v.say = false; if (get(f, "SPLIT") == split::key() && !split::key().empty()) { std::lock_guard l(split_lock); split_name = o.name; } } else if (again) v.say = true;
    }
}
// Invitations of this player: the console's window has asked whom. It runs on a thread of the game
static std::mutex wish_lock; static std::vector<std::string> wishes; static void wish(const std::string& to, const std::string&) { { std::lock_guard l(wish_lock); wishes.push_back(to); } net_wake(); }      // what the game sends along is this player's number, which the other copy knows
static void invitations() {
    std::vector<std::string> v; { std::lock_guard l(wish_lock); v.swap(wishes); } for (auto& to : v) { bool done = false; for (auto& o : others()) if (o.name == to && host.on) { Asked& a = host.invited[o.id]; a = { lines(game_fields()), random_key(), o.ip }; copies::tell(a.ip, invitation(a, "NEW=1\n")); done = true; } log(done ? "online: %s is invited" : "online: %s cannot be invited now", to.c_str()); }
    tell_invited(); const u64 t = micros(); const auto there = others(); static u64 said_last; static std::map<u32, u64> said_to; std::erase_if(said_to, [&](auto& x) { return t - x.second > 600000000; }); std::pair<const u32, Invited>* next_ = nullptr; std::string from; for (auto i = invited_by.begin(); i != invited_by.end();) {
        const auto o = std::find_if(there.begin(), there.end(), [&](auto& x) { return x.id == i->first; }); Invited& x = i->second; if (o != there.end()) x.seen = t, x.other = get(o->f, "NOW") == get(x.f, "GID") ? 0 : x.other ? x.other : t; if (t - x.seen > 60000000 || (x.other && t - x.other > 3000000)) { log("online: the invitation of %s is over", names[i->first].c_str()); net_uninvited(names[i->first]); i = invited_by.erase(i); continue; }
        if (x.say && o != there.end() && (!next_ || said_to[i->first] < said_to[next_->first])) next_ = &*i, from = o->name; ++i; }
    if (next_ && ready_since && t - ready_since > 3000000 && t - said_last > 10000000) { next_->second.say = false; said_last = said_to[next_->first] = t; std::string id; for (int k = 56; k >= 0; k -= 8) id += (char)((u64)next_->first >> k); net_invited(from, id); }      // the game may only be told after the login. One in ten seconds from all together, who has waited longest first: nobody can fill the screen with it
}
void serve() {
    SetThreadDescription(GetCurrentThread(), L"online service"); uid = own_number(); net_invite = wish; tell_all(); for (u32 p : { FESL, THEATER, MESSENGER }) net_listen(p); u64 ping = micros();
    const auto run = [](Line& l, u32 port, void (*answer)(const Message&)) { if (auto e = net_accept(port)) { net_drop(l.end); l.end = e; l.in.clear(); } if (!l.end) return false; bool over = false; l.in += net_take(l.end, over); Message q; while (l.end && next(l, q)) answer(q); if (over && l.end) net_drop(l.end); return over; };
    for (;;) {
        net_wait(50); if (run(fesl, FESL, answer_fesl)) quiet_since = 0, ready_since = 0; run(messenger, MESSENGER, answer_messenger); if (run(theater, THEATER, answer_theater)) { if (joined.on) copies::tell(joined.ip, lines({ { "DO", "LEAVE" }, { "GID", joined.gid } })); joined = {}; end_host(); state(""); }
        u32 ip; std::string t; while (copies::hear(ip, t)) heard(ip, fields(t)); partners(); feed_friends(); invitations(); split_turn(); if (micros() - ping > 60000000) { ping = micros(); send(fesl, "fsys", 0x80000000u, { { "TXN", "Ping" } }); }
    }
}
}
