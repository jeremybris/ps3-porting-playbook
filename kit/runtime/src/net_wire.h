// The network of a console that is on one, for a game that is played between PCs. Without net_online nothing here does anything, and the console has no cable, as before.
//
// The game itself never gets a socket of the PC. It sees a small network that exists only in memory: itself at 127.x and NET_ME, servers that the port plays for it (net_listen and so on, on 127.0.0.1), and the other
// players at 10.88.0.2 and on. A packet to one of those, or with to_ip NET_ALL to all of them (a socket with SO_BROADCAST), goes to net_out, one from them comes in by net_in; copies.cpp carries them between the PCs. Every other address stays unreachable (ENETUNREACH).
#pragma once
#include "rt.h"
namespace tmx::rt {
constexpr u32 NET_ME = 0x0A580001;                                    // 10.88.0.1: this console. Each PC gives the others numbers of its own, so nothing has to be agreed
constexpr u32 NET_ALL = 0xFFFFFFFF; inline bool net_everybody(u32 ip) { return ip == NET_ALL || ip == (NET_ME | 0xFFFF); }      // broadcast: the network is 10.88.0.0/16
inline bool net_neighbour(u32 ip) { return ip >> 16 == NET_ME >> 16 && ip != NET_ME && (ip & 0xFFFF) != 0xFFFF && (ip & 0xFFFF); }
void net_online(bool on, const std::string& player = {});             // the cable, and who is signed in (1 to 16 characters; empty: nobody). Any thread, at any time; games look every now and then
bool net_is_online(); std::string net_player();                       // net_player: empty while there is no cable
void net_later(u64 us, std::function<void(Ppu&)> f);                   // inside one of the next calls of cellSysutilCheckCallback
// Friends and invitations (np.cpp). Who counts as a friend is the port's business; names are those of net_online. Any thread
void net_friends(const std::vector<std::string>& names);              // the friends that are there now. The game is told of each one that comes and goes, and of the first ones before it hears that these were all
extern void (*net_invite)(const std::string& to, const std::string& data);      // set once, before net_online: the player has invited a friend; `data` is what the game sends along (at most 512 bytes, often a number of the player or the room). Called on a thread of the game
void net_invited(const std::string& from, const std::string& data);   // an invitation has come: the game is told and shows it in its own way; the player answers it in the console's window. The same friend's next one takes the place of the first
void net_uninvited(const std::string& from);                          // it does not count any more
// Packets between players
extern void (*net_out)(u32 from_port, u32 to_ip, u32 to_port, const char* data, size_t size);      // set once, before net_online. Called with the lock of the sockets held: it must not come back here
void net_in(u32 from_ip, u32 from_port, u32 to_port, const char* data, size_t size);
// Servers inside the program. An end is one connection
struct NetEnd; using NetEndPtr = std::shared_ptr<NetEnd>;
void net_listen(u32 port); NetEndPtr net_accept(u32 port);             // null: nobody has come
std::string net_take(NetEndPtr& e, bool& over);                       // what has come since the last time; over: and nothing more will
void net_give(NetEndPtr& e, const std::string& data); void net_drop(NetEndPtr& e);
void net_wait(u32 ms); void net_wake();                                // until something happens to any socket, or net_wake
}
