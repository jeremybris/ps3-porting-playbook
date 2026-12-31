// Split-screen in the campaign: player 2 presses START, and this program runs a second time and comes into player 1's game (src/splitscreen.cpp)
#pragma once
#include "rt.h"
namespace tmx::rt::split {
struct Choice { u32 layout = 1; bool sound = false; };                 // user/splitscreen.ini. layout: 0 off, 1 side by side, 2 top and bottom. sound: player 2's copy plays its effects too
Choice choice(); void change(const Choice& c);
bool second();                                                        // this is player 2's copy
bool reserved();                                                      // player 2 is on the way in: nobody else gets the place
bool hosts();                                                         // player 1's copy keeps its game open for player 2, though nobody else can find it
const std::string& key();                                             // the secret by which player 2's copy is known to player 1's
bool in_shell(const u8* m);                                            // the main menu is there, no game runs
void ready();                                                         // code_ready
void film(const std::string& name);                                   // the game opens this menu film
void file(const std::string& guest);                                  // the game looks for this file
u32 rate_most();                                                      // the most pictures a second while two play; 0: as the player wants
std::string state(); void press();                                    // the row "Player 2" of the menu: what it says, and what left, right and X do
}
