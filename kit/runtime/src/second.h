// Split-screen for a game that only knows two players on two consoles: the program runs twice on this PC, the two copies play together over the game's own network play (copies.h, only_here), and the second one's window lies over
// one half of the first one's. For the player it is one window and one program: the second copy has no entry in the taskbar, never takes the keyboard, follows every move of the first window and ends with it, however that ends.
// The controllers: input_second.h. When a game joins, what it shows and when it leaves is the port's part.
#pragma once
#include "rt.h"
namespace tmx::input { struct SecondShared; }
namespace tmx::rt::second {
enum Layout : u32 { WHOLE, LEFT_RIGHT, TOP_BOTTOM };                  // the first copy has the left or the upper half
enum Step : u32 { NOBODY, STARTS, PLAYS, LEAVES };
using Variables = std::vector<std::pair<std::string, std::string>>;
Variables variables(const Variables& now, const Variables& start, const Variables& with, const std::string& user, const std::string& log);      // the second copy's environment. Nothing of the first one's settings, saves, log or test wishes gets into it: only what is on a short list, [start] of game.txt, and `with`
// ---- the first copy
bool begin(const Variables& with, u32 layout);                        // starts the second one, with `user`/player2 as its folder and a log of its own; false: it runs already, or Windows refuses
void end();                                                           // it is to leave: the whole window is player 1's at once, and after six seconds it is ended
Step step(); u32 layout(); void layout_set(u32 layout);               // also while both play
std::string last_word();                                              // why the last one left; empty: it did not say
void hdr_tell(input::SecondShared&); void hdr_take(const input::SecondShared&);      // the settings for HDR go over to the second copy by themselves, also while both play
void part_of(u32 layout, bool second, long width, long height, RECT& r);      // the half of a window's inside
// ---- the second copy
bool is();
void plays();                                                         // the player is in the game: the window appears, and the first copy draws into its half
bool shown(); bool leave_asked();
void goodbye(const char* why);                                        // the window goes at once; the port then leaves the game in peace and calls finish(0)
bool follow(HWND own);                                                // the window's own thread, again and again: where the window belongs now. false: the first copy is not there
}
