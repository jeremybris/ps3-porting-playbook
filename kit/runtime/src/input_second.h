// Split-screen by two copies of the program (second.h): the first copy keeps all controllers of the PC and lends one to the second copy, which opens none. What both of them know lies in a piece of shared memory.
// Why not a controller for each copy: two equal ones cannot be told apart by two programs, some ways to a controller let only one program in, and opening one tells its motors something.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
namespace tmx::input {
constexpr int SECOND_BUTTONS = 34;                                    // SDL's buttons by number, then the two triggers
struct SecondPad {                                                    // the lent controller as it is now, before the player's own choices (buttons, dead zone, swapped shoulders): those are the second copy's
    uint32_t there, kind, pictures, rumble, motion, flicks; char name[64];
    uint8_t value[SECOND_BUTTONS], top[SECOND_BUTTONS]; uint32_t presses[SECOND_BUTTONS]; int16_t axis[4]; float accel[3], gyro[3];      // presses: how often a button went down, so that a tap between two looks is not lost; top: how far it went the last time
};
struct SecondShared {
    uint32_t magic, bytes;
    std::atomic<uint32_t> turn; SecondPad pad;                        // turn: odd while the first copy writes
    std::atomic<uint32_t> pointer;                                    // the first copy wants Windows' pointer to be seen
    std::atomic<uint32_t> front;                                      // the player is here: one of the two windows is in front
    std::atomic<uint32_t> motors, strength, beat;                     // from the second copy: small << 8 | large, how strong in percent; beat grows with every look of its controller thread
    // for second.cpp
    std::atomic<uint32_t> layout, shows, leaves, over; std::atomic<uint64_t> first, second; std::atomic<uint32_t> process; char why[128];
    std::atomic<uint32_t> hdr; std::atomic<float> hdr_scene, hdr_menus, hdr_peak, hdr_black; std::atomic<uint32_t> hdr_look;      // the first copy's choice for HDR, always as it is now: the two halves of one screen must not differ. hdr: 1 off, 2 on, 0 not said yet
};
SecondShared* second_shared();                                        // the first copy makes it, the second one opens it; nullptr: it cannot be had
const char* second_name();                                            // the value of TMX_SECOND for the second copy
bool in_front();                                                      // the player is at this program: one of its windows is in front, with split-screen also the other copy's
bool remote();                                                        // this program is the second copy: it has one controller, the lent one, and neither keyboard nor mouse
// The first copy, from any thread
void one_player(bool on);                                             // the game sees port 0 only, whatever else is plugged in
void second_wanted(bool on, bool any = false);                        // START on a controller that is not player 1's lends it. any: also player 1's own, who goes on with the keyboard; until it was lent or this is called again
struct SecondState { bool joined, plugged, leaves; uint32_t joins; }; SecondState second_state();      // joins grows with each new second player. leaves: SELECT and START were held for a second and a half
void second_end();                                                    // the second copy has ended or did not start: the controller is an ordinary one again
}
