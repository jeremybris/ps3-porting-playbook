// The lent controller of split-screen: input_second.h says how it works
#include "input_inner.h"
#include "input_second.h"
namespace tmx::input {
static constexpr uint32_t MAGIC = 0x32504D54;
bool remote() { static const bool is = GetEnvironmentVariableA("TMX_SECOND", nullptr, 0) != 0; return is; }
const char* second_name() { static const std::string n = [] { char b[96]{}; if (remote()) GetEnvironmentVariableA("TMX_SECOND", b, sizeof b); else snprintf(b, sizeof b, "Local\\tmx_second_%lu_%llu", GetCurrentProcessId(), (unsigned long long)GetTickCount64()); return std::string(b); }(); return n.c_str(); }
SecondShared* second_shared() {
#ifdef _WIN32
    static SecondShared* const at = []() -> SecondShared* {
        HANDLE h = remote() ? OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, second_name()) : CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(SecondShared), second_name()); if (!h) return nullptr;
        auto* s = (SecondShared*)MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SecondShared)); if (!s) return nullptr; if (!remote()) { s->bytes = sizeof(SecondShared); s->magic = MAGIC; } return s->magic == MAGIC && s->bytes == sizeof(SecondShared) ? s : nullptr; }(); return at;
#else
    return nullptr;                                                    // not on Linux yet
#endif
}

