// Two-player games between PCs. src/online.cpp: the player's choice, the socket and the game's hooks. src/ea_service.cpp: what EA's servers used to answer.
#pragma once
#include "rt.h"
namespace tmx::rt::online {
struct Choice { bool play = false; std::string name, address; u32 port = 0; };      // user/online.ini
Choice choice(); void change(const Choice& c);                          // change: at once, and written into the file
bool step_address(int way); std::string shown_address();                 // the menu: only the local network, the address of the file, or one that lies in the clipboard
std::string state();                                                    // one line for the menu
bool place_taken();                                                     // somebody else than player 2 of this PC is in the hosted game
std::string split_host();                                              // for player 2's copy: the name of player 1's game as soon as that has let it in; empty: not yet
void split_changed(); void later();                                     // split-screen was switched on or off; later: a change that has waited for the end of a game for two on this PC
void ready();                                                           // code_ready: reads the file and takes the hooks
constexpr u32 FESL = 18720, THEATER = 18725, MESSENGER = 18726, GAME_PORT = 10000;      // ports inside the game's own small network, none of the PC's
void serve();                                                           // the thread of the service, for ever
std::string serving();                                                  // "", "ready", "hosting", "playing"
}
