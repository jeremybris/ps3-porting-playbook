// Games between PCs: the network that exists only in memory (net_wire.h), the signed-in player (np.cpp), and the link between two copies (copies.h). The other copy is played here by a plain socket of the PC, on 127.0.0.1 only.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define NOMINMAX
#include <winsock2.h>
#include <memory>
#include "test.h"
#include "net_wire.h"
#include "copies.h"
#undef send
static u32 address(u32 ip, u32 port) { u32 a = mem(16); memset(g + a, 0, 16); g[a] = 16; g[a + 1] = 2; st16(g + a + 2, port); st32(g + a + 4, ip); return a; }
static u32 number_at(u32 x) { u32 a = mem(4); st32(g + a, x); return a; }
static u32 last_error(Ppu& c) { u32 a = (u32)L(_sys_net_errno_loc), e = rd(a); st32(g + a, 0); return e; }
static void sysutil_for(Ppu& c, u64 us) { for (u64 end = micros() + us; micros() < end; Sleep(1)) L(cellSysutilCheckCallback); }
struct Online { Online(const char* n) { net_online(true, n); } ~Online() { net_online(false); } };
static const u32 NEIGHBOUR = 0x0A580002;

static std::vector<std::tuple<u32, u32, u32, std::string>> went; static void goes(u32 from, u32 ip, u32 to, const char* d, size_t n) { went.push_back({ from, ip, to, std::string(d, n) }); }
static void memory_net(Ppu& c) {
    const u32 t = mem(16), who = mem(16), len = number_at(16), p = mem(128), buf = mem(256); memset(g + t, 0, 16); CHECK(!L(sys_net_initialize_network_ex, t)); CHECK(!L(cellNetCtlInit));
    CHECK(net_player().empty()); CHECK(!L(cellNetCtlGetState, p) && rd(p) == 0); CHECK(!L(cellSysutilGetSystemParamInt, 0x141, p) && rd(p) == 0);
    u32 s = (u32)L(socket, 2, 2, 0); CHECK(!L(bind, s, address(0, 7000), 16)); CHECK(L(sendto, s, buf, 3, 0, address(NEIGHBOUR, 7001), 16) == ~0ull && last_error(c) == 51); CHECK(L(connect, s, address(NEIGHBOUR, 7001), 16) == ~0ull && last_error(c) == 51);      // no cable
    {
        Online on("Player_12345678901234"); CHECK(net_player() == "Player_123456789"); net_out = goes; went.clear(); CHECK(!L(cellNetCtlGetState, p) && rd(p) == 3); CHECK(!L(cellSysutilGetSystemParamInt, 0x141, p) && rd(p) == 1);
        CHECK(!L(cellNetCtlGetInfo, 16, p) && !strcmp(text(g, p), "10.88.0.1")); st32(g + p, 16); CHECK(!L(cellNetCtlGetNatInfo, p) && rd(p + 12) == 2); CHECK(rd(p) == 16);
        strcpy(text(g, buf), "out"); CHECK(L(sendto, s, buf, 3, 0, address(NEIGHBOUR, 7001), 16) == 3); CHECK(went.size() == 1 && went[0] == std::make_tuple(7000u, NEIGHBOUR, 7001u, std::string("out")));
        CHECK(L(sendto, s, buf, 3, 0, address(0x08080808, 53), 16) == ~0ull && last_error(c) == 51); CHECK(L(sendto, s, buf, 3, 0, address(0xC0A80102, 53), 16) == ~0ull && last_error(c) == 51); CHECK(went.size() == 1);      // the rest of the world stays closed, the PC's own network too
        net_in(NEIGHBOUR, 7001, 7999, "lost", 4); net_in(NEIGHBOUR, 7001, 7000, "in", 2); st32(g + len, 16); CHECK(L(recvfrom, s, buf, 256, 0x80, who, len) == 2 && !memcmp(g + buf, "in", 2)); CHECK(rd(who + 4) == NEIGHBOUR && ld16(g + who + 2) == 7001); CHECK(L(recvfrom, s, buf, 256, 0x80, 0, 0) == ~0ull && last_error(c) == 35);
        CHECK(!L(connect, s, address(NEIGHBOUR, 7001), 16)); net_in(NEIGHBOUR + 1, 7001, 7000, "no", 2); net_in(NEIGHBOUR, 7002, 7000, "no", 2); net_in(NEIGHBOUR, 7001, 7000, "yes", 3); CHECK(L(recv, s, buf, 256, 0x80) == 3 && !memcmp(g + buf, "yes", 3));
        CHECK(!L(socketclose, s)); s = (u32)L(socket, 2, 2, 0); CHECK(!L(bind, s, address(NET_ME, 7000), 16)); CHECK(L(sendto, s, buf, 3, 0, address(NET_ME, 7000), 16) == 3 && L(recv, s, buf, 256, 0x80) == 3 && went.size() == 1);      // to ourselves: not to the other PCs
        for (int i = 0; i < 2000; i++) net_in(NEIGHBOUR, 1, 7000, std::string(1000, 'x').data(), 1000); u32 kept = 0; while (L(recv, s, buf, 1, 0x80) != ~0ull) kept++; last_error(c); CHECK(kept > 10 && kept < 1000);      // more than the game reads is lost, not kept
        // a server of the port's own
        net_listen(7100); u32 k = (u32)L(socket, 2, 1, 0); CHECK(!net_accept(7100)); CHECK(!L(connect, k, address(0x7F000001, 7100), 16)); NetEndPtr e = net_accept(7100); CHECK(e && !net_accept(7100)); if (!e) return; bool over = true;
        CHECK(net_take(e, over).empty() && !over); strcpy(text(g, buf), "question"); CHECK(L(send, k, buf, 8, 0) == 8); CHECK(net_take(e, over) == "question" && !over); net_give(e, std::string("a\0b", 3)); CHECK(L(recv, k, buf, 256, 0) == 3 && !memcmp(g + buf, "a\0b", 3));
        CHECK(!L(socketclose, k)); net_take(e, over); CHECK(over); net_drop(e); CHECK(!e); k = (u32)L(socket, 2, 1, 0); CHECK(!L(connect, k, address(0x7F000001, 7100), 16)); e = net_accept(7100); CHECK(!!e); if (e) net_drop(e); CHECK(L(recv, k, buf, 256, 0) == 0); CHECK(!L(socketclose, k));
        u64 t0 = micros(); go(c, 2, [&](Ppu& c, int me) { if (me) { Sleep(40); net_wake(); } else net_wait(2000); }); CHECK(micros() - t0 < 1000000);
        CHECK(!L(sys_net_finalize_network)); CHECK(!L(sys_net_initialize_network_ex, t)); k = (u32)L(socket, 2, 1, 0); CHECK(k < 1024 && !L(connect, k, address(0x7F000001, 7100), 16)); CHECK(!L(socketclose, k)); s = (u32)L(socket, 2, 2, 0); CHECK(!L(bind, s, address(0, 7000), 16));      // the servers outlive the game's library
    }
    CHECK(net_player().empty()); net_in(NEIGHBOUR, 1, 7000, "late", 4); CHECK(L(recv, s, buf, 256, 0x80) == ~0ull && last_error(c) == 35); CHECK(L(sendto, s, buf, 3, 0, address(NEIGHBOUR, 7001), 16) == ~0ull && last_error(c) == 51); L(sys_net_finalize_network); L(cellNetCtlTerm); net_out = nullptr;
}