// ---- the first copy
bool one; static bool wanted, any, joined, plugged, asked; static uint32_t joins; static std::string key, first_key; static bool of_first; static double both_since = -1, beat_at; static uint32_t beat_was; static uint8_t was[SECOND_BUTTONS]; static SecondPad out;
constexpr double TOGETHER = 0.08;                                      // a program that shows a controller a second time (DS4Windows) lets both press START at once: that is one player
bool second_there() { return joined; } bool second_waits() { return joined && !plugged; } bool second_looked_for() { return wanted; }
// Player 1's controller is gone and the keyboard goes on: then START may lend player 2 the one at the first place again
void second_first_gone(const Slot& s) { if (joined && keyboard_port() == 0) of_first = true, first_key = s.key; }
// Two controllers of which one is an Xbox 360 one are perhaps one controller that another program shows a second time (input_doubles.h finds out after some buttons). A button that only one of them presses proves the contrary
static bool perhaps_one(const Slot& a, const Slot& b) { return (a.info.kind == XBOX_360) != (b.info.kind == XBOX_360) && !(a.apart >> (&b - slots) & 1); }
static Slot* lent_one() { for (auto& s : slots) if (s.there && s.lent) return &s; return nullptr; }
bool second_shadow(const Slot& s) { const Slot* l = lent_one(); return l && l != &s && perhaps_one(s, *l); }      // player 2's controller once more: it must not play for player 1
static void tell_apart(int k, double t) {
    Slot& s = slots[k]; bool news = false; if (s.act_open && t - s.act_at >= TOGETHER) { s.act_open = false;
        for (int i = 0; i < SLOTS; i++) if (Slot& o = slots[i]; i != k && o.there && perhaps_one(s, o) && s.act_at > std::max(s.came, o.came) + 0.25 && std::fabs(o.act_at - s.act_at) >= TOGETHER && std::fabs(o.act_before - s.act_at) >= TOGETHER) s.apart |= 1u << i, o.apart |= 1u << k, news = true; }
    if (news && joined) give_ports(); if (const Slot* l = lent_one(); l && of_first) for (auto& o : slots) if (&o != l && o.there && !o.info.twin && o.info.port == 0 && !perhaps_one(o, *l)) of_first = false;      // player 1 has a controller of their own now
}
static void put() { SecondShared* s = second_shared(); if (!s) return; s->turn++; std::atomic_thread_fence(std::memory_order_seq_cst); s->pad = out; std::atomic_thread_fence(std::memory_order_seq_cst); s->turn++; }
static void lend(int k, bool again) {                                 // with the lock held
    Slot& s = slots[k]; for (auto& o : slots) if (&o != &s && o.there && o.info.port == 1) o.info.port = -1; if (s.info.port == 0) memset(s.peak, 0, sizeof s.peak); if (const bool first = s.info.port == 0; !again || first) of_first = first; s.lent = true; s.info.port = 1; for (auto& o : slots) { if (&o != &s && o.there && o.stood_in && o.info.port == 0 && second_shadow(o)) o.info.port = -1, memset(o.peak, 0, sizeof o.peak); o.stood_in = false; } s.small = s.large = 0; s.fresh = true; key = s.key; if (!again) first_key.clear(); plugged = true; any = false; both_since = -1; asked = false; if (!again) joined = true, joins++;
    const uint32_t flicks = out.flicks; out = {}; out.flicks = flicks; out.there = 1; out.kind = s.info.kind; out.pictures = s.info.pictures; out.rumble = s.info.rumble; snprintf(out.name, sizeof out.name, "%s", s.info.name.c_str()); memset(was, 0, sizeof was); give_ports(); say("controls: \"%s\" is player 2's now", s.info.name.c_str());
}
void second_look(int k, bool start, double t) {                        // each look at a controller that is not lent, with the lock held
    tell_apart(k, t); Slot& s = slots[k]; const bool edge = start && !s.start_was; s.start_was = start; if (edge) s.start_at = t; if (s.lent || s.info.twin || plugged || !(wanted || joined)) return;
    if (s.info.port == 0) {                                            // player 1's own: only if there is no other one, and player 1 goes on with the keyboard
        if (!edge || keyboard_port() != 0 || !(joined ? of_first : any)) return; if (!joined) for (auto& o : slots) if (&o != &s && o.there && !o.info.twin && !perhaps_one(o, s)) return; lend(k, joined); return; }
    if (t - s.start_at < TOGETHER || t - s.start_at > 0.5) return; int real = k; for (int i = 0; i < SLOTS; i++) if (Slot& o = slots[i]; &o != &s && o.there && !o.info.twin && !o.lent && std::fabs(o.start_at - s.start_at) < TOGETHER) { if (!o.info.port) real = -1; else if (real >= 0 && s.info.kind == XBOX_360) real = i; }
    s.start_at = -9; if (real >= 0) lend(real, joined);
}
void second_arrives(int k) { for (auto& s : slots) s.apart &= ~(1u << k); slots[k].came = now(); if (slots[k].lent) lend(k, true); else if (joined && !plugged && slots[k].key == key) lend(k, true); else if (joined && !plugged && of_first && !first_key.empty() && slots[k].key == first_key) of_first = false; }      // player 2's controller is back; or is seen in another way now (XInput, then SDL); or player 1's own, and START on it is not for player 2
void second_leaves() { plugged = false; out.there = 0; memset(out.value, 0, sizeof out.value); memset(out.axis, 0, sizeof out.axis); put(); say("controls: player 2 has no controller any more; it goes on with the same one, or with START on another one"); }
void second_gives(int k, const uint8_t* v, bool flick, bool both, double t) {      // what the lent one does now, with the lock held
    const Slot& s = slots[k]; for (int i = 0; i < SECOND_BUTTONS; i++) { if (v[i] && !was[i]) out.presses[i]++, out.top[i] = 0; out.top[i] = std::max(out.top[i], v[i]); was[i] = out.value[i] = v[i]; } memcpy(out.axis, s.axis, sizeof out.axis); memcpy(out.accel, s.accel, sizeof out.accel); memcpy(out.gyro, s.gyro, sizeof out.gyro); out.motion = s.motion_seen; out.flicks += flick; put();
    if (!both) both_since = -1; else if (both_since < 0) both_since = t; else if (t - both_since > 1.5) asked = true;
}
void second_motors(int k, double t) {                                 // the thread of the devices, before it gives a controller its motors. A second copy that hangs or is gone shakes nobody
    SecondShared* m = second_shared(); if (!m) return; const uint32_t b = m->beat; if (b != beat_was) beat_was = b, beat_at = t; const uint32_t x = t - beat_at > 1 || !m->front ? 0 : m->motors.load(); Lock l; Slot& s = slots[k]; if (!s.lent) return; const uint8_t small = x >> 8 & 1, large = (uint8_t)x; static uint32_t strength; if (const uint32_t n = m->strength; s.small != small || s.large != large || strength != n) s.small = small, s.large = large, strength = n, s.fresh = true;
}
int second_strength() { SecondShared* m = second_shared(); return m ? (int)std::min(m->strength.load(), 100u) : 0; }
void one_player(bool on) { Lock l; if (one == on) return; one = on; give_ports(); }
void second_wanted(bool on, bool all) { Lock l; if (!on) wanted = any = false; else { if (!wanted) for (auto& s : slots) s.start_at = -9; wanted = true; any = all; } }
SecondState second_state() { Lock l; return { joined, plugged, asked, joins }; }
void second_end() { Lock l; if (!joined) return; joined = plugged = asked = any = false; first_key.clear(); for (auto& s : slots) { s.start_at = -9; if (s.lent) { s.lent = false; for (int i = 0; i < PAD_CODES; i++) if (s.value[i]) s.held[i] = s.held[shoulder_other(PAD_CODE + i) - PAD_CODE] = true; memset(s.value, 0, sizeof s.value); s.info.port = -1; s.small = s.large = 0; s.fresh = true; memset(s.peak, 0, sizeof s.peak); } } out = {}; put(); give_ports(); devices_wake(); }

