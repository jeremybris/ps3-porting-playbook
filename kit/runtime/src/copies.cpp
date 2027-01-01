#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <bcrypt.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "bcrypt.lib")
using socklen_t = int;
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/random.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include "copies.h"
#include "net_wire.h"
#include <algorithm>
#include <cstring>
#include <mutex>
#include <thread>
namespace tmx::rt::copies {
#ifdef _WIN32
using Handle = SOCKET; static const Handle NONE = INVALID_SOCKET; static void shut(Handle h) { closesocket(h); }
static bool ready() { static const bool ok = [] { WSADATA d; return !WSAStartup(MAKEWORD(2, 2), &d); }(); return ok; }
static u64 random64() { u64 x = 0; do BCryptGenRandom(nullptr, (PUCHAR)&x, sizeof x, BCRYPT_USE_SYSTEM_PREFERRED_RNG); while (!x); return x; }
#else
using Handle = int; static const Handle NONE = -1; static void shut(Handle h) { close(h); }
static bool ready() { return true; }
static u64 random64() { u64 x = 0; do if (getrandom(&x, sizeof x, 0) != sizeof x) x = 0; while (!x); return x; }
#endif
u64 random() { return random64(); }
using At = sockaddr_in;
static At at(u32 ip, u32 port) { At a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(ip); a.sin_port = htons((u16)port); return a; }
static bool here_too(const At& a) { return ntohl(a.sin_addr.s_addr) == 0x7F000001; }
static bool same(const At& a, const At& b) { return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port; }
static std::string shown(const At& a) { const u32 x = ntohl(a.sin_addr.s_addr); char b[32]; snprintf(b, sizeof b, "%u.%u.%u.%u:%u", x >> 24, x >> 16 & 255, x >> 8 & 255, x & 255, ntohs(a.sin_port)); return b; }

// ---- a packet: "TMXC", version, kind, sender's number (8), receiver's (8, 0: whoever hears it), then in every kind but HELLO the receiver's token given back (8), then by kind
// HELLO: visit (4), token for the receiver (8), the receiver's token given back (8), then game, name, about, each with its length (2) in front. MESSAGE: visit (4), number (4), text. GOT: the message's visit (4), number (4). GAME: port from (2), port to (2), data. BYE
//
// The token proves that somebody really is where its packets seem to come from: it is made of the address, and only who gets our answer there can give it back. Before that nothing is kept and nobody gets more than one short answer,
// so a false sender can neither put itself in a neighbour's place nor make this PC send to a third one
enum : u8 { VERSION = 3, HELLO = 1, MESSAGE = 2, GOT = 3, GAME = 4, BYE = 5 };
constexpr size_t HEAD = 22, MOST = 1000, LARGEST = 2048; constexpr u64 LOST = 15000000, AGAIN = 200000, EVERY = 1000000; constexpr size_t NEIGHBOURS = 32, WAITING = 256; constexpr u64 QUIET = 3000000, ASK_AGAIN = 5000000, ASK_ANEW = 60000000; constexpr u32 ANSWERS = 64;      // QUIET: only after so long may a neighbour be somewhere else. ANSWERS: to strangers, in one second
static void put(std::string& o, u64 x, int bytes) { while (bytes--) o += (char)(x >> 8 * bytes); }
static void put_text(std::string& o, const std::string& s) { put(o, s.size(), 2); o += s; }
struct Reader { const u8* p; size_t n; bool ok = true;                // never reads behind the packet: then ok is false, and what it gave is 0 or empty
    u64 number(int bytes) { if (n < (size_t)bytes) { ok = false; n = 0; return 0; } u64 x = 0; for (int i = 0; i < bytes; i++) x = x << 8 | *p++; n -= (size_t)bytes; return x; }
    std::string text() { const size_t k = (size_t)number(2); if (k > n) { ok = false; n = 0; return {}; } std::string s((const char*)p, k); p += k; n -= k; return s; } };
struct Known {
    u64 id; u32 ip; At where; std::string name, about; u64 heard, token = 0; u32 visit = 0, its_visit = 0;      // token: what it gave us. visit: random, new when one of the two had lost the other: then both count their messages from 1 again
    std::deque<std::pair<u32, std::string>> out; u32 next_out = 1, next_in = 1; u64 sent = 0; };
static std::mutex m; static std::vector<Known> known; static std::deque<std::pair<u32, std::string>> heard_; static Options now; static std::string mine; static u64 me, secret[2]; static Handle sock = NONE; static u32 bound, next_ip; static std::vector<At> friends; static std::thread* worker; static std::atomic<bool> on; static std::mutex starting; static bool chosen; static std::vector<u32> partners;      // chosen: only partners' packets reach the game
static bool looking; static u64 looked, answers_since; static u32 answers;      // of the friend's address; of the answers to strangers
static u64 proof(const At& a, u64 who) {                               // SipHash-2-4 of the address and the number, with a key of this run
    u64 v0 = secret[0] ^ 0x736F6D6570736575, v1 = secret[1] ^ 0x646F72616E646F6D, v2 = secret[0] ^ 0x6C7967656E657261, v3 = secret[1] ^ 0x7465646279746573; const auto turn = [](u64 x, int n) { return x << n | x >> (64 - n); };
    const auto round = [&](int n) { while (n--) { v0 += v1; v1 = turn(v1, 13) ^ v0; v0 = turn(v0, 32); v2 += v3; v3 = turn(v3, 16) ^ v2; v0 += v3; v3 = turn(v3, 21) ^ v0; v2 += v1; v1 = turn(v1, 17) ^ v2; v2 = turn(v2, 32); } };
    for (u64 x : { who, (u64)a.sin_addr.s_addr << 32 | a.sin_port, (u64)16 << 56 }) { v3 ^= x; round(2); v0 ^= x; } v2 ^= 0xFF; round(4); return v0 ^ v1 ^ v2 ^ v3;
}
static void send_to(const At& a, const std::string& s) { if (sock != NONE) sendto(sock, s.data(), (int)s.size(), 0, (const sockaddr*)&a, sizeof a); }
static std::string head(u8 kind, u64 to) { std::string o = "TMXC"; o += (char)VERSION; o += (char)kind; put(o, me, 8); put(o, to, 8); return o; }
static std::string head(u8 kind, const Known& k) { std::string o = head(kind, k.id); put(o, k.token, 8); return o; }
static std::string hello(u64 to, u32 visit, u64 token, u64 back, bool all) { std::string o = head(HELLO, to); put(o, visit, 4); put(o, token, 8); put(o, back, 8); put_text(o, now.game); put_text(o, now.name); put_text(o, all ? mine : ""); return o; }
static void greet(const Known& k) { send_to(k.where, hello(k.id, k.visit, proof(k.where, k.id), k.token, true)); }
static void meet(Known& k, u32 visit) { if (!visit || visit == k.its_visit) return; if (k.its_visit) { k.next_in = 1; k.next_out = 1; k.sent = 0; for (auto& x : k.out) x.first = k.next_out++; } k.its_visit = visit; }
static Known* by_ip(u32 ip) { for (auto& k : known) if (k.ip == ip) return &k; return nullptr; }
static u32 shared_ip(u64 who) { return NET_ME + 1 + (u32)(who % 65533); }      // 10.88.0.2 to 10.88.255.254
static bool is_friend(const At& a) { return std::any_of(friends.begin(), friends.end(), [&](auto& f) { return same(f, a); }); }

static std::vector<u32> broadcasts() {                                // of every network this PC is in: 255.255.255.255 alone goes out by one of them only
    std::vector<u32> r{ 0xFFFFFFFF };
#ifdef _WIN32
    INTERFACE_INFO i[32]; DWORD n = 0; if (WSAIoctl(sock, SIO_GET_INTERFACE_LIST, nullptr, 0, i, sizeof i, &n, nullptr, nullptr)) return r;
    for (DWORD k = 0; k < n / sizeof *i; k++) if ((i[k].iiFlags & (IFF_UP | IFF_LOOPBACK)) == IFF_UP) { const u32 ip = ntohl(i[k].iiAddress.AddressIn.sin_addr.s_addr), mask = ntohl(i[k].iiNetmask.AddressIn.sin_addr.s_addr); if (ip && mask && ~mask) r.push_back(ip | ~mask); }
#else
    ifaddrs* all = nullptr; if (getifaddrs(&all)) return r; for (auto* i = all; i; i = i->ifa_next) if (i->ifa_addr && i->ifa_netmask && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & (IFF_UP | IFF_LOOPBACK)) == IFF_UP) { const u32 ip = ntohl(((At*)i->ifa_addr)->sin_addr.s_addr), mask = ntohl(((At*)i->ifa_netmask)->sin_addr.s_addr); if (ip && mask && ~mask) r.push_back(ip | ~mask); } freeifaddrs(all);
#endif
    std::sort(r.begin(), r.end()); r.erase(std::unique(r.begin(), r.end()), r.end()); return r;
}
static std::vector<At> look_up(const Options& o) {                     // may take seconds when it asks a name server: not with the lock held
    std::string h = o.friend_address; std::erase_if(h, [](char x) { return x == ' ' || x == '\t'; }); if (h.empty()) return {}; u32 first = o.port, count = PORTS; if (const size_t c = h.rfind(':'); c != h.npos) { first = (u32)atoi(h.c_str() + c + 1); count = 1; h.resize(c); if (!first || first > 65535) return {}; }
    addrinfo want{}, *all = nullptr; want.ai_family = AF_INET; want.ai_socktype = SOCK_DGRAM; std::vector<At> r; if (getaddrinfo(h.c_str(), nullptr, &want, &all) || !all) return r; const u32 ip = ntohl(((At*)all->ai_addr)->sin_addr.s_addr); freeaddrinfo(all); for (u32 i = 0; i < count; i++) r.push_back(at(ip, first + i)); return r;
}
static void take(const At& from, const u8* p, size_t n) {              // a packet from outside: nothing in it is believed
    if (n < HEAD || memcmp(p, "TMXC", 4) || p[4] != VERSION) return; Reader r{ p + 6, n - 6 }; const u8 kind = p[5]; const u64 who = r.number(8), to = r.number(8); if (!who || who == me || (to && to != me)) return;
    std::unique_lock l(m); if (!on || (now.only_here && !here_too(from))) return; auto i = std::find_if(known.begin(), known.end(), [&](auto& k) { return k.id == who; }); Known* k = i == known.end() ? nullptr : &*i;
    if (kind == HELLO) {
        const u32 visit = (u32)r.number(4); const u64 token = r.number(8), back = r.number(8); const std::string game = r.text(), name = r.text(), what = r.text(); if (!r.ok || r.n) return; if (game != now.game) { static bool told; if (!told) { told = true; log("copies: somebody at %s plays another game or version", shown(from).c_str()); } return; }
        if (name.empty() || name.size() > 32 || what.size() > MOST || std::any_of(name.begin(), name.end(), [](char x) { return (u8)x < 32 || x == 127; })) return; const u64 t0 = micros(); const bool here = k && same(k->where, from); if (k && (here ? !to : t0 - k->heard < QUIET)) return;      // a question for everybody from one that we know; or known, and heard of at another place a moment ago
        if (!to || back != proof(from, who)) { if (t0 - answers_since >= 1000000) { answers_since = t0; answers = 0; } if (answers++ < ANSWERS) send_to(from, hello(who, 0, proof(from, who), token, false)); return; }
        const bool first = !k;
        if (first) {
            std::erase_if(known, [&](auto& x) { return same(x.where, from); });      // the same copy, started again
            if (std::count_if(known.begin(), known.end(), [&](auto& x) { return x.where.sin_addr.s_addr == from.sin_addr.s_addr; }) >= PORTS) return;
            if (known.size() >= NEIGHBOURS) { auto x = is_friend(from) ? std::find_if(known.begin(), known.end(), [](auto& y) { return !is_friend(y.where); }) : known.end(); if (x == known.end()) return; known.erase(x); }
            u32 ip = shared_ip(who); if (now.same_numbers) { if (by_ip(ip) || ip == shared_ip(me)) { static bool told; if (!told) { told = true; log("copies: %s has the address of another copy by chance and is left out; starting it again helps", name.c_str()); } return; } }
            else { do next_ip = next_ip % 60000 + 1; while (by_ip(NET_ME + next_ip)); ip = NET_ME + next_ip; } known.push_back({ who, ip, from, name, what, t0, token, (u32)random64() | 1 }); k = &known.back();
        }
        meet(*k, visit); k->where = from; k->token = token; k->heard = t0; k->name = name; k->about = what; if (first) { static u32 told; if (told++ < 300) log("copies: %s is at %s, here 10.88.%u.%u", name.c_str(), shown(from).c_str(), k->ip >> 8 & 255, k->ip & 255); greet(*k); } l.unlock(); net_wake(); return;
    }
    if (!k || to != me || !same(k->where, from) || r.number(8) != proof(from, who) || !r.ok) return;      // both numbers can be heard by everybody on the network, the token only by who is there
    if (kind == MESSAGE) {
        const u32 visit = (u32)r.number(4), number = (u32)r.number(4); if (!r.ok || r.n > MOST) return; meet(*k, visit); if (number > k->next_in) return;      // one before it is still missing and comes again first
        if (number == k->next_in) { if (heard_.size() >= WAITING) return; k->next_in++; heard_.push_back({ k->ip, std::string((const char*)r.p, r.n) }); } std::string o = head(GOT, *k); put(o, visit, 4); put(o, number, 4); send_to(from, o); l.unlock(); net_wake();
    } else if (kind == GOT) { const u32 visit = (u32)r.number(4), number = (u32)r.number(4); if (r.ok && visit == k->visit && !k->out.empty() && k->out.front().first == number) { k->out.pop_front(); k->sent = 0; } }
    else if (kind == GAME) { const u32 a = (u32)r.number(2), b = (u32)r.number(2); if (!r.ok) return; const u32 ip = k->ip; if (chosen && std::find(partners.begin(), partners.end(), ip) == partners.end()) return; l.unlock(); net_in(ip, a, b, (const char*)r.p, r.n); }
    else if (kind == BYE) { static u32 told; if (told++ < 300) log("copies: %s says goodbye", k->name.c_str()); known.erase(i); l.unlock(); net_wake(); }
}
static void look_again() {                                             // with the lock held: asks for the friend's address by a thread of its own. An old answer stays until there is a new one
    looking = true; looked = micros(); std::thread([o = now, mine_ = me] { auto f = look_up(o); std::lock_guard l(m); looking = false; if (!on || me != mine_ || now.friend_address != o.friend_address) return; static std::string told; if (f.empty() && told != o.friend_address) { told = o.friend_address; log("copies: the friend's address is not known, it will be asked for again"); } if (!f.empty()) friends = std::move(f); }).detach();
}
static void work() {
#ifdef _WIN32
    SetThreadDescription(GetCurrentThread(), L"copies"); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
#endif
    u64 due = 0; std::vector<u32> wide; u32 round = 0; std::vector<u8> b(LARGEST);
    while (on) {
        fd_set s; FD_ZERO(&s); FD_SET(sock, &s); timeval t{ 0, 50000 }; if (select((int)sock + 1, &s, nullptr, nullptr, &t) > 0) for (int i = 0; i < 64; i++) { At from{}; socklen_t z = sizeof from; const int n = (int)recvfrom(sock, (char*)b.data(), (int)b.size(), 0, (sockaddr*)&from, &z); if (n < 0) break; take(from, b.data(), (size_t)n); }
        const u64 t0 = micros(); if (t0 >= due && !now.only_here && !(round++ % 10)) wide = broadcasts(); std::lock_guard l(m); if (!on) break;
        std::erase_if(known, [&](auto& k) { if (t0 - k.heard < LOST || t0 < k.heard) return false; log("copies: %s is gone", k.name.c_str()); return true; });
        for (auto& k : known) if (!k.out.empty() && (!k.sent || t0 - k.sent >= AGAIN)) { k.sent = t0; std::string o = head(MESSAGE, k); put(o, k.visit, 4); put(o, k.out.front().first, 4); send_to(k.where, o + k.out.front().second); }
        if (t0 < due) continue; due = t0 + EVERY; const std::string any = hello(0, 0, 0, 0, false); for (auto& k : known) greet(k);
        if (!now.friend_address.empty() && !looking && t0 - looked > (friends.empty() ? ASK_AGAIN : ASK_ANEW) && std::none_of(known.begin(), known.end(), [](auto& k) { return is_friend(k.where); })) look_again();
        if (now.only_here) wide.clear(); for (u32 p = 0; p < PORTS; p++) { for (u32 ip : wide) send_to(at(ip, now.port + p), any); if (now.port + p != bound) send_to(at(0x7F000001, now.port + p), any); }
        for (auto& f : friends) if (std::none_of(known.begin(), known.end(), [&](auto& k) { return same(k.where, f); })) send_to(f, any);
    }
}
static void end() { if (!on.exchange(false)) return; worker->join(); delete worker; worker = nullptr; std::lock_guard l(m); for (auto& k : known) send_to(k.where, head(BYE, k)); shut(sock); sock = NONE; known.clear(); heard_.clear(); friends.clear(); bound = 0; log("copies: the socket is closed"); }
void stop() { std::lock_guard s(starting); end(); }
bool running() { return on; }
u32 port() { std::lock_guard l(m); return bound; }
bool start(const Options& o) {
    std::lock_guard s(starting); end(); if (!ready() || !o.port || o.port + PORTS > 65535) return false; const Handle h = socket(AF_INET, SOCK_DGRAM, 0); if (h == NONE) return false; int yes = 1, room = 1 << 18; setsockopt(h, SOL_SOCKET, SO_BROADCAST, (const char*)&yes, sizeof yes); setsockopt(h, SOL_SOCKET, SO_RCVBUF, (const char*)&room, sizeof room);
#ifdef _WIN32
    setsockopt(h, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&yes, sizeof yes); u_long nb = 1; ioctlsocket(h, FIONBIO, &nb); BOOL no = FALSE; DWORD n = 0; WSAIoctl(h, _WSAIOW(IOC_VENDOR, 12), &no, sizeof no, nullptr, 0, &n, nullptr, nullptr);      // SIO_UDP_CONNRESET: a neighbour that is gone must not end our reading
#else
    fcntl(h, F_SETFL, O_NONBLOCK);
#endif
    u32 p = 0; for (; p < PORTS; p++) { const At a = at(o.only_here ? 0x7F000001 : 0, o.port + p); if (!bind(h, (const sockaddr*)&a, sizeof a)) break; } if (p == PORTS) { shut(h); log("copies: no port from %u to %u is free", o.port, o.port + PORTS - 1); return false; }
    { std::lock_guard l(m); now = o; now.name.resize(std::min<size_t>(now.name.size(), 32)); me = random64(); for (u64& x : secret) x = random64(); sock = h; bound = o.port + p; next_ip = 0; partners.clear(); on = true; } log("copies: %s listens on UDP %u%s", o.name.c_str(), o.port + p, o.friend_address.empty() ? "" : ", and asks at the friend's address");
    worker = new std::thread(work); friend_at(o.friend_address); return true;
}
void friend_at(const std::string& address) { std::lock_guard l(m); if (!on) return; now.friend_address = address; friends.clear(); if (!address.empty()) look_again(); }
void stay_here() {
    std::lock_guard l(m); if (!on || now.only_here) return; now.only_here = true; now.friend_address.clear(); friends.clear();
    std::erase_if(known, [](auto& k) { if (here_too(k.where)) return false; send_to(k.where, head(BYE, k)); return true; }); log("copies: only copies on this PC from now on");
}
void play_with(const std::vector<u32>& ips) { std::lock_guard l(m); chosen = true; partners = ips; }
void about(const std::string& t) { std::lock_guard l(m); if (t == mine) return; mine = t.substr(0, MOST); if (on) for (auto& k : known) greet(k); }
std::vector<Neighbour> neighbours() { std::lock_guard l(m); std::vector<Neighbour> r; for (auto& k : known) r.push_back({ k.ip, k.name, k.about, (u64)ntohl(k.where.sin_addr.s_addr) << 16 | (here_too(k.where) ? ntohs(k.where.sin_port) : 0) }); return r; }
void tell(u32 ip, const std::string& t) { std::lock_guard l(m); if (Known* k = by_ip(ip); k && t.size() <= MOST && k->out.size() < WAITING) k->out.push_back({ k->next_out++, t }); }
bool hear(u32& ip, std::string& t) { std::lock_guard l(m); if (heard_.empty()) return false; ip = heard_.front().first; t = std::move(heard_.front().second); heard_.pop_front(); return true; }
void packet(u32 from, u32 to_ip, u32 to, const char* d, size_t n) { if (n > 1900) return; std::lock_guard l(m); for (auto& k : known) if (k.ip == to_ip || to_ip == NET_ALL) { std::string o = head(GAME, k); put(o, from, 2); put(o, to, 2); o.append(d, n); send_to(k.where, o); } }
}
