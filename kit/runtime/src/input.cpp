// The middle of the input layer: which device belongs to which player, what the game sees at each look, and which pictures belong on the screen. The devices themselves are in input_devices.cpp.
#include "input_inner.h"
#include "input_haptics.h"
#include "input_second.h"
#include <atomic>
#include <cstdarg>

namespace tmx::input {
SRWLOCK lock = SRWLOCK_INIT; Host host{}; Slot slots[SLOTS]; KeyState keys; bool capturing, paused_by_us; int captured_code;
static int shown = -2, shown_port[PORTS];                             // the device whose pictures are on the screen: slot, -1 = keyboard and mouse, -2 = none yet
static uint32_t changes = 1; static bool sdl_there, running;
static bool lost[PORTS]; static Pictures lost_set[PORTS];                                          // the controller that was played with here is gone, and no key has been pressed since
static uint32_t playing;                                              // the ports with a player of this PC in the game, 0 = not known
static bool orphan[PORTS];                                            // the controller of this player went while it was played with, and nobody goes on here yet: the first one that is used and has no player of its own takes the place
static int farewell[PORTS]; static double farewell_at[PORTS];                                    // looks for which Start is still pressed at such a place: within a match the game does nothing by itself when a controller goes, so it is paused first and then told
static struct Remembered { std::string key; int port; } remembered[16]; static int remembered_next;

double now() { static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart / (double)f.QuadPart; }
void say(const char* f, ...) { if (!host.say) return; char s[400]; va_list a; va_start(a, f); vsnprintf(s, sizeof s, f, a); va_end(a); host.say(s); }
bool in_front() {
    if (remote()) { SecondShared* s = second_shared(); return s && s->front; } if (second_there()) if (SecondShared* s = second_shared(); s && s->process) { DWORD id = 0; HWND w = GetForegroundWindow(); if (w && GetWindowThreadProcessId(w, &id) && id == s->process) return true; }      // split-screen: both windows are the player's
    if (host.in_front) return host.in_front(); DWORD id = 0; HWND w = GetForegroundWindow(); return w && GetWindowThreadProcessId(w, &id) && id == GetCurrentProcessId(); }
static Where where_of(uint32_t p) { return host.where ? host.where(p) : IN_CAR; }
static Scheme scheme_of(uint32_t p) { return host.scheme ? host.scheme(p) : CLASSIC; }

// ---- where the keys go. The option says who drives with them. In a menu they go to that player if the menu listens to them, else to the one who leads the menus: always to one place only, so a key is one step
struct Keys { int port; bool all; }; static Keys keys_now{ -1, false }; static int keys_lead;        // all: false = somebody else drives there, only the pause key and Enter count. keys_now, keys_lead: the last answer, for those who have the lock
int keyboard_port() { return one && config.keyboard_port > 0 ? 0 : config.keyboard_port; }      // the game sees one player only: whoever is there is that one, whatever the options for split-screen say
static int keys_port() { return !host.menu ? keyboard_port() : keys_now.all ? keys_now.port : -1; }
static bool stands_in(uint32_t p) { return host.menu && (!p || (int)p == keys_lead); }               // here the keyboard is there for the game even if it plays elsewhere or not at all: without any controller the menus still need somebody
static Keys keys_go() {  // without the lock
    int k; { Lock l; k = keyboard_port(); } if (!host.menu) return { k, true }; int lead = host.first_port ? host.first_port() : -1; if (lead < 0 || lead >= (int)PORTS) lead = 0; Keys r{ k, true };
    if (k < 0 || where_of((uint32_t)k) == IN_MENU) { if (where_of((uint32_t)lead) != IN_MENU) r = { lead, false }; else { uint32_t m = host.menu() & ((1u << PORTS) - 1); if (k < 0 || (m && !(m >> k & 1))) { r.port = lead; if (m && !(m >> lead & 1)) for (r.port = 0; !(m >> r.port & 1);) r.port++; } } }
    Lock l; if (r.port != keys_now.port || r.all != keys_now.all) changes++; keys_now = r; keys_lead = lead; return r;
}

// ---- who plays where
static bool keys_at(uint32_t p) { return keyboard_port() == (int)p; }
static bool keys_share() { return config.keyboard_shares || one; }
static Slot* pad_at(uint32_t p) { for (auto& s : slots) if (s.there && !s.info.twin && !s.lent && s.info.port == (int)p) return &s; return nullptr; }
uint32_t lost_now; static void tell_lost(uint32_t p, bool gone) { if (gone) lost_now |= 1u << p; else lost_now &= ~(1u << p); }      // the thread of the devices tells it, without the lock
void give_ports() {  // a controller keeps its port; one that comes back gets its old one if that is free and somebody is player 1, so one alone is always player 1; a new one gets the first free one
    auto free = [](int p) { return !(p == 1 && second_there()) && !pad_at((uint32_t)p) && !(keys_at((uint32_t)p) && !keys_share()); };
    for (auto& s : slots) if (s.there && !s.lent && s.info.port >= 0 && keys_at((uint32_t)s.info.port) && !keys_share()) s.info.port = -1;
    for (int round = 0; round < 2; round++) for (auto& s : slots) if (s.there && !s.info.twin && s.info.port < 0 && !second_shadow(s)) {
        if (!round) { for (auto& r : remembered) if (!r.key.empty() && r.key == s.key && free(r.port) && (!r.port || !free(0) || playing >> r.port & 1)) { s.info.port = r.port; break; } continue; }
        for (int p = 0; p < (int)PLAYERS; p++) if (free(p)) { s.info.port = p; s.stood_in = !p && second_waits(); break; }
    }
    for (auto& s : slots) if (s.there && !s.lent && s.info.port >= 0) {
        bool known = false; for (auto& r : remembered) { if (r.key == s.key) { r.port = s.info.port; known = true; } } if (!known) { remembered[remembered_next] = { s.key, s.info.port }; remembered_next = (remembered_next + 1) % 16; }
        s.fresh = true; orphan[s.info.port] = false; lost[s.info.port] = false; farewell[s.info.port] = 0; tell_lost((uint32_t)s.info.port, false);
    }
    for (uint32_t p = 0; p < PORTS; p++) if (!stands_in(p)) if (!keys_at(p)) lost[p] = false;
    changes++;
}
static uint32_t owed; static double owed_since;                        // ports whose controller could not move because its player was in the game
void shares_again() {  // the keyboard was a player of its own and is not any more: the controllers move up to its place, without gaps. Whoever plays stays there, until that player has left
    owed = 0; owed_since = 0; const int k = config.keyboard_port; if (one || k < 0 || !config.keyboard_shares) return;
    for (int p = k + 1; p < (int)PORTS; p++) if (Slot* s = pad_at((uint32_t)p)) { if (playing >> p & 1) { owed |= 1u << p; continue; } for (int q = k; q < p; q++) if (!pad_at((uint32_t)q) && (q == k || !(playing >> q & 1))) { s->info.port = q; break; } }
}
bool twins(int c, int r) {  // the pretended one goes: the real one has its own pictures, light and motion
    if (slots[c].info.twin || slots[r].info.twin || slots[c].lent || slots[r].lent) return false; const int p = slots[c].info.port, q = slots[r].info.port; auto plays = [](int x) { return x >= 0 && playing >> x & 1; }; if (plays(p) && plays(q)) return false;      // two players: whatever their controllers do, nobody loses their place in the middle of the game
    Slot& s = slots[c]; s.info.twin = true; s.twin_of = r; s.info.port = -1; if (p >= 0 && (q < 0 || plays(p) || (!plays(q) && p < q))) slots[r].info.port = p; for (auto& x : shown_port) if (x == c) x = r; if (shown == c) shown = r; say("controls: \"%s\" is \"%s\" once more, shown by another program: it is left out", s.info.name.c_str(), slots[r].info.name.c_str()); give_ports(); return true;
}
void apart(int c) { Slot& s = slots[c]; if (!s.there || !s.info.twin) return; s.info.twin = false; s.twin_of = -1; memcpy(s.peak, s.value, sizeof s.peak); s.flick = false; }      // what it did as a copy was not for the game; what it holds now is
void players_are(uint32_t m) { Lock l; playing = m; if (m) for (uint32_t p = 0; p < PORTS; p++) if (!(m >> p & 1)) { orphan[p] = false; if (lost_now >> p & 1) tell_lost(p, false); }      // nobody waits for a player who has left the game
    static bool nobody; if (!(owed & ~m) || nobody != !m) { nobody = !m; owed_since = 0; } else if (!owed_since) owed_since = now(); else if (now() - owed_since > (m ? 2 : 10)) { shares_again(); give_ports(); } }      // two seconds: between two levels players are gone for a moment. Nobody is there at all: in the main menu, or a level is loading, which takes longer
static void takes_over(int d) {  // this controller is used. If nobody plays with it and a player waits for one, it is theirs
    const int mine = slots[d].info.port; if (!playing || slots[d].info.twin || (mine >= 0 && playing >> mine & 1)) return;
    for (int p = 0; p < (int)PORTS; p++) if (orphan[p] && playing >> p & 1 && !pad_at((uint32_t)p)) { slots[d].info.port = p; say("controls: \"%s\" goes on for player %d", slots[d].info.name.c_str(), p + 1); if (mine >= 0) shown_port[mine] = -2; shown_port[p] = d; give_ports(); return; }
}
// While the game sees one player only (input_second.h), a controller at a later place would be dead. So one that is used gets the first place if that is empty or was never used; in a level only if player 1's own went, for else the button may be player 2's. While player 2 has one, every other one can only be meant for player 1
bool comes_first(int k) {
    Slot& s = slots[k]; if (!one || s.lent || s.info.twin || s.info.port <= 0 || second_shadow(s)) return false; Slot* first = pad_at(0); const bool lost_one = !first && (second_there() ? !second_waits() : orphan[0]), menu_ = !second_there() && !second_looked_for() && (!first || !first->touched); if (!lost_one && !menu_) return false;
    if (first) first->info.port = s.info.port; s.info.port = 0; give_ports(); say("controls: \"%s\" is player 1's", s.info.name.c_str()); return true;
}
void leaves(int i) {  // matters only for the controller that was used last at its place, and only if its player can go on with the keys or nobody else plays
    for (int k = 0; k < SLOTS; k++) if (slots[k].there && slots[k].info.twin && slots[k].twin_of == i) apart(k);      // the real one goes: the other one may play again
    if (slots[i].lent) return second_leaves(); const Slot& s = slots[i]; int p = s.info.port; if (s.there && !p && !second_shadow(s)) second_first_gone(s); if (!s.there || p < 0 || shown_port[p] != i || s.used_at < 0) return; bool alone = keyboard_port() < 0; for (auto& o : slots) if (&o != &s && o.there && o.info.port >= 0) alone = false; if (playing) alone = playing == 1u << p; orphan[p] = true;      // known: only who plays counts, not what else is plugged in
    bool gone = stands_in((uint32_t)p); if (!keys_at((uint32_t)p) && !alone) { if (gone) { lost[p] = true; lost_set[p] = s.info.pictures; } return; } farewell[p] = 4; farewell_at[p] = now(); tell_lost((uint32_t)p, true); if (!gone && !keys_at((uint32_t)p)) return; lost[p] = true; lost_set[p] = s.info.pictures; say("controls: player %d has no controller any more; a key goes on with keyboard and mouse", p + 1);
}
uint32_t connected() { if (host.menu) keys_go(); Lock l; uint32_t m = 0; for (uint32_t p = 0; p < PORTS; p++) if ((keys_at(p) && !lost[p]) || (stands_in(p) && !lost[p]) || pad_at(p) || (farewell[p] && now() - farewell_at[p] < 0.5)) m |= 1u << p; return one ? m & 1 : m; }
std::vector<Device> devices() {
    Lock l; std::vector<Device> v; if (keyboard_port() >= 0) v.push_back({ 0, "Keyboard and mouse", KEYS, KEYBOARD, keyboard_port(), false, false, false, false, false, false, false, -1 });
    for (auto& s : slots) if (s.there) v.push_back(s.info); return v;
}

// ---- the pictures. A device counts as used when a button goes down, a trigger or stick is pushed far, or the mouse is really moved (the thread decides that); what is held or drifts does not count.
// The set on the screen stays until its own device has rested for a while, so two devices used at the same time never make it jump to and fro.
static constexpr double kRest = 0.7;
static double used_at(int d) { return d == -1 ? keys.used_at : d >= 0 && slots[d].there ? slots[d].used_at : -99; }
static int port_of(int d) { return d == -1 ? keys_port() : slots[d].info.port; }
static int wants[PORTS + 1] = { -2, -2, -2, -2, -2, -2, -2, -2 };     // for each place of shown_port and for shown: a device that was used while the one on the screen had not rested yet. It gets its turn as soon as that has, even if nobody presses anything more
static void late(double t) { for (uint32_t i = 0; i <= PORTS; i++) if (int& w = wants[i]; w != -2) { int& x = i < PORTS ? shown_port[i] : shown; if (used_at(w) < used_at(x) || (w >= 0 && !slots[w].there)) w = -2; else if (t - used_at(x) >= kRest) { x = w; w = -2; changes++; } } }
Teaching lesson; bool lesson_skips; static void clear_all() { for (auto& s : slots) memset(s.peak, 0, sizeof s.peak); memset(keys.taps, 0, sizeof keys.taps); keys.dx = keys.dy = 0; }
void teach(bool on) { { Lock l; if (!on && lesson.done) { lesson = {}; return; } lesson = {}; lesson.on = on; lesson_skips = false; clear_all(); } devices_wake(); } Teaching teaching() { Lock l; return lesson; }
Leader leader; void leads(int d, double t) {      // d: -1 = mouse or keys have been dealt with by who fed them
    if (d < 0) return; const bool was = leader.mouse_leads(); if (config.background || in_front()) leader.pad(t); if (was && !leader.mouse_leads() && host.leads) host.leads(false);
}
static bool mouse_way(bool real, bool was) { if (!was && leader.mouse_leads() && host.leads) host.leads(true); return real; }
bool mouse_leads() { Lock l; return leader.mouse_leads(); }
static void pointer_seen(int x, int y);
void pointer_at(int x, int y) { Lock l; pointer_seen(x, y); const bool was = leader.mouse_leads(); mouse_way(leader.at((float)x, (float)y, now()), was); } void pointer_clicked() { Lock l; const bool was = leader.mouse_leads(); leader.clicked(now()); mouse_way(true, was); }
void used(int d, double t) {
    (d == -1 ? keys.used_at : slots[d].used_at) = t; int p = port_of(d); if (d >= 0) takes_over(d), p = port_of(d); if (d == -1 && host.menu && p < 0 && lost[keys_lead]) { orphan[keys_lead] = false; lost[keys_lead] = false; farewell[keys_lead] = 0; tell_lost((uint32_t)keys_lead, false); changes++; } if (p < 0) return; orphan[p] = false; lost[p] = false; farewell[p] = 0; tell_lost((uint32_t)p, false);
    leads(d, t); auto take = [&](int& x) { int& w = wants[&x == &shown ? PORTS : (uint32_t)(&x - shown_port)]; if (x == d) { w = -2; return; } bool other = x == -1 ? keys_port() >= 0 && (&x == &shown || keys_port() == p) : x >= 0 && slots[x].there; if (other && t - used_at(x) < kRest) { w = d; return; } x = d; w = -2; changes++; };
    take(shown_port[p]); take(shown);
}
Pictures pictures_of(Kind k) { switch (k) { case DUALSHOCK_3: case DUALSHOCK_4: case DUALSENSE: return PLAYSTATION; case SWITCH_PRO: case JOYCON_PAIR: case JOYCON_LEFT: case JOYCON_RIGHT: return NINTENDO; case KEYS: return KEYBOARD; default: return XBOX; } }
static Pictures set_of(int d, int port) {
    if (config.pictures >= 0) return (Pictures)config.pictures;
    if (d >= 0 && slots[d].there && (port < 0 || slots[d].info.port == port)) return slots[d].info.pictures; if (d == -1 && keys_port() >= 0 && (port < 0 || keys_port() == port)) return KEYBOARD;   // still at that place
    for (auto& s : slots) if (s.there && !s.lent && (port < 0 || s.info.port == port)) return s.info.pictures;   // nothing used yet: the controller that is plugged in, else the keys
    if (port >= 0 && lost[port]) return lost_set[port]; return keys_port() >= 0 && (port < 0 || keys_port() == port) ? KEYBOARD : PLAYSTATION;
}
Pictures pictures(uint32_t p) { Lock l; return p < PORTS ? set_of(shown_port[p], (int)p) : PLAYSTATION; }
Pictures pictures() { int p = host.first_port ? host.first_port() : -1; Lock l; return p >= 0 && p < (int)PORTS && shown_port[p] != -2 ? set_of(shown_port[p], p) : set_of(shown, -1); }
uint32_t pictures_changed() {
    static uint32_t last_seen; static uint8_t last[PORTS * 2 + 1]; uint8_t is[PORTS * 2 + 1]{}; for (uint32_t p = 0; p < PLAYERS; p++) { is[p * 2] = (uint8_t)where_of(p); is[p * 2 + 1] = (uint8_t)scheme_of(p); } is[PORTS * 2] = (uint8_t)(host.first_port ? host.first_port() : 0);
    Lock l; late(now()); if (memcmp(is, last, sizeof is)) { memcpy(last, is, sizeof is); changes++; } if (config_version != last_seen) { last_seen = config_version; changes++; } return changes;
}
static double pointing_at = -10, clicks_at = -10; static std::atomic<bool> menus_point; static uint32_t left_clicks; void menus_point_everywhere(bool on) { menus_point = on; }      /* no lock: a game may say it while it is asked where its players are, and that is asked with the lock held, too */ void pointing(bool clicks) { Lock l; pointing_at = now(); if (clicks) clicks_at = pointing_at; } uint32_t clicks_seen() { Lock l; return left_clicks; }
bool uses_mouse() { if (paused_by_us) return false; uint32_t p; { Lock l; const int k = keyboard_port(); if (k < 0 || shown_port[k] != -1) return false; p = (uint32_t)k; } Where w = where_of(p); return w != IN_MENU && (w != IN_CAR || config.mouse_car); }

// ---- the game's schemes. What an action presses; two entries = both together
struct Presses { int8_t a, b; };
static Presses presses(Target t, Where w, Scheme s) {
    // the helicopter and the guns look at the controller themselves, for them the layout does not count (0x12B440, 0x12C3A8, 0x151228, 0x18FC28); what fires goes to both, since the weapons behind them do look at the layout
    const bool aims = w == IN_HELICOPTER || w == AT_GUN, both = aims && s == RACE; if (aims && t >= T_FIRE && t <= T_TARGET) s = CLASSIC; bool race = s == RACE, dual = s == DUAL_STICK, car = w == IN_CAR || w == AT_GUN || w == IN_SHOT; auto one = [](int a) { return Presses{ (int8_t)a, -1 }; };
    switch (t) {
    case T_FORWARD: return one(!car ? LY_MINUS : w == IN_SHOT ? RY_MINUS : race ? R2 : dual ? RY_MINUS : SQUARE);
    case T_BACK: return one(!car ? LY_PLUS : race && w != IN_SHOT ? L2 : w == AT_GUN ? LY_PLUS : RY_PLUS);   // at a gun the right stick aims
    case T_LEFT: return one(LX_MINUS); case T_RIGHT: return one(LX_PLUS);
    case T_TIGHT_TURN: return one(!car ? -1 : race ? L1 : dual ? L3 : CROSS);
    case T_TURBO: return one(!car ? L3 : dual && w != IN_SHOT ? R3 : -1);                                     // the others: a double tap, see below
    case T_JUMP: return Presses{ L1, R1 };
    case T_BRAKE: return one(!car ? -1 : race && w != AT_GUN ? R1 : CIRCLE);                  // and circle leaves it
    case T_FIRE: return both ? Presses{ R2, CROSS } : one(race ? CROSS : R2); case T_SIDEARM: return both ? Presses{ L2, SQUARE } : one(race ? SQUARE : L2);
    case T_PREVIOUS: return one(race ? TRIANGLE : L1); case T_NEXT: return one(race ? CIRCLE : R1);
    case T_SPECIAL: return one(race ? R3 : TRIANGLE); case T_TARGET: return one(race ? L3 : R3);
    case T_FREEZE: return one(UP); case T_SHIELD: return one(RIGHT); case T_REAR: return one(DOWN); case T_MINE: return one(LEFT);
    case T_LOOK_LEFT: return one(RX_MINUS); case T_LOOK_RIGHT: return one(RX_PLUS);
    case T_LOOK_UP: return one(car && dual ? SQUARE : RY_MINUS); case T_LOOK_DOWN: return one(w == IN_CAR || w == IN_SHOT ? (dual ? CROSS : -1) : RY_PLUS);   // classic and race: down drives backwards
    case T_RISE: return one(w == IN_HELICOPTER ? RY_MINUS : -1); case T_SINK: return one(w == IN_HELICOPTER ? RY_PLUS : -1);
    case T_CAMERA: return one(SELECT); case T_PAUSE: return one(START);
    case T_LIGHTS: return { (int8_t)(race ? R3 : TRIANGLE), L1 }; case T_DOORS: return { (int8_t)(race ? R3 : TRIANGLE), R1 };
    case T_DETONATE: return !car ? one(-1) : dual ? one(L3) : Presses{ L3, R3 }; case T_LEAN_BACK: return one(car ? LY_PLUS : -1); case T_LEAN_FORWARD: return one(car ? LY_MINUS : -1);   // the car's own use of the left stick: a wheelie, and the start of a flight
    case T_MENU_UP: return one(UP); case T_MENU_DOWN: return one(DOWN); case T_MENU_LEFT: return one(LEFT); case T_MENU_RIGHT: return one(RIGHT); case T_MENU_OK: return one(CROSS); case T_MENU_BACK: return one(CIRCLE);
    case T_MENU_X: return one(SQUARE); case T_MENU_Y: return one(TRIANGLE); case T_MENU_L: return one(L1); case T_MENU_R: return one(R1); case T_MENU_START: return one(START); case T_MENU_SELECT: return one(SELECT); case T_MENU_L2: return one(L2); case T_MENU_R2: return one(R2); case T_MENU_SCROLL_UP: return one(RY_MINUS); case T_MENU_SCROLL_DOWN: return one(RY_PLUS);
    default: return one(t < (int)INPUTS ? t : -1);
    }
}
static bool active(Target t, Where w) { return t < (int)INPUTS || (w == IN_MENU) == (t >= T_MENU_UP); }

// What goes on over several looks, for each port
struct Player {
    bool turbo_was, back_was; int turbo_step; float steer; double looked_at; float mouse_x, mouse_y; float menu_x, menu_y; double menu_at; int menu_way, menu_wait; int dash; bool dash_was; int wheel_gap;
};
static bool photo_was[PORTS], photo_asked; static struct { bool taps[CODES_KEYS]; int dx, dy, wheel, x, y; } spied;      // hands()
static Player players[PORTS]; static double aim_taken; static int keys_menu = -1, keys_were = -1;                            // the keys at the last look: in a menu, and at which place
struct Source { const Slot* pad; bool keyboard; };
static uint8_t key_value(int code, bool wheel_open) { if (code >= CODES_KEYS || keys.spent[code] || (code == VK_LBUTTON && now() - clicks_at < 0.25)) return 0; bool wheel = code == WHEEL_UP || code == WHEEL_DOWN; return keys.down[code] || (keys.taps[code] && (!wheel || wheel_open)) ? 255 : 0; }
static uint8_t pad_value(const Slot& s, int code) { int i = code - PAD_CODE; if (i < 0 || i >= PAD_CODES) return 0; return std::max(s.value[i], s.peak[i]); }
static uint8_t value(Target t, const Source& s, bool wheel_open, Where w) {
    uint8_t v = 0; if (s.keyboard && !(own && t < (int)INPUTS && w == IN_MENU)) for (int c : config.key[t]) v = std::max(v, key_value(c, wheel_open)); if (s.pad) for (int c : config.pad[t]) v = std::max(v, pad_value(*s.pad, c)); return v;
}

int stick_byte(float x) { float a = std::min(std::fabs(x), 1.f); if (a < 0.004f) return 128; float v = 127.5f * (1 + std::copysign(0.2890625f + a / 1.4065934f, x)); return std::clamp((int)std::lround(v), 0, 255); }   // the game: (|v / 127.5 - 1| - 0.289) * 1.4066
static std::atomic<float> look_begins{ 0.2890625f }, look_fastest{ 1 }; void own_look(float begins, float fastest) { look_begins = std::clamp(begins, 0.f, 1.f); look_fastest = std::clamp(fastest, look_begins.load(), 1.f); }
static uint8_t look_push(float x) { const float a = std::min(std::fabs(x), 1.f); return a < 0.004f ? 0 : (uint8_t)std::clamp(2 * (int)std::lround(127.5f * (1 + look_begins + a * (look_fastest - look_begins))) - 255, 0, 255); }      // the mouse on the right stick. Always odd: an even push would be rounded to the right and downwards, and the camera would turn faster that way
static float bent(int16_t v, float zone) { float a = std::fabs(v / 32767.f); return a <= zone ? 0 : std::copysign(std::min((a - zone) / (1 - zone), 1.f), (float)v); }
static uint8_t pad_stick(int16_t v) {
    if (config.direct_sticks) return (uint8_t)stick_byte(bent(v, std::max(config.dead_zone, 8) / 100.f)); if (config.dead_zone) v = (int16_t)(bent(v, config.dead_zone / 100.f) * 32767); return (uint8_t)((v + 32768) >> 8);
}
static void rest(Pad& o) { memset(&o, 0, sizeof o); memset(o.stick, 128, 4); o.motion[0] = o.motion[2] = o.motion[3] = 512; o.motion[1] = 399; }   // a controller that lies still: only gravity
static void clear_taps(Slot* s, bool keyboard) { if (s) memset(s->peak, 0, sizeof s->peak); if (keyboard) { memset(keys.taps, 0, sizeof keys.taps); keys.dx = keys.dy = 0; } }

struct Goes { uint8_t to[16]; bool any; };                            // where the buttons went (Host::keys_go). Asked before the lock is taken: it reads the game's memory
static Goes goes_of(uint32_t p, Where w) { Goes g{}; for (int i = 0; i < 16; i++) g.to[i] = (uint8_t)i; if (host.keys_go && own && w != IN_MENU) { host.keys_go(p, g.to); for (int i = 0; i < 16; i++) { if (g.to[i] >= 16) g.to[i] = (uint8_t)i; g.any |= g.to[i] != i; } } return g; }

void read(uint32_t port, Pad& o) {
    rest(o); if (port >= PORTS || (one && port)) return; Where w = where_of(port); Scheme scheme = scheme_of(port); bool front = in_front(); const Keys go = keys_go(); const bool here = go.port == (int)port; const Goes goes = goes_of(port, w); Lock l;
    Slot* pad = pad_at(port); bool keyboard = here && front; if (!front && !config.background && here) clear_taps(nullptr, true);
    if (paused_by_us || capturing || lesson.on) { clear_taps(pad, here); players[port] = Player{}; if (here) keys_menu = -1; return; }
    Player& me = players[port]; double t = now(), dt = std::clamp(t - me.looked_at, 0.001, 0.1); me.looked_at = t; Source src{ pad, keyboard };
    // Esc opens the pause menu and closes it: a key that is still held when a menu comes must not count there as well, nor one that closed it afterwards. What drives goes on after the menu
    if (int menu = w == IN_MENU; keyboard && (menu != keys_menu || (int)port != keys_were)) { if (keys_menu >= 0) { auto is = [&](Target x, int c) { return std::count(config.key[x].begin(), config.key[x].end(), c) > 0; }; for (int c = 1; c < CODES_KEYS; c++) keys.spent[c] = keys.down[c] && !keys.taps[c] && (menu || is(T_MENU_OK, c) || is(T_MENU_BACK, c) || is(T_MENU_START, c)); } keys_menu = menu; keys_were = (int)port; }
    bool open = me.wheel_gap == 0; me.wheel_gap = 0;                                          // a notch is on for one look and off for the next, so each one counts
    auto on = [&](Target x) { return active(x, w) ? value(x, go.all || x == T_PAUSE ? src : Source{ pad, false }, open, w) : (uint8_t)0; };
    if (const bool p = value(T_PHOTO, src, open, w) != 0; p != photo_was[port]) { photo_was[port] = p; photo_asked |= p; }
    uint8_t way[INPUTS]{}; auto press = [&](int i, uint8_t v) { if (i >= 0) way[i] = std::max(way[i], v); };
    const bool drives = own_drives && w == IN_CAR; const Target left = drives ? (Target)LX_MINUS : T_LEFT, right = drives ? (Target)LX_PLUS : T_RIGHT;      // the keys that turn a wheel
    const uint8_t* const at = w < WHERES ? own_at[w] : nullptr;
    for (int x = 0; x < TARGETS; x++) { auto tx = (Target)x; if (tx == left || tx == right || tx == T_LEFT || tx == T_RIGHT || tx == T_TURBO || tx == T_DASH) continue;
        if (goes.any && x < 16) { const int job = at ? at[x] : x; if (job < (int)INPUTS && (go.all || tx == T_PAUSE)) press(job < 16 ? goes.to[job] : job, value(tx, Source{ nullptr, keyboard }, open, w)); press(x, value(tx, Source{ pad, false }, open, w)); continue; }      // the player has moved the buttons
        if (at && x < INPUTS) { if (at[x] < INPUTS && go.all) press(at[x], value(tx, Source{ nullptr, keyboard }, open, w)); press(x, value(tx, Source{ pad, false }, open, w)); continue; }      // own_keys_at
        if (uint8_t v = on(tx)) { Presses p = presses(tx, w, scheme); press(p.a, v); press(p.b, v); } }
    if (keyboard && w != IN_MENU) for (int c : config.key[T_MENU_OK]) if (key_value(c, false)) { bool other = false; for (int x = 0; x < T_MENU_UP; x++) if (active((Target)x, w)) for (int k : config.key[x]) other |= k == c; if (!other) press(CROSS, 255); }   // Enter says yes to screens within a match, unless it has a job there

    if (farewell[port]) { if (w == IN_MENU) farewell[port] = 0; else { if (!host.lost) press(START, 255); farewell[port]--; } }

    // steering with keys: the wheel needs a moment to the stop, so a short tap is a small correction
    { uint8_t a = on(left), b = on(right); float want = ((float)b - a) / 255; bool ramp = w != IN_HELICOPTER && w != IN_MENU && config.steer_ramp > 0; float step = ramp ? (float)(dt * 1000 / config.steer_ramp) : 2;
      if (want == 0 || want * me.steer < 0) me.steer = 0; if (want != 0) me.steer = std::clamp(me.steer + std::copysign(step, want), -std::fabs(want), std::fabs(want)); if (me.steer != 0) { int v = stick_byte(me.steer); way[me.steer < 0 ? LX_MINUS : LX_PLUS] = (uint8_t)std::min(255, std::abs(v * 2 - 255)); } }

    // turbo. Dual stick: R3 with the stick; classic backwards the same. Else the pedal pressed twice and held: released, pressed, released, two looks each, then held
    { bool turbo = on(T_TURBO) > 0, back = on(T_BACK) > 0 && !on(T_FORWARD); if (w != IN_CAR && w != AT_GUN) { if (turbo && w == IN_HELICOPTER) press(L3, 255); me.turbo_step = 0; }
      else if (scheme == DUAL_STICK || (scheme == CLASSIC && (turbo ? back : me.back_was))) { if (turbo) { press(R3, 255); if (!back) press(RY_MINUS, 255); } me.turbo_step = 0; me.back_was = turbo && back; }
      else { int pedal = scheme == CLASSIC ? SQUARE : back ? L2 : R2; if (turbo) { if (!me.turbo_was || back != me.back_was) me.turbo_step = 1; if (me.turbo_step <= 6) { way[pedal] = me.turbo_step == 3 || me.turbo_step == 4 ? 255 : 0; me.turbo_step++; } else way[pedal] = 255; }
          else if (me.turbo_was) me.turbo_step = -2; if (!turbo && me.turbo_step < 0) { way[scheme == CLASSIC ? SQUARE : me.back_was ? L2 : R2] = 0; me.turbo_step++; } if (turbo) me.back_was = back; }
      me.turbo_was = turbo; }

    // the mouse. Aiming: its speed is the push of the right stick, what is more than a full push is kept for the next looks. Car: a push that springs back. Menu: a swipe is one step
    if (static bool aimed; keyboard) { if (w != IN_AIM && aimed) keys.dx = keys.dy = 0; aimed = w == IN_AIM; }      // what the hand did last while it aimed does not push the menu behind it
    if (keyboard && go.all && (keys.dx || keys.dy || me.mouse_x || me.mouse_y || me.menu_way)) {
        float k = config.mouse_speed / 100.f, dx = keys.dx * k, dy = keys.dy * k * (config.invert_y ? -1 : 1); int ax = -1; float x = 0, y = 0;
        if (w == IN_HELICOPTER || w == AT_GUN || (w == IN_CAR && config.mouse_car == 3)) {
            const float full = 1500 * (float)dt; me.mouse_x += dx / full; me.mouse_y += dy / full; x = std::clamp(me.mouse_x, -1.f, 1.f); y = std::clamp(me.mouse_y, -1.f, 1.f);   // 1500 counts a second = a full push
            me.mouse_x = std::clamp(me.mouse_x - x, -3.f, 3.f); me.mouse_y = std::clamp(me.mouse_y - y, -3.f, 3.f); ax = 0; if (w == IN_CAR) y = 0;
        } else if (w == IN_SHOT || (w == IN_CAR && config.mouse_car)) { const bool wheel = w == IN_SHOT || config.mouse_car == 2;
            bool still = !keys.dx && !keys.dy; me.mouse_x = std::clamp(me.mouse_x + dx / 400, -1.f, 1.f); if (still) { me.mouse_x -= std::copysign(std::min(std::fabs(me.mouse_x), (float)dt * (wheel ? 4 : 2)), me.mouse_x); } x = std::fabs(me.mouse_x) < 0.08f ? 0 : me.mouse_x; ax = wheel ? 2 : 0; me.mouse_y = 0;
        } else if (w == IN_MENU && config.mouse_menu && !menus_point && t - pointing_at > 0.25) {
            me.mouse_x = me.mouse_y = 0; const float stays = (float)std::exp((me.menu_at - t) / 0.2); me.menu_at = t; me.menu_x = me.menu_x * stays + dx; me.menu_y = me.menu_y * stays + dy; const float step = 90;      /* a swipe is one move: what trembles or creeps never adds up to a step */ if (me.menu_wait) me.menu_wait--;
            if (!me.menu_wait) { me.menu_way = 0; const float mx = std::fabs(me.menu_x), my = std::fabs(me.menu_y); if (std::max(mx, my) >= step) { me.menu_way = my >= mx ? (me.menu_y < 0 ? UP : DOWN) : (me.menu_x < 0 ? LEFT : RIGHT); me.menu_x = me.menu_y = 0; me.menu_wait = 4; } } if (me.menu_wait > 2) press(me.menu_way, 255);
        } else me.mouse_x = me.mouse_y = 0;
        auto lean = [&](int minus, float v) { if (v == 0) return; int b = std::abs(stick_byte(v) * 2 - 255); uint8_t& c = way[v < 0 ? minus : minus + 1]; c = std::max(c, (uint8_t)std::min(b, 255)); };
        auto look = [&](int minus, float v) { uint8_t& c = way[v < 0 ? minus : minus + 1]; c = std::max(c, look_push(v)); };
        if (ax == 0) { look(RX_MINUS, x); look(RY_MINUS, y); } else if (ax == 2) lean(LX_MINUS, x);
    }
    if (open && keyboard && (keys.taps[WHEEL_UP] || keys.taps[WHEEL_DOWN])) { for (int c : { (int)WHEEL_UP, (int)WHEEL_DOWN }) if (keys.taps[c]) keys.taps[c]--; me.wheel_gap = 1; }

    // the dash: the game waits for a flick of the controller, which is a sudden fall of z below the middle. A real flick forward is noticed by the thread, everything else sends the same fall
    { bool dash = on(T_DASH) > 0; if ((dash && !me.dash_was) || (pad && pad->flick && config.motion)) me.dash = 6; me.dash_was = dash; if (pad) pad->flick = false; }

    for (int i = 0; i < 16; i++) o.press[i] = config.pressure ? way[i] : way[i] ? 255 : 0;
    if (pad) { static const int kFrom[4] = { 2, 3, 0, 1 }; for (int i = 0; i < 4; i++) o.stick[i] = pad_stick(pad->axis[kFrom[config.swap_sticks ? i ^ 2 : i]]); }
    static const uint8_t kWay[4] = { RX_MINUS, RY_MINUS, LX_MINUS, LY_MINUS };                // both ways at once is the middle
    for (int i = 0; i < 4; i++) { int a = way[kWay[i]], b = way[kWay[i] + 1]; if (a || b) o.stick[i] = (uint8_t)std::clamp((255 + b - a + 1) / 2, 0, 255); }
    // All four as a DualShock 3 gives them on the console: 113 steps for the weight of the earth, 123 for a quarter turn in a second, each the other way round than SDL has it (CONTROLLERS.md says where that is known from). A DualShock 3 itself does not tell SDL how fast it turns
    const bool dashes = used_here(T_DASH);                            // the game with the dash has its made-up fall on z and only that: a real one beside it would be a second dash
    if (pad && pad->motion_seen && config.motion) { auto steps = [](float v) { return (uint16_t)std::clamp((int)std::lround(512 - v), 0, 1023); }; for (int i = 0; i < 3; i++) if (i < 2 || !dashes) o.motion[i] = steps(pad->accel[i] * (113 / 9.80665f)); o.motion[3] = steps(pad->gyro[1] * (123 / 1.5707963f)); }
    if (me.dash && !dashes) me.dash = 0;
    if (me.dash) { static const uint16_t kFall[7] = { 0, 512, 480, 420, 340, 260, 260 }; o.motion[2] = kFall[me.dash--]; }
    if (pad) memset(pad->peak, 0, sizeof pad->peak);
    if (keyboard) { for (int c = 0; c < CODES_KEYS; c++) if (c != WHEEL_UP && c != WHEEL_DOWN) keys.taps[c] = 0; if (w != IN_AIM) keys.dx = keys.dy = 0; }      // take_mouse has them there, as late as possible
}
bool take_mouse(uint32_t port, float& right, float& down) {
    right = down = 0; if (where_of(port) != IN_AIM) return false; bool front = in_front(); const Keys go = keys_go(); Lock l; double t = now(); bool late = t - aim_taken > 0.1; aim_taken = t; if (go.port != (int)port || !go.all || !front || late || paused_by_us || capturing) { keys.dx = keys.dy = 0; return false; }
    float k = config.mouse_speed / 100.f; right = keys.dx * k; down = keys.dy * k * (config.invert_y ? -1 : 1); keys.dx = keys.dy = 0; return right || down;
}
static void pointer_seen(int x, int y) { spied.x = x; spied.y = y; }
bool asked_photo() { Lock l; const bool x = photo_asked; photo_asked = false; return x; }
void hands(Hands& o) {
    o = {}; look(o.pad, false); const bool front = in_front(); Lock l; for (auto& s : slots) if (s.there && !s.info.twin && !s.lent && (front || config.background)) { for (int i = 0; i < 16; i++) for (int c : config.pad[i]) if (const int k = c - PAD_CODE; k >= 0 && k < PAD_CODES) o.pad.press[i] = std::max({ o.pad.press[i], s.value[k], s.seen[k] }); for (int i = 0; i < 4; i++) if (const float v = bent(s.axis[config.swap_sticks ? i ^ 2 : i], 0.15f); std::fabs(v) > std::fabs(o.stick[i])) o.stick[i] = v; }
    if (front) { memcpy(o.key, keys.down, sizeof o.key); memcpy(o.taps, spied.taps, sizeof o.taps); o.dx = spied.dx; o.dy = spied.dy; o.wheel = spied.wheel; } for (auto& s : slots) memset(s.seen, 0, sizeof s.seen); o.x = spied.x; o.y = spied.y; memset(spied.taps, 0, sizeof spied.taps); spied.dx = spied.dy = spied.wheel = 0;
}
void forget() { Lock l; for (auto& s : slots) { clear_taps(&s, false); s.flick = false; } clear_taps(nullptr, true); }
bool anything_down() { Lock l; for (bool d : keys.down) if (d) return true; for (auto& s : slots) if (s.there && !s.lent) for (uint8_t v : s.value) if (v) return true; return false; }
void look(Pad& o, bool with_keys) {
    rest(o); bool front = in_front(); Lock l; if (capturing || lesson.on) return; float x[4]{};
    for (auto& s : slots) if (s.there && !s.info.twin && !s.lent && (front || config.background)) { for (int i = 0; i < 16; i++) for (int c : config.pad[i]) if (c >= PAD_CODE && c < PAD_CODE + PAD_CODES) o.press[i] = std::max(o.press[i], s.value[c - PAD_CODE]);   // only what is down now: this look does not use up the presses kept for the game
         for (int i = 0; i < 4; i++) { static const int kFrom[4] = { 2, 3, 0, 1 }; float v = bent(s.axis[kFrom[i]], 0.2f); if (std::fabs(v) > std::fabs(x[i])) x[i] = v; } }
    if (front && with_keys) for (int t = T_MENU_UP; t <= T_MENU_SELECT; t++) for (int c : config.key[t]) if (c < CODES_KEYS && keys.down[c]) o.press[presses((Target)t, IN_MENU, CLASSIC).a] = 255;
    for (int i = 0; i < 4; i++) o.stick[i] = (uint8_t)std::clamp((int)std::lround(127.5f + x[i] * 127.5f), 0, 255);
}
static struct Motors { uint8_t small = 0, large = 0, by = 0; double large_till = 0, small_till = 0; bool shaking = false; } motors_of[PORTS];      // what the game wants, and a shake on top of it
static bool motors_give(uint32_t port) {                              // with the lock held. true: the controller has to hear of it
    Motors& w = motors_of[port]; const double t = now(); const bool a = t < w.large_till, b = t < w.small_till; w.shaking = a || b; const uint8_t large = std::max(w.large, a ? w.by : (uint8_t)0), small = w.small || b; if (port == 0) line_motors = small << 8 | large;
    Slot* s = pad_at(port); if (s) s->shaken = w.shaking; if (!s || (s->small == small && s->large == large)) return false; s->small = small; s->large = large; return s->fresh = true;
}
void rumble(uint32_t port, uint8_t small, uint8_t large) { if (port >= PORTS) return; { Lock l; motors_of[port].small = small ? 1 : 0; motors_of[port].large = large; if (!motors_give(port)) return; } devices_wake(); }
void shake(uint32_t port, uint8_t large, uint32_t large_ms, uint32_t small_ms) {
    if (port >= PORTS) return; { Lock l; Motors& w = motors_of[port]; const double t = now(); if (large && (t >= w.large_till || large >= w.by)) w.by = large, w.large_till = t + large_ms / 1000.0; w.small_till = std::max(w.small_till, t + small_ms / 1000.0); if (!motors_give(port)) return; } devices_wake();
}
void shakes_end() { Lock l; for (uint32_t p = 0; p < PORTS; p++) if (motors_of[p].shaking) motors_give(p); 
    for (auto& s : slots) if (s.shaken) { const int p = s.info.port; if (!s.there || s.lent) { s.shaken = false; continue; } if (p >= 0 && motors_of[p].shaking) continue; s.shaken = false; s.small = p < 0 ? 0 : motors_of[p].small; s.large = p < 0 ? 0 : motors_of[p].large; s.fresh = true; }      // one that lost its place in the middle of a shake, or has another one now, would go on with it
}
void light(uint32_t port, uint32_t rgb) { Lock l; if (Slot* s = pad_at(port)) if (s->rgb != rgb) { s->rgb = rgb; s->fresh = true; } }
bool works_behind() { Lock l; return config.background; }
void pause(bool on) { Lock l; paused_by_us = on; }
void capture(bool on) { Lock l; capturing = on; captured_code = 0; }
int captured() { Lock l; int c = captured_code; if (c) { captured_code = 0; capturing = false; for (auto& s : slots) clear_taps(&s, false); clear_taps(nullptr, true); } return c; }

// ---- names on the screen
const char* label(Pictures set, Input i) {
    static const char* const k[3][INPUTS] = {
        { "Select", "L3", "R3", "Start", "Up", "Right", "Down", "Left", "L2", "R2", "L1", "R1", "Triangle", "Circle", "Cross", "Square", "Left stick left", "Left stick right", "Left stick up", "Left stick down", "Right stick left", "Right stick right", "Right stick up", "Right stick down" },
        { "View", "LS", "RS", "Menu", "Up", "Right", "Down", "Left", "LT", "RT", "LB", "RB", "Y", "B", "A", "X", "Left stick left", "Left stick right", "Left stick up", "Left stick down", "Right stick left", "Right stick right", "Right stick up", "Right stick down" },
        { "Minus", "Left stick press", "Right stick press", "Plus", "Up", "Right", "Down", "Left", "ZL", "ZR", "L", "R", "X", "A", "B", "Y", "Left stick left", "Left stick right", "Left stick up", "Left stick down", "Right stick left", "Right stick right", "Right stick up", "Right stick down" } };
    if (i >= INPUTS || set >= KEYBOARD) return ""; if (set == NINTENDO && config.nintendo_labels) i = i == CROSS ? CIRCLE : i == CIRCLE ? CROSS : i == SQUARE ? TRIANGLE : i == TRIANGLE ? SQUARE : i; return k[set][i];
}
Input stands_on(Input i) {
    static const Input k[15] = { CROSS, CIRCLE, SQUARE, TRIANGLE, SELECT, INPUTS, START, L3, R3, L1, R1, UP, DOWN, LEFT, RIGHT }; if (i >= 16) return i; Lock l; if (config.pad[i].empty()) return i; const int c = config.swap_shoulders ? shoulder_other(config.pad[i][0]) : config.pad[i][0]; return c == PAD_L2 ? L2 : c == PAD_R2 ? R2 : c >= PAD_CODE && c < PAD_CODE + 15 && k[c - PAD_CODE] != INPUTS ? k[c - PAD_CODE] : INPUTS;
}
int pad_code(Input i) { if (i >= 16) return 0; Lock l; return config.pad[i].empty() ? 0 : config.swap_shoulders ? shoulder_other(config.pad[i][0]) : config.pad[i][0]; }
int prompt_key(Input i, uint32_t port) {
    const Where w = where_of(port); if (const Goes g = goes_of(port, w); g.any && i < 16) for (int t = 0; t < 16; t++) if (g.to[t] == i) return prompt_key((Input)t, w, scheme_of(port));
    return prompt_key(i, w, scheme_of(port)); }
int prompt_key(Input i, Where w, Scheme s) {
    Lock l; auto first = [&](int t) { return config.key[t].empty() ? 0 : config.key[t][0]; };
    for (int t = INPUTS; t < TARGETS; t++) if (active((Target)t, w)) { Presses p = presses((Target)t, w, s); if ((p.a == (int)i && p.b < 0) || ((t == T_FIRE || t == T_SIDEARM) && (p.a == (int)i || p.b == (int)i))) if (int c = first(t)) return c; }
    if (const uint8_t* at = w < WHERES ? own_at[w] : nullptr; at && !(own_drives && w == IN_CAR && (i == LX_MINUS || i == LX_PLUS))) { for (int t = 0; t < INPUTS; t++) if (at[t] == i) if (int c = first(t)) return c; return 0; } return first(i);
}
int prompt_key(Target t) { Lock l; return t >= TARGETS || config.key[t].empty() ? 0 : config.key[t][0]; }
std::string prompt(Input i, uint32_t port) { Pictures p = pictures(port); return p == KEYBOARD ? key_name(prompt_key(i, port)) : label(p, i); }

// ---- start and end, and what is fed in from outside
bool start() { { Lock l; if (running) return sdl_there; running = true; config_init(); if (remote()) config.keyboard_port = -1; shown = -2; for (auto& x : shown_port) x = -2; for (auto& x : lost) x = false; for (auto& x : orphan) x = false; playing = 0; for (auto& x : farewell) x = 0; for (auto& x : wants) x = -2; leader = Leader{}; lesson = {}; lost_now = 0; for (auto& p : players) p = Player{}; keys_menu = keys_were = -1; keys_now = { -1, false }; keys_lead = 0; } bool ok = devices_start(); Lock l; return sdl_there = ok; }
void stop() { { Lock l; if (!running) return; running = false; } devices_stop(); Lock l; for (auto& s : slots) s = Slot{}; for (auto& w : motors_of) w = {}; keys = KeyState{}; for (auto& r : remembered) r = {}; }
// A match is being played (no menu, no pause): the mouse looks, steers or does nothing there, so its pointer has no business on the picture, whoever plays
bool match_runs() { return !paused_by_us && where_of(host.first_port ? (uint32_t)std::max(host.first_port(), 0) : 0) != IN_MENU; }
static bool in_play() { const int p = keyboard_port(); return p >= 0 && (!host.menu || keys_now.all) && where_of((uint32_t)p) != IN_MENU; }
static void key_event(int code, bool down, double t) {  // with the lock held
    if (code <= 0 || code >= CODES_KEYS) return; if (lesson.on) { if (down && !keys.down[code]) { if (code == VK_ESCAPE) { lesson.on = false; lesson.done = true; lesson.answers = 0; } else if (code == VK_RIGHT) lesson_skips = true; } keys.down[code] = keys.spent[code] = down; return; } if (down && !keys.down[code]) { if (code == VK_LBUTTON && !capturing) left_clicks++; if (capturing) { if (!captured_code) captured_code = code; keys.down[code] = keys.spent[code] = true; return; } keys.taps[code] = spied.taps[code] = true; used(-1, t); if (code >= VK_BACK && code != NUMPAD_ENTER && leader.mouse_leads() && in_play()) { leader.drives(t); if (host.leads) host.leads(false); } } keys.down[code] = down; if (!down) keys.spent[code] = false;
}
void feed_key(int code, bool down) { Lock l; if (down && (code == VK_RETURN || code == NUMPAD_ENTER) && (keys.down[VK_LMENU] || keys.down[VK_RMENU])) { if (!keys.down[code]) keys.down[code] = keys.spent[code] = true; return; } key_event(code, down, now()); }      // Alt+Enter switches the whole screen (surfaces.cpp) and is no Enter: it would confirm what a menu has chosen, also with the repeats of an Enter that is held longer than Alt
void feed_wheel(int n) { Lock l; int c = n > 0 ? WHEEL_UP : WHEEL_DOWN; if (!n) return; spied.wheel += n; if (capturing) { if (!captured_code) captured_code = c; return; } keys.taps[c] = (uint8_t)std::min(keys.taps[c] + std::abs(n), 4); used(-1, now()); }
void feed_mouse(int dx, int dy) {  // a table that shakes is not a player: see input_leader.h
    Lock l; if (capturing) return; const double t = now(); keys.dx += dx; keys.dy += dy; spied.dx += dx; spied.dy += dy; keys.moved_at = t; const bool was = leader.mouse_leads(); if (mouse_way(leader.moved((float)dx, (float)dy, t), was)) used(-1, t);
}
void release_keys() { Lock l; memset(keys.down, 0, sizeof keys.down); memset(keys.spent, 0, sizeof keys.spent); }
}
