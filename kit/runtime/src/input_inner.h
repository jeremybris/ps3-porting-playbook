// What the parts of the input layer share. Only for input*.cpp.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "input.h"
#include "input_double.h"
#include "input_leader.h"
#include "input_teach.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace tmx::input {
extern SRWLOCK lock;                                                  // guards everything below
struct Lock { Lock() { AcquireSRWLockExclusive(&lock); } ~Lock() { ReleaseSRWLockExclusive(&lock); } };
constexpr int PAD_CODES = CODES - PAD_CODE;                           // SDL's buttons by number, then the two triggers

struct Slot {                                                         // a controller of Windows. The thread writes what it does, read() takes it
    bool there = false; Device info; std::string key;                 // key: the same for the same controller when it comes back
    uint8_t value[PAD_CODES]{}, peak[PAD_CODES]{}, seen[PAD_CODES]{}; int16_t axis[4]{}; // peak: the highest it went up to since the last look (not what was held and let go: the gap of a double tap would be a look shorter); seen: the same for hands(), which has looks of its own; axis: left x, left y, right x, right y
    float accel[3]{}, gyro[3]{}; bool motion_seen = false, flick = false; double flick_at = -9;
    uint8_t small = 0, large = 0; uint32_t rgb = 0xFFFFFFFF; bool fresh = true, shaken = false;   // wanted by the game; fresh: the thread has to send it; shaken: a shake is in them (input.cpp)
    double used_at = -99; int twin_of = -1; bool lent = false, touched = false, start_was = false, held[PAD_CODES]{}, act_open = false, stood_in = false; double came = -9, start_at = -9, act_at = -9, act_before = -9; uint32_t apart = 0;      // lent: this one is player 2's, who plays in another copy of the program (input_second.h); start_at: when START went down; act_at, act_before: when its last two buttons went down, those that every controller has; came: when it was plugged in; stood_in: it got the first place while player 2 had no controller; act_open: the last one was not compared with the others yet; apart: a bit for each slot that is surely not this one shown by another program; touched: something was pressed on it; held: pressed since before it came back to the game here, counts again after it was let go
};
void shakes_end();                                                    // the thread of the devices, in each round: a shake whose time is over
constexpr int SLOTS = 8;
extern Slot slots[SLOTS];
struct KeyState { bool down[CODES_KEYS]{}, spent[CODES_KEYS]{}; uint8_t taps[CODES_KEYS]{}; int dx = 0, dy = 0; double used_at = -99, moved_at = -99; };   // taps: presses since the last look. spent: held since before a menu came or went, counts again after it was let go
extern KeyState keys;

struct Config {                                                       // the options in the form they are used in
    int pictures = -1, keyboard_port = 0; bool keyboard_shares = true, background = false;
    int rumble = 100, trigger_motors = 0, adaptive = 0, haptics = 0, haptics_strength = 100, light = -1, dead_zone = 0, trigger_zone = 12; bool direct_sticks = false, nintendo_labels = false, swap_sticks = false, swap_shoulders = false, motion = true, pressure = true; int ps3_driver = 2, poll = 4;
    int mouse_car = 1, mouse_menu = 1, steer_ramp = 100; float mouse_speed = 100; bool invert_y = false;
    std::vector<int> key[TARGETS], pad[TARGETS];
};
extern Config config; extern uint32_t config_version;
void config_init(); extern const OwnKey* own; extern bool own_drives; extern const uint8_t* own_at[WHERES]; bool used_here(int target);   // own: the game's own keys, else null; used_here: this action exists in this game

void leads(int slot, double t); extern Leader leader;                 // with the lock held
extern Teaching lesson; extern bool lesson_skips;                      // teach(): a copy for everybody; the right arrow was pressed
bool twins(int copy, int real);                                       // these two controllers are one (with the lock held); false: no, both have a player in the game
void apart(int copy);                                                 // they are two after all (with the lock held)
void players_are(uint32_t ports);                                     // host.players, asked by the thread of the devices without the lock
extern uint32_t lost_now;                                             // host.lost: a bit for each port
extern bool capturing; extern int captured_code; extern bool paused_by_us;
double now();                                                         // seconds
void say(const char* f, ...); bool in_front();
void used(int slot, double t);                                        // slot -1 = keyboard and mouse: this one was used just now (with the lock held)
void give_ports(); void shares_again();                                                    // after a controller came or went (with the lock held)
void leaves(int slot);                                                // this one is about to go (with the lock held)
bool devices_start(); void devices_stop(); void devices_wake();
extern bool (*is_pretended)(uint32_t id);                                // is this controller made up by a test? (input_devices.cpp) For tests
void lost_releases(double t); extern bool (*windows_says)(int code);     // a key whose release never came (input_devices.cpp); windows_says: is it down? For tests       // the thread that owns SDL and the raw keyboard and mouse
extern bool one; bool second_there(); bool second_waits(); bool second_looked_for(); bool second_shadow(const Slot& s); void second_first_gone(const Slot& s); bool comes_first(int slot); int keyboard_port(); void second_look(int slot, bool start, double t); void second_arrives(int slot); void second_leaves(); void second_gives(int slot, const uint8_t* value, bool flick, bool both, double t);      // input_second.cpp, with the lock held
void second_motors(int slot, double t); int second_strength(); void remote_step(double t);      // without it
Pictures pictures_of(Kind);
inline int shoulder_other(int code) { return code == PAD_CODE + 9 ? PAD_L2 : code == PAD_L2 ? PAD_CODE + 9 : code == PAD_CODE + 10 ? PAD_R2 : code == PAD_R2 ? PAD_CODE + 10 : code; }      // with swap_shoulders L1 and L2, R1 and R2 change places right behind the device, so everything after it (the player's own [buttons] too) sees them changed
int stick_byte(float x);                                              // -1..1 as the game understands it -> 0..255, the opposite of the game's own dead zone
}