static std::vector<std::array<u64, 4>> news; static u64 hears(Ppu& c, u8*) { news.push_back({ c.r[3], c.r[4], c.r[5], c.r[6] }); return 0; }
static void signed_in(Ppu& c) {
    const u32 back = native_descriptor(hears), p = mem(256), size = mem(4), pool = mem(0x20000); news.clear(); Online on("Somebody"); CHECK(!L(sceNpInit, 0x20000, pool)); CHECK(!L(sceNpManagerGetStatus, p) && rd(p) == 3);
    memset(g + p, 0xEE, 64); CHECK(!L(sceNpManagerGetNpId, p) && !memcmp(g + p, "Somebody\0\0\0\0\0\0\0\0\0", 17) && g[p + 35] == 0 && g[p + 36] == 0xEE); memset(g + p, 0xEE, 64); CHECK(!L(sceNpManagerGetOnlineId, p) && !strcmp(text(g, p), "Somebody") && g[p + 19] == 0 && g[p + 20] == 0xEE);
    CHECK(L(sceNpManagerGetTicket, p, size) != 0); CHECK(!L(sceNpManagerRegisterCallback, back, 0x77)); CHECK(!L(sceNpManagerRequestTicket, p, str("SERVICE"), 0, 0, 0)); CHECK(news.empty()); sysutil_for(c, 120000); CHECK(news.size() == 1 && news[0][0] == 0xFF && news[0][2] == 0x77); const u32 n = news.empty() ? 0 : (u32)news[0][1];
    CHECK(n && !L(sceNpManagerGetTicket, 0, size) && rd(size) == n); st32(g + size, n - 1); CHECK(L(sceNpManagerGetTicket, p, size) != 0); st32(g + size, 200); CHECK(!L(sceNpManagerGetTicket, p, size) && rd(size) == n && std::string(text(g, p), n).find("Somebody") != std::string::npos);
    news.clear(); CHECK(!L(sceNpBasicRegisterContextSensitiveHandler, str("NPWR00000"), back, 0x99)); sysutil_for(c, 120000); CHECK(news.size() == 1 && news[0] == (std::array<u64, 4>{ 6, 0, 0, 0x99 })); CHECK(!L(sceNpBasicGetEvent, p, p + 64, p + 128, size) && rd(p) == 6 && rd(size) == 0); CHECK(L(sceNpBasicGetEvent, p, p + 64, p + 128, size) != 0);      // all friends have been told: there are none
    st32(g + p, 9); CHECK(!L(sceNpBasicGetFriendListEntryCount, p) && rd(p) == 0); st32(g + p, 9); CHECK(!L(sceNpBasicGetBlockListEntryCount, p) && rd(p) == 0); CHECK(!L(sceNpBasicUnregisterHandler));
    CHECK(L(sceNpCommerceCreateCtx, 1, p, back, 0, p) >> 31 & 1); st32(g + size, 200); net_online(false); CHECK(!L(sceNpManagerGetStatus, p) && rd(p) == ~0u); CHECK(L(sceNpManagerGetNpId, p) != 0); CHECK(L(sceNpManagerGetTicket, p, size) != 0); CHECK(!L(sceNpTerm));
}

