// "Recomp" in the game's own Options, in the main menu as in the pause menu: resolution, frame rate and the other settings of this PC version. Each change works at once and is written into user/settings.ini.
//
// The game's menus are Flash films (Scaleform GFx 2) that it opens from memory. Nothing on the disc is changed: when the game opens one of the two films, it gets a copy of the player's own film with two things
// of ours added at the end of its first picture: names for two of the film's rows, so that a script may make more of them, and our script (src/film/*.py, made into bytecode by tools/film_script.py). The script draws
// the page and hears the buttons; it asks for something with FSCommand:Recomp, and the answer goes back by a call into the film.
// TMX_RECOMP_MENU=0: the films stay as they are. TMX_TRACE_MENU=1: films and questions go into the log.
#include "game.h"
#include "own.h"
#include "film_scripts.h"
#include "programs.h"
#include "rate.h"
#include "../../launcher/src/pc_settings.h"                              // the kit's, found from its runtime/src
#include <atomic>
#include <cstring>
#include <map>
#include <string>
#include <vector>
namespace tmx::rt {
static Own film_opens, film_says;
static bool traced() { static const bool on = getenv("TMX_TRACE_MENU") != nullptr; return on; }
// ---- no limit of the frame rate while the game loads: it loads a piece in every picture, so at 30 the start took 42 s instead of 15 and a mission 18 instead of 10
static constexpr u32 LOADS_AT_MOST = 90000;                            // milliseconds: if the film that ends the loading never comes
static constexpr u32 MISSION_LOADS_ON = 8000;                          // after the films of the mission: a film of the story and a second loading screen, 8.3 s at 60
static std::atomic<u64> loads_until{ micros() / 1000 + LOADS_AT_MOST };      // of micros() / 1000; from the start of the program on. 0: nothing is loaded
static std::atomic<u32> held{ 0 };                                     // the player's rate, while it is lifted
static void loading_film(const std::string& name) {                    // the last films before the main menu and before the mission: the loading is over
    if (name.find("loadingscreen") != name.npos) loads_until = micros() / 1000 + LOADS_AT_MOST; else if (name.find("shell.gfx") != name.npos) loads_until = 0; else if (loads_until && (name.find("topbar.gfx") != name.npos || name.find("minimap.gfx") != name.npos)) loads_until = micros() / 1000 + MISSION_LOADS_ON;
}
void menu_flip(u8*) {                                                  // the game's own thread, between two pictures
    const bool loads = micros() / 1000 < loads_until; const u32 now = rate_now();
    if (loads && now && now < own_rate) { held = now; rate_set(own_rate); } else if (!loads) if (const u32 h = held.exchange(0)) rate_set(h);
}
// ---- the settings
struct Choice { const char *value, *label; };
struct Row { const char *label, *help, *key; std::vector<Choice> choices; };
static const std::vector<Row>& table() {
    static const std::vector<Choice> off_on = { { "0", "Off" }, { "1", "On" } };
    static const std::vector<Row> t = {
        { "Resolution", "How finely the game is drawn. Higher is sharper and needs a faster graphics card.", "resolution", { { "1280x720", "1280 x 720" }, { "1920x1080", "1920 x 1080" }, { "2560x1440", "2560 x 1440" }, { "3840x2160", "3840 x 2160" }, { "display", "Display" } } },
        { "Frame Rate", "The most frames per second. The game runs at up to 60.", "frame_rate", { { "30", "30 fps" }, { "60", "60 fps" } } },
        { "VSync", "Waits for the display before showing a frame. Off can tear.", "vsync", off_on },
        { "Fullscreen", "Off runs the game in a window. Alt+Enter or F11 switches at any time.", "screen_mode", off_on },
        { "Window Size", "The size of the window when Fullscreen is off.", "window_size", { { "1280x720", "1280 x 720" }, { "1600x900", "1600 x 900" }, { "1920x1080", "1920 x 1080" }, { "2560x1440", "2560 x 1440" } } },
        { "Internal Resolution", "Above 100% the picture is drawn larger and scaled down: smoother edges, more work for the graphics card.", "supersampling", { { "0.5", "50%" }, { "0.75", "75%" }, { "1", "100%" }, { "1.25", "125%" }, { "1.5", "150%" }, { "1.75", "175%" }, { "2", "200%" } } },
        { "Show Frame Rate", "Shows the frames per second in a corner. F2 switches at any time.", "overlay", { { "off", "Off" }, { "basic", "On" }, { "advanced", "Advanced" } } },
        { "Night Mode", "Brings quiet and loud closer together, for playing at a low volume.", "night_mode", off_on },
        { "Vibration", "How strongly the controller shakes.", "vibration", { { "0", "Off" }, { "25", "25%" }, { "50", "50%" }, { "75", "75%" }, { "100", "100%" } } },
        { "Stick Deadzone", "Ignores small movements of the sticks. Raise it if a worn stick drifts.", "deadzone", { { "0", "Off" }, { "5", "5%" }, { "10", "10%" }, { "15", "15%" }, { "20", "20%" } } },
    }; return t;
}
static std::string shown(const Row& r) { const std::string v = pc::value(r.key); for (auto& x : r.choices) if (v == x.value) return x.label; pc::Row p; return pc::row(r.key, p) && !p.text().empty() ? p.text() : v; }
static void step(const Row& r, int way) {
    if (!strcmp(r.key, "frame_rate")) { loads_until = 0; held = 0; }      // the choice made here counts
    const int n = (int)r.choices.size(); int at = -1; const std::string v = pc::value(r.key); for (int i = 0; i < n; i++) if (v == r.choices[i].value) at = i;
    if (at < 0) at = way > 0 ? -1 : n;                                // a value of the file that is none of the choices
    for (int i = 0; i < n; i++) { at = (at + way + n) % n; if (pc::keep(r.key, r.choices[at].value)) { log("menu: %s = %s", r.key, r.choices[at].value); return; } if (pc::value(r.key) == r.choices[at].value) { log("menu: %s = %s, but settings.ini cannot be written", r.key, r.choices[at].value); return; } log("menu: %s cannot be %s", r.key, r.choices[at].value); }      // not possible on this PC: the next one
}
// ---- calls into the film, on the game's thread, inside its question
struct Value { bool number; double n; std::string s; };
static void call_film(Ppu& c, u8* m, u32 film, const char* name, const std::vector<Value>& v) {
    static const u32 at = library_memory.take(0x1000, 0x1000); if (!at) return; u32 words = at + 0x100; auto put = [&](const std::string& s) { const u32 to = words, n = (u32)std::min<size_t>(s.size(), 400); memcpy(m + to, s.data(), n); m[to + n] = 0; words += (n + 8) & ~7u; return to; };
    const u32 path = put(name); for (size_t i = 0; i < v.size(); i++) { const u32 p = at + (u32)i * 16; st32(m + p, v[i].number ? 3 : 4); st32(m + p + 4, 0); if (v[i].number) { u64 bits; memcpy(&bits, &v[i].n, 8); st64(m + p + 8, bits); } else { st32(m + p + 8, put(v[i].s)); st32(m + p + 12, 0); } }
    u64 r[32], lr = c.lr; memcpy(r, c.r, sizeof r); const u32 entry = ld32(m + ld32(m + film) + 0x48);      // GFxMovie::Invoke(name, result, arguments, count): the game calls it the same way at 5D62E8
    c.r[1] -= 0x100; c.r[3] = film; c.r[4] = path; c.r[5] = 0; c.r[6] = at; c.r[7] = v.size(); c.r[2] = ld32(m + entry + 4); g_code[(ld32(m + entry) - g_code_begin) / 4](c, m); memcpy(c.r, r, sizeof r); c.lr = lr;
}
static void send_row(Ppu& c, u8* m, u32 film, u32 i) { const Row& r = table()[i]; call_film(c, m, film, "_root.rcSet", { { true, (double)i, "" }, { false, 0, r.label }, { false, 0, shown(r) }, { false, 0, r.help } }); }
static TM_FUNC(own_says) {                                            // PgGuiFSCommandHandler::Callback(this, film, command, argument)
    const char* command = (const char*)m + (u32)c.r[5]; if (strcmp(command, "Recomp")) return film_says(c, m);
    const u32 film = (u32)c.r[4]; const std::string s = c.r[6] ? string_at((u32)c.r[6], 64) : ""; if (traced()) log("menu: the film says %s", s.c_str()); u32 row; int way; const u32 n = (u32)table().size();
    if (s == "open") { call_film(c, m, film, "_root.rcCount", { { true, (double)n, "" } }); for (u32 i = 0; i < n; i++) send_row(c, m, film, i); }
    else if (sscanf(s.c_str(), "step:%u:%d", &row, &way) == 2 && row < n) { step(table()[row], way < 0 ? -1 : 1); send_row(c, m, film, row); }
}
// ---- the films
struct Film { const char* name; u32 bytes; u16 plain, value; const u8* script; u32 script_bytes; };      // bytes: unpacked. plain, value: the numbers of the film's own rows, with a word and with a word and a value
static const Film films[] = {
    { "pause_menu", 218357, 76, 146, film_pause, sizeof film_pause },
    { "SHELL", 669859, 157, 0, film_shell, sizeof film_shell },
    { "SHELL", 669207, 157, 0, film_shell, sizeof film_shell } };
static u32 le16(const u8* p) { return p[0] | p[1] << 8; }
static u32 le32(const u8* p) { return le16(p) | le16(p + 2) << 16; }
static void add(std::vector<u8>& o, u32 x, u32 bytes) { while (bytes--) o.push_back((u8)x), x >>= 8; }
static void add_tag(std::vector<u8>& o, u32 code, const std::vector<u8>& body) { add(o, code << 6 | 63, 2); add(o, (u32)body.size(), 4); o.insert(o.end(), body.begin(), body.end()); }
// The film with our part in front of the end of its first picture; empty: not one of ours, or not as expected
static std::vector<u8> with_ours(const u8* p, u32 size) {
    if (size < 32 || (memcmp(p, "CFX", 3) && memcmp(p, "GFX", 3))) return {}; const u32 bytes = le32(p + 4); const Film* f = nullptr; for (auto& x : films) if (x.bytes == bytes) f = &x; if (!f) return {};
    std::vector<u8> t(8 + ((bytes + 0xFFF) & ~0xFFFu)); memcpy(t.data(), p, 8);      // the game's films are filled up to whole pages of 1000, and only the head says how long they are
    if (*p == 'G') { if (size < bytes) return {}; memcpy(t.data(), p, bytes); } else if (!gpu::inflate(p + 8, size - 8, t.data() + 8, t.size() - 8) && !gpu::inflate(p + 8, size - 8, t.data() + 8, bytes - 8)) { log("menu: a film of %u bytes cannot be unpacked", bytes); return {}; }
    t.resize(bytes);
    u32 at = 8 + (5 + (t[8] >> 3) * 4 + 7) / 8 + 4; bool named = false, plain = false, value = !f->value; 
    for (;;) {
        if (at + 6 > bytes) return {}; const u32 head = le16(&t[at]), code = head >> 6; u32 n = head & 63, body = at + 2; if (n == 63) n = le32(&t[at + 2]), body = at + 6; if (n > bytes - body || !code) return {};
        if (code == 1000) named = std::string((const char*)&t[body], n).find(f->name) != std::string::npos;      // the exporter's note with the film's name
        if (code == 39 && n >= 2) { plain |= le16(&t[body]) == f->plain; value |= le16(&t[body]) == f->value; }
        if (code == 1) break; at = body + n;
    }
    if (!named || !plain || !value) { log("menu: the film %s is not as expected, Recomp is left out", f->name); return {}; }
    std::vector<u8> ours, names; const auto name = [&](u16 id, const char* s) { add(names, id, 2); names.insert(names.end(), s, s + strlen(s) + 1); }; add(names, f->value ? 2 : 1, 2); name(f->plain, "rcPlainRow"); if (f->value) name(f->value, "rcValueRow");
    add_tag(ours, 56, names); add_tag(ours, 12, std::vector<u8>(f->script, f->script + f->script_bytes)); t.insert(t.begin() + at, ours.begin(), ours.end());
    t[0] = 'G'; for (u32 i = 0; i < 4; i++) t[4 + i] = (u8)(t.size() >> 8 * i); log("menu: Recomp is in the film %s", f->name); return t;
}
static TM_FUNC(own_opens) {                                           // answers with the file in memory: +10 its bytes, +14 how many, +18 where it is read
    film_opens(c, m); const u32 file = (u32)c.r[3]; if (!file) return; const u32 at = ld32(m + file + 0x10), size = ld32(m + file + 0x14); if (!at || size < 32) return; loading_film(string_at(file + 0x1C, 0x7F));
    static const bool page = [] { const char* e = getenv("TMX_RECOMP_MENU"); return !e || *e != '0'; }(); if (!page) return;
    if (traced()) log("menu: film %s, %u bytes at %X, %u unpacked", string_at(file + 0x1C, 0x7F).c_str(), size, at, le32(m + at + 4));
    static SRWLOCK lock = SRWLOCK_INIT; struct Made { u32 at, size; std::string of; }; static std::vector<Made> made; AcquireSRWLockExclusive(&lock);
    const Made* use = nullptr; for (auto& x : made) if (x.of.size() == size && !memcmp(x.of.data(), m + at, size)) use = &x;
    if (!use) if (const std::vector<u8> t = with_ours(m + at, size); !t.empty()) if (const u32 to = library_memory.take(((u32)t.size() + 0xFFF) & ~0xFFFu, 0x1000)) { memcpy(m + to, t.data(), t.size()); made.push_back({ to, (u32)t.size(), std::string((const char*)m + at, size) }); use = &made.back(); }
    if (use) { st32(m + file + 0x10, use->at); st32(m + file + 0x14, use->size); } ReleaseSRWLockExclusive(&lock);
}
void menu_ready() { film_opens.take(0x5B9378, own_opens); film_says.take(0x5BA300, own_says); }
}