// ---- the second copy: slot 0 is the lent controller
void remote_step(double t) {
    SecondShared* m = second_shared(); if (!m) return; m->beat++; SecondPad p; bool whole = false; for (int i = 0; i < 20 && !whole; i++) { const uint32_t a = m->turn; std::atomic_thread_fence(std::memory_order_seq_cst); p = m->pad; std::atomic_thread_fence(std::memory_order_seq_cst); whole = !(a & 1) && m->turn == a; } if (!whole) return;
    static uint32_t counted[SECOND_BUTTONS], flicks; static bool held[SECOND_BUTTONS]; Lock l; Slot& s = slots[0]; if (!p.there) { m->motors = 0; if (s.there) { leaves(0); slots[0] = Slot{}; give_ports(); say("controls: the lent controller is gone"); } return; }
    if (!s.there) {                                                    // what is held down already is not for the game: the START that let the player in
        Slot n; n.there = true; n.key = "player 2"; p.name[63] = 0; n.info.id = 1; n.info.name = p.name; n.info.kind = p.kind < KINDS ? (Kind)p.kind : OTHER_PAD; n.info.pictures = p.pictures < PICTURE_SETS ? (Pictures)p.pictures : PLAYSTATION; n.info.port = -1; n.info.rumble = p.rumble; n.info.motion = p.motion; n.info.battery = -1; slots[0] = n; for (int i = 0; i < SECOND_BUTTONS; i++) counted[i] = p.presses[i], held[i] = p.value[i] != 0; flicks = p.flicks; give_ports(); say("controls: \"%s\" was lent by the first copy", s.info.name.c_str()); }
    uint8_t v[PAD_CODES]{}, top[PAD_CODES]{}; for (int i = 0; i < SECOND_BUTTONS; i++) { if (held[i] && (!p.value[i] || p.presses[i] != counted[i])) held[i] = false; const int to = config.swap_shoulders ? shoulder_other(PAD_CODE + i) - PAD_CODE : i; if (!held[i]) v[to] = p.value[i]; if (p.presses[i] != counted[i]) counted[i] = p.presses[i], top[to] = p.top[i]; }
    bool act = false; for (int i = 0; i < PAD_CODES; i++) { const uint8_t x = std::max(top[i], v[i]); if (top[i] || v[i] > s.value[i]) s.peak[i] = std::max(s.peak[i], x), s.seen[i] = std::max(s.seen[i], x); act |= top[i] != 0; } for (int i = 0; i < 4; i++) act |= std::abs((int)p.axis[i]) > 20000 && std::abs((int)s.axis[i]) <= 20000;
    memcpy(s.value, v, sizeof v); memcpy(s.axis, p.axis, sizeof s.axis); if (p.motion) { memcpy(s.accel, p.accel, sizeof s.accel); memcpy(s.gyro, p.gyro, sizeof s.gyro); s.motion_seen = true; } if (p.flicks != flicks) flicks = p.flicks, s.flick = true; if (act) used(0, t); m->strength = (uint32_t)config.rumble; m->motors = (uint32_t)(s.small ? 1 : 0) << 8 | s.large;
}
}