// ---- the link: the other copy, by hand
static void put(std::string& o, u64 x, int n) { while (n--) o += (char)(x >> 8 * n); }
static u64 get(const std::string& s, size_t at, int n) { u64 x = 0; for (int i = 0; i < n && at + i < s.size(); i++) x = x << 8 | (u8)s[at + i]; return x; }
struct Peer {
    SOCKET s; sockaddr_in to{}; u64 id, them = 0, token = 0; std::vector<std::string> in; u32 visit = 77, their_visit = 0;
    Peer(u64 id, u32 port) : id(id) { s = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(0x7F000001); CHECK(!bind(s, (sockaddr*)&a, sizeof a)); u_long nb = 1; ioctlsocket(s, FIONBIO, &nb); to = a; to.sin_port = htons((u16)port); }
    ~Peer() { closesocket(s); }
    u32 port() { sockaddr_in a{}; int n = sizeof a; getsockname(s, (sockaddr*)&a, &n); return ntohs(a.sin_port); }
    void raw(const std::string& d) { sendto(s, d.data(), (int)d.size(), 0, (sockaddr*)&to, sizeof to); }
    std::string head(int kind, u64 to_) { std::string o = "TMXC\2"; o += (char)kind; put(o, id, 8); put(o, to_, 8); return o; }
    void hello(u64 to_, const char* game, const char* name, const std::string& about) { std::string o = head(1, to_); put(o, visit, 4); put(o, 0xABCDEF, 8); put(o, token, 8); for (std::string x : { std::string(game), std::string(name), about }) { put(o, x.size(), 2); o += x; } raw(o); }
    void meet(const char* name, const std::string& about) { hello(0, "Game, 1", name, ""); read(40); hello(them, "Game, 1", name, about); read(40); }
    void message(u32 n, const char* t) { std::string o = head(2, them); put(o, visit, 4); put(o, n, 4); raw(o + t); }
    void got(u32 n) { std::string o = head(3, them); put(o, their_visit, 4); put(o, n, 4); raw(o); }
    void read(u32 ms) { for (u64 end = micros() + ms * 1000; micros() < end; Sleep(2)) { char b[3000]; int n; while ((n = recv(s, b, sizeof b, 0)) >= 0) if (n >= 22) { in.push_back(std::string(b, n)); auto& x = in.back(); them = get(x, 6, 8); if (x[5] == 1) { if (get(x, 26, 8)) token = get(x, 26, 8); if (get(x, 22, 4)) their_visit = (u32)get(x, 22, 4); } } } }
    std::vector<std::string> kind(int k) { std::vector<std::string> r; for (auto& x : in) if (x[5] == k) r.push_back(x); return r; }
};
static void link(Ppu& c) {
    namespace C = tmx::rt::copies; using C::neighbours, C::hear, C::about, C::packet, C::port, C::start, C::PORTS; constexpr u32 PORT = 41856; CHECK(start({ "Game, 1", "Me", "", PORT, true })); if (!C::running()) return; const u32 at = port(); CHECK(at >= PORT && at < PORT + PORTS); about("hosts"); Peer p(0x1111222233334444, at); u32 ip = 0; std::string t;
    // meeting: a question for whoever hears it gets a short answer and leaves nothing behind
    p.hello(0, "Game, 1", "Other", ""); p.read(80); CHECK(p.in.size() == 1 && p.kind(1).size() == 1 && get(p.in[0], 14, 8) == p.id); CHECK(neighbours().empty()); CHECK(p.in.empty() || p.in[0].find("hosts") == std::string::npos);
    const u64 me = p.them, token = p.token; CHECK(token); { Peer q(0x5555, at); q.them = me; q.hello(me, "Game, 2", "Stranger", ""); q.message(1, "no"); q.read(40); CHECK(q.in.empty()); } CHECK(neighbours().empty() && !hear(ip, t));      // another version; and a message of somebody unknown
    // knowing our number is not enough: the token must be the one that was sent to this very address, for this very number
    { Peer q(p.id, at); q.hello(me, "Game, 1", "Thief", ""); q.read(40); CHECK(q.in.size() == 1 && q.in[0].find("hosts") == std::string::npos); const u64 its = q.token; q.token = token; q.hello(me, "Game, 1", "Thief", ""); q.read(40); q.token = its; q.id++; q.hello(me, "Game, 1", "Thief", ""); q.read(40); CHECK(neighbours().empty()); }
    p.in.clear(); p.hello(me, "Game, 1", "Other", "about me"); p.read(80); auto n = neighbours(); CHECK(n.size() == 1); if (n.size() != 1) { C::stop(); return; } CHECK(net_neighbour(n[0].ip) && n[0].name == "Other" && n[0].about == "about me"); CHECK(!p.kind(1).empty() && p.kind(1)[0].find("hosts") != std::string::npos && get(p.kind(1)[0], 34, 8) == 0xABCDEF); const u32 other = n[0].ip;
    // nobody takes its place while it is there, not even with its number and a good token of his own
    { Peer q(p.id, at); q.hello(me, "Game, 1", "Thief", ""); q.read(40); CHECK(q.in.empty()); q.them = me; q.visit = p.visit; q.message(1, "false"); std::string bye = q.head(5, me); q.raw(bye); q.read(60); CHECK(q.in.empty() && !hear(ip, t) && neighbours().size() == 1 && neighbours()[0].name == "Other"); }
    // broken packets: nothing happens
    std::string good = p.head(2, me); put(good, p.visit, 4); put(good, 1, 4); good += "text"; for (size_t k = 0; k < 30; k++) p.raw(good.substr(0, k)); std::string x = good; x[4] = 9; p.raw(x); x = good; x[0] = 'X'; p.raw(x); x = p.head(1, me); put(x, 77, 4); put(x, 0, 8); put(x, p.token, 8); put(x, 65000, 2); p.raw(x + "short"); p.raw(p.head(99, me) + "zzzzzz"); p.read(60); CHECK(!hear(ip, t) && neighbours().size() == 1 && neighbours()[0].name == "Other");
    // messages come once and in order, whatever the way does with them
    p.in.clear(); p.message(2, "second"); p.read(40); CHECK(!hear(ip, t) && p.kind(3).empty()); p.message(1, "first"); p.message(1, "first"); p.message(2, "second"); p.read(60); CHECK(p.kind(3).size() == 3); CHECK(hear(ip, t) && ip == other && t == "first"); CHECK(hear(ip, t) && t == "second"); CHECK(!hear(ip, t));
    p.in.clear(); C::tell(other, "one"); C::tell(other, "two"); p.read(500); auto m = p.kind(2); CHECK(m.size() >= 2); for (auto& y : m) CHECK(get(y, 26, 4) == 1 && y.substr(30) == "one"); p.got(5); p.their_visit++; p.got(1); p.their_visit--; p.in.clear(); p.read(250); m = p.kind(2); CHECK(!m.empty() && get(m[0], 26, 4) == 1); p.got(1); p.read(20); p.in.clear(); p.read(300); m = p.kind(2); CHECK(!m.empty() && get(m[0], 26, 4) == 2 && m[0].substr(30) == "two"); p.got(2); p.read(80); p.in.clear(); p.read(300); CHECK(p.kind(2).empty());
    // the other one had lost us: its count begins again, and so does ours. The message itself says so: the greeting may have been lost
    p.visit = 78; p.message(1, "again"); p.read(60); CHECK(hear(ip, t) && t == "again"); p.hello(me, "Game, 1", "Other", ""); p.message(2, "more"); p.read(60); CHECK(hear(ip, t) && t == "more"); C::tell(other, "new"); p.in.clear(); p.read(150); m = p.kind(2); CHECK(!m.empty() && get(m[0], 26, 4) == 1 && m[0].substr(30) == "new"); p.got(1);
    // the game's packets
    p.in.clear(); packet(10000, other, 10001, "abc", 3); packet(10000, other + 5, 10001, "abc", 3); p.read(80); auto a = p.kind(4); CHECK(a.size() == 1 && get(a[0], 22, 2) == 10000 && get(a[0], 24, 2) == 10001 && a[0].substr(26) == "abc");
    { const u32 z = mem(16), who = mem(16), len = number_at(16), buf = mem(64); memset(g + z, 0, 16); L(sys_net_initialize_network_ex, z); Online on("Me"); u32 s = (u32)L(socket, 2, 2, 0); CHECK(!L(bind, s, address(0, 10000), 16)); std::string o = p.head(4, me); put(o, 10001, 2); put(o, 10000, 2); p.raw(o + "xyz"); p.read(60); { Peer q(p.id, at); std::string f = q.head(4, me); put(f, 1, 2); put(f, 10000, 2); q.raw(f + "bad"); q.read(40); }
      CHECK(L(recvfrom, s, buf, 64, 0x80, who, len) == 3 && !memcmp(g + buf, "xyz", 3) && rd(who + 4) == other && ld16(g + who + 2) == 10001); CHECK(L(recv, s, buf, 64, 0x80) == ~0ull); last_error(c); L(sys_net_finalize_network); }
    // one PC has at most as many places as copies may run on it; a copy that was started again at the same place takes its old one; a goodbye frees it at once
    { std::vector<std::unique_ptr<Peer>> more; for (u32 i = 0; i < PORTS + 2; i++) { more.push_back(std::make_unique<Peer>(0x9000 + i, at)); more.back()->meet("Crowd", ""); } CHECK(neighbours().size() == PORTS); p.id = 0x1234; p.token = 0; p.meet("Reborn", ""); CHECK(neighbours().size() == PORTS && neighbours().back().name == "Reborn"); for (auto& q : more) q->raw(q->head(5, me)); p.read(60); CHECK(neighbours().size() == 1); }
    // strangers are answered, but not without end
    { Peer q(0x4321, at); for (int i = 0; i < 300; i++) { q.hello(0, "Game, 1", "Flood", ""); if (i % 32 == 31) q.read(4); } q.read(60); CHECK(q.in.size() > 0 && q.in.size() <= 192); }
    // an address that the player typed is asked, and our own end is told to everybody
    { Peer q(0x6666, at); C::friend_at("127.0.0.1:" + std::to_string(q.port())); q.read(1400); CHECK(q.kind(1).size() > 0 && !q.in.empty() && get(q.in[0], 14, 8) == 0); }
    p.hello(me, "Game, 1", "Reborn", ""); p.read(20); p.in.clear(); C::stop(); p.read(40); CHECK(p.kind(5).size() == 1); CHECK(!C::running() && neighbours().empty()); SOCKET taken = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in f{}; f.sin_family = AF_INET; f.sin_addr.s_addr = htonl(0x7F000001); f.sin_port = htons(PORT); if (!bind(taken, (sockaddr*)&f, sizeof f)) { CHECK(start({ "Game, 1", "Me", "", PORT, true }) && port() != PORT); C::stop(); } closesocket(taken);      // a second copy on this PC takes the next port
}
static Test t1("onlinenet", memory_net), t2("onlineplayer", signed_in), t3("onlinelink", link);
