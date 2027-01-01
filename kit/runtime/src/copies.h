// Copies of one game find each other and talk: on the local network by themselves, over the internet by an address that the player types. One UDP socket of the PC, opened by start() and closed by stop();
// nothing else of the port opens one. No server in between, IPv4 only, and what is sent is not encrypted.
//
// Every copy has a random number. A neighbour counts only once it has given back a token that was sent to its address, so nobody can take a neighbour's place or make this PC send to a third one by a false sender. What is said is not encrypted.
#pragma once
#include "rt.h"
namespace tmx::rt::copies {
constexpr u32 PORTS = 4;                                              // the first free one of so many is taken, for several copies on one PC
struct Options { std::string game, name, friend_address; u32 port = 0; bool only_here = false, same_numbers = false; };      // only_here: copies on this PC and nothing else, for tests: no question of the firewall. game: only copies with the same text see each other (title and version of what they say). friend_address: "1.2.3.4", "name.example", either with ":port", or empty. same_numbers: a neighbour has the same address in every copy, made of its random number, for games in which players tell each other the addresses of third ones; without it each copy counts for itself. This copy still calls itself NET_ME
struct Neighbour { u32 ip = 0; std::string name, about; u64 place = 0; };      // ip: its address in the game's network (net_wire.h), 10.88.0.2 and on, another one each time it comes. place: the PC where it really is, which stays the same (on this PC: the copy)
void friend_at(const std::string& address);                              // another address, while it runs: those already found stay
bool start(const Options& o); void stop(); bool running(); u32 port();  // start: false if no port is free. A second start ends the first one
void stay_here();                                                     // while it runs: from now on as with only_here, for a player who switches online play off while a second copy on this PC still needs the link
void play_with(const std::vector<u32>& ips);                          // once called, the game gets packets of these neighbours only. Without it everybody who found this copy can send the game what they like, also somebody who was refused
void about(const std::string& text);                                  // what this copy tells all of them, at most 1000 bytes; the last one counts
std::vector<Neighbour> neighbours();
void tell(u32 ip, const std::string& message);                        // at most 1000 bytes. It arrives once and in order, or the neighbour is lost
bool hear(u32& ip, std::string& message);                             // the next one that came; net_wait returns when there may be one
u64 random();                                                         // from the system's generator, never 0: for numbers that nobody may guess
void packet(u32 from_port, u32 to_ip, u32 to_port, const char* data, size_t size);      // for net_out: at once, may be lost
}
