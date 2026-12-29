// "Recomp" as the last row of the game's own Options, in the main menu and in the pause menu, and the page behind it: resolution, frame rate and other settings of this PC version (recomp_rows.cpp).
//
// The menus are scenes of Unreal Engine 3. The packed scene is only a pattern: each time a page opens, InitializeScene (E0FAE4) copies it. So before that our row is put into the pattern, a copy of one of the game's own rows
// with its label, made by the engine's own function for copies (3DA680). The page is a copy of the whole options page of the main menu whose rows have other words, no tie to the player's profile and our handling. Nothing on the disc is changed.
// Whatever is not found as expected is written into the log, and the menu stays the game's own.
//
// Cross, circle and square are the scene's (DCC700 hears them first) and count when they are let go. Left and right reach the row (1DC01C). TMX_RECOMP_MENU=0: the game's menu as it was. TMX_TRACE_MENU=1: more in the log.
#include "game.h"
#include "rt.h"
#include "own.h"
#include "recomp_menu.h"
#include "recomp_rows.h"
#include <algorithm>
#include <bit>
#include <cstring>
#include <string>
#include <vector>
namespace tmx::rt {
static Own opens, hears, row_hears, arrow;
static constexpr u32 TOC = 0x1875640, TOC_UI = 0x1895008;             // the two halves of the program, each with its own r2
// Places in the engine's objects
static constexpr u32 FLAGS = 8, NAME = 0x2C, CLASS = 0x34, LEFT = 0x3C, TOP = 0x40, WIDTH = 0x44, HEIGHT = 0x48, BITS = 0x5C, CHILDREN = 0x60, FOCUS_COUNT = 0x98, EVENTS = 0xB4;      // everything on a page
static constexpr u32 TAG = 0x154, CLIENT = 0x15C, PLAYER = 0x164;     // a scene
static constexpr u32 ID = 0x154, WIDGET_TAG = 0x164, OWNER = 0x16C, OF_SCENE = 0x170, UP = 0x1A8, DOWN = 0x1B0;      // a widget
static constexpr u32 LABEL_TEXT = 0x33C, VALUE_TEXT = 0x358, VALUE_FROM = 0x388, VALUE_BITS = 0x41C, MORE_CUE = 0x40C, LESS_CUE = 0x414;
static constexpr u32 HIDDEN = 0x80000000, NO_ARROWS = 0x40000000, IS_BUTTON = 0x1015FEF8, IS_LABEL = 0x10206E98, IS_SLIDER = 0x10208388;
static constexpr u32 KEY_A = 0x102A57AC, KEY_B = 0x102A57A4, KEY_X = 0x102A579C, ALIAS_LEFT = 0x102A72D8, ALIAS_RIGHT = 0x102A72D0;
static bool traced() { static const bool on = getenv("TMX_TRACE_MENU") != nullptr; return on; }
static float single(const u8* p) { return std::bit_cast<float>(ld32(p)); } static void put(u8* p, float x) { st32(p, std::bit_cast<u32>(x)); }

// A function of the game, called from one of ours: everything that a call may change is put back
static u64 call_game(Ppu& c, u8* m, u32 at, u32 toc, std::initializer_list<u64> args) {
    struct Kept { u64 r[32]; f64 f[32]; V v[32]; u64 lr, ctr; u8 cr[32]; u8 ca, so, ov; u32 vrsave, fpscr; } k; memcpy(k.r, c.r, sizeof k.r); memcpy(k.f, c.f, sizeof k.f); memcpy((void*)k.v, (const void*)c.v, sizeof k.v); memcpy(k.cr, c.cr, sizeof k.cr);
    k.lr = c.lr; k.ctr = c.ctr; k.ca = c.ca; k.so = c.so; k.ov = c.ov; k.vrsave = c.vrsave; k.fpscr = c.fpscr;
    c.r[1] -= 0x200; c.r[2] = toc; u32 i = 3; for (u64 a : args) c.r[i++] = a; g_code[(at - g_code_begin) / 4](c, m); const u64 result = c.r[3];
    memcpy(c.r, k.r, sizeof k.r); memcpy(c.f, k.f, sizeof k.f); memcpy((void*)c.v, (const void*)k.v, sizeof k.v); memcpy(c.cr, k.cr, sizeof k.cr); c.lr = k.lr; c.ctr = k.ctr; c.ca = k.ca; c.so = k.so; c.ov = k.ov; c.vrsave = k.vrsave; c.fpscr = k.fpscr; return result;
}
static u64 call_slot(Ppu& c, u8* m, u32 object, u32 slot, std::initializer_list<u64> args) { const u32 d = ld32(m + ld32(m + object) + slot); return call_game(c, m, ld32(m + d), ld32(m + d + 4), args); }
static u32 scratch() { static const u32 at = library_memory.take(0x1000, 0x1000); if (!at) stop("menu: no memory"); return at; }
static u32 text(u8* m, const std::string& s, u32 place = 0) { const u32 at = scratch() + 0x100 + place * 0x200; const size_t n = std::min<size_t>(s.size(), 0x1FF); memcpy(m + at, s.data(), n); m[at + n] = 0; return at; }
static u64 name(Ppu& c, u8* m, const char* s) { call_game(c, m, 0x354BFC, TOC, { scratch(), text(m, s), 1, 1 }); return ld64(m + scratch()); }      // a name is 8 bytes: its number in the table of names, and a counter
static std::string name_text(u8* m, u32 of) { const u32 e = ld32(m + ld32(m + 0x1026F3A0) + 4 * ld32(m + of)); const u32 n = ld32(m + of + 4); return e ? string_at(e + 0x14, 100) + (n ? "_" + std::to_string(n - 1) : "") : ""; }      // "Row_3" is the word Row and the number 4
static void set_text(Ppu& c, u8* m, u32 string, const std::string& s) { call_game(c, m, 0x178B08, TOC, { string, text(m, s) }); }      // a string in an object: the game gives its memory back by itself
static void show_value(Ppu& c, u8* m, u32 row, const std::string& s) {      // on an open page: slot 25C puts the words in and draws them
    const u32 f = scratch() + 0x40, t = text(m, s); st32(m + f, t); st32(m + f + 4, (u32)s.size() + 1); st32(m + f + 8, (u32)s.size() + 1); call_slot(c, m, row, 0x25C, { row, f, (u64)-1 });
}

struct Names { u64 row, label, ours, options[2]; };
static const Names& names(Ppu& c, u8* m) { static const Names n = { name(c, m, "RecompRow"), name(c, m, "RecompLabel"), name(c, m, "RecompOptionsScene"), { name(c, m, "AllOptionsUIScene_PS3"), name(c, m, "AllOptionsUIScene_IGPM_PS3") } }; return n; }
static u32 panel_of(u8* m, u32 scene) { return ld32(m + scene + CHILDREN + 4) ? ld32(m + ld32(m + scene + CHILDREN)) : 0; }
static std::vector<u32> list(u8* m, u32 array) { std::vector<u32> v; const u32 at = ld32(m + array), n = ld32(m + array + 4); if (at && n < 1000) for (u32 i = 0; i < n; i++) if (const u32 o = ld32(m + at + 4 * i)) v.push_back(o); return v; }
static u32 child(u8* m, u32 panel, const char* tag) { for (u32 w : list(m, panel + CHILDREN)) if (name_text(m, w + WIDGET_TAG) == tag) return w; return 0; }
static u32 events_of(u8* m, u32 widget) { const u32 p = ld32(m + widget + EVENTS); return p ? ld32(m + p + 0x54) : 0; }      // its sequence; the objects in it: list(+C4)
static std::string class_of(u8* m, u32 object) { return name_text(m, ld32(m + object + CLASS) + NAME); }
static void place(u8* m, u32 w, float left, float top, float width, float height) { put(m + w + LEFT, left); put(m + w + TOP, top); put(m + w + WIDTH, width); put(m + w + HEIGHT, height); }
static void untie(Ppu& c, u8* m, u32 row) { set_text(c, m, row + VALUE_FROM, ""); st32(m + row + VALUE_FROM + 4, 0); }      // no value of the player's profile belongs to it any more

// Our row in the pattern of an options page, below Brightness. True: it is there
static bool add_row(Ppu& c, u8* m, u32 scene, bool main_menu) {
    const Names& n = names(c, m); const u32 panel = panel_of(m, scene); if (!panel) return false; if (child(m, panel, "RecompRow")) return true;
    const u32 from = child(m, panel, "UIOptionButton_3"), from_label = child(m, panel, "UILabel_3"), last = child(m, panel, "BrightnessSlider"), first = child(m, panel, main_menu ? "optbtnAutoConnect" : "optbtnSixAxis");
    if (!from || !from_label || !last || !first || ld32(m + from) != IS_BUTTON || ld32(m + from_label) != IS_LABEL || ld32(m + last) != IS_SLIDER) {
        log("menu: the options page is not as expected, it stays as it is (%X %X %X %X)", from, from_label, last, first); if (traced()) for (u32 w : list(m, panel + CHILDREN)) log("menu:   %s, kind %X", name_text(m, w + WIDGET_TAG).c_str(), ld32(m + w)); return false;
    }
    auto copy = [&](u32 of, const char* called) { return (u32)call_game(c, m, 0x3DA680, TOC, { of, of, panel, text(m, called), ~0ull, 0, 0 }); };
    const u32 label = copy(from_label, "RecompLabel"), row = copy(from, "RecompRow"); if (!label || !row) { log("menu: no copy of a row could be made"); return false; }
    for (u32 w : { label, row }) { st64(m + w + WIDGET_TAG, w == row ? n.row : n.label); for (u32 i = 0; i < 4; i++) st32(m + w + ID + 4 * i, ld32(m + w + ID + 4 * i) ^ (0x52454300 + i)); st32(m + w + OWNER, 0); st32(m + w + OF_SCENE, 0); }
    set_text(c, m, label + LABEL_TEXT, "Recomp"); set_text(c, m, row + VALUE_TEXT, "Open"); untie(c, m, row); st32(m + row + VALUE_BITS, ld32(m + row + VALUE_BITS) | NO_ARROWS);
    bool lit = false; if (const u32 s = events_of(m, row)) for (u32 o : list(m, s + 0xC4)) if (class_of(m, o) == "SeqVar_Object") { st32(m + o + 0x8C, label); lit = true; }      // which label lights up with the row
    if (main_menu) {                                                  // ten rows stand there and a gap that is too small: all of them move closer together
        std::vector<u32> w; for (u32 x : list(m, panel + CHILDREN)) if (const u32 k = ld32(m + x); (k == IS_BUTTON || k == IS_LABEL || k == IS_SLIDER) && single(m + x + TOP) > .15f && single(m + x + TOP) < .8f) w.push_back(x);
        std::sort(w.begin(), w.end(), [&](u32 a, u32 b) { return single(m + a + TOP) < single(m + b + TOP); }); float before = -1; int k = -1;
        for (u32 x : w) { const float t = single(m + x + TOP); if (t - before > .02f) k++, before = t; put(m + x + TOP, .158f + .0625f * (float)k); } if (k != 9) log("menu: %d rows, not 10", k + 1);
        place(m, label, .26532f, .783f, .26215f, .04494f); place(m, row, .58513f, .783f, .15972f, .04494f);
    } else { place(m, label, .22319f, .73978f, .26215f, .05787f); place(m, row, .58092f, .73978f, .15972f, .05787f); }
    const s32 a = (s32)call_slot(c, m, panel, 0x118, { panel, label, (u64)-1, 0 }), b = (s32)call_slot(c, m, panel, 0x118, { panel, row, (u64)-1, 0 });
    if (a < 0 || b < 0) { log("menu: the row could not be put into the page (%d, %d)", a, b); return false; }
    st32(m + last + DOWN, row); st32(m + row + UP, last); st32(m + row + DOWN, first); st32(m + first + UP, row);
    log("menu: Recomp is in the Options of the %s menu%s", main_menu ? "main" : "pause", lit ? "" : " (its label does not light up)"); return true;
}

// The page. All of it belongs to the game's main thread
static u32 page, beneath; static std::vector<u32> rows; static u32 seen_changes;      // the open page, 0: none; the panel of the options page under it; its rows from top to bottom
static u32 client_of(u8* m) { u32 p = ld32(m + 0x102A53B0); for (u32 o : { 0x304u, 0x5Cu, 0x54u }) if (p) p = ld32(m + p + o); return p; }
static bool still_open(Ppu& c, u8* m) { if (!page) return false; const u32 k = client_of(m); if (k) for (u32 s : list(m, k + 0xB8)) if (s == page && ld64(m + s + TAG) == names(c, m).ours) return true;
    if (k && beneath) for (u32 s : list(m, k + 0xB8)) if (panel_of(m, s) == beneath) st32(m + beneath + BITS, ld32(m + beneath + BITS) & ~HIDDEN);      // the game closed the page by itself
    beneath = 0; page = 0; rows.clear(); return false;
}
static void words(Ppu& c, u8* m) { for (u32 i = 0; i < rows.size() && i < recomp::count(); i++) show_value(c, m, rows[i], recomp::value(i)); }
static void sound(Ppu& c, u8* m, u64 cue) { call_game(c, m, 0xD870DC, TOC_UI, { cue, 0 }); }
static bool open_page(Ppu& c, u8* m, u32 options) {
    const Names& n = names(c, m); const u32 from = (u32)call_game(c, m, 0x3E2CF0, TOC, { 0, 0, text(m, "AO2UISkin.AllOptionsUIScene_PS3"), 0 }); if (!from || !panel_of(m, from)) { log("menu: the pattern of the page is not in memory"); return false; }
    const u32 keep = (u32)call_game(c, m, 0x3A4204, TOC, {}); const u32 s = keep ? (u32)call_game(c, m, 0x3DA680, TOC, { from, from, keep, text(m, ""), (ld64(m + from + FLAGS) & 0xFFF7FF7FFFFFBFFFull) | 0x0000400000000000ull, 0, 0 }) : 0;
    const u32 panel = s ? panel_of(m, s) : 0; if (!panel) { log("menu: no copy of the page could be made"); return false; }
    st64(m + s + TAG, n.ours); if (const u32 e = events_of(m, s)) for (u32 o : list(m, e + 0xC4)) if (class_of(m, o).starts_with("UIEvent_")) st32(m + o + 0x98, 0);      // what the options page does when it opens and closes is not ours
    std::vector<u32> r, l; const u32 title = child(m, panel, "lblOptions"), help = child(m, panel, "lblHelpText");
    for (u32 w : list(m, panel + CHILDREN)) { const u32 k = ld32(m + w); if (k == IS_BUTTON && ld64(m + w + WIDGET_TAG) != n.row) r.push_back(w); else if (k == IS_LABEL && w != title && w != help) l.push_back(w); else if (k == IS_SLIDER || k == IS_BUTTON) st32(m + w + BITS, ld32(m + w + BITS) | HIDDEN); }
    std::sort(r.begin(), r.end(), [&](u32 a, u32 b) { return single(m + a + TOP) < single(m + b + TOP); }); const u32 count = std::min((u32)r.size(), recomp::count()); if (!title || !help || !count) { log("menu: the page is not as expected"); return false; }
    std::vector<u32> of(r.size()); for (u32 i = 0; i < r.size(); i++) for (u32 w : l) if (std::abs(single(m + w + TOP) - single(m + r[i] + TOP)) < .02f) of[i] = w;
    for (u32 w : l) if (std::find(of.begin(), of.begin() + count, w) == of.begin() + count) st32(m + w + BITS, ld32(m + w + BITS) | HIDDEN);
    for (u32 i = 0; i < r.size(); i++) {
        untie(c, m, r[i]); const u32 b = ld32(m + r[i] + BITS); st32(m + r[i] + BITS, i < count ? b & ~HIDDEN : b | HIDDEN); if (i >= count) continue;
        if (of[i]) { st32(m + of[i] + BITS, ld32(m + of[i] + BITS) & ~HIDDEN); set_text(c, m, of[i] + LABEL_TEXT, recomp::label(i)); } set_text(c, m, r[i] + VALUE_TEXT, recomp::value(i));
        st32(m + r[i] + UP, r[(i + count - 1) % count]); st32(m + r[i] + DOWN, r[(i + 1) % count]);
    }
    set_text(c, m, title + LABEL_TEXT, "Recomp"); set_text(c, m, help + LABEL_TEXT, "<Fonts:00_fonts.ps3buttons_18pt>X<Fonts:/>Set to Defaults   <Fonts:00_fonts.ps3buttons_18pt>B<Fonts:/>Back");
    r.resize(count); rows = r; page = s; seen_changes = recomp::changes(); const u32 out = scratch() + 0x60; st32(m + out, 0);
    const u32 client = ld32(m + options + CLIENT); if (!call_slot(c, m, client, 0x144, { client, s, ld32(m + options + PLAYER), out, 0 })) { log("menu: the page did not open"); page = 0; rows.clear(); return false; }
    if (ld32(m + out) && ld32(m + out) != s) log("menu: the game opened another copy, %X and not %X", ld32(m + out), s);
    beneath = panel_of(m, options); if (beneath) st32(m + beneath + BITS, ld32(m + beneath + BITS) | HIDDEN); words(c, m); log("menu: the page Recomp is open"); return true;
}
static void close_page(Ppu& c, u8* m) {
    if (beneath) st32(m + beneath + BITS, ld32(m + beneath + BITS) & ~HIDDEN); beneath = 0; const u32 client = ld32(m + page + CLIENT), s = page; page = 0; rows.clear(); call_slot(c, m, client, 0x10C, { client, s }); log("menu: the page Recomp is closed");
}
TM_FUNC(recomp_menu_tick) { if (page && still_open(c, m) && seen_changes != recomp::changes()) { seen_changes = recomp::changes(); words(c, m); } }      // F11 changes a row too

static TM_FUNC(own_opens) {                                           // InitializeScene(client, scene, player, out, 0)
    const u32 s = (u32)c.r[4], out = (u32)c.r[6]; bool ours = false; if (s) { const Names& n = names(c, m); const u64 t = ld64(m + s + TAG); if (traced()) log("menu: page %s opens (%X)", name_text(m, s + TAG).c_str(), s); if (t == n.options[0] || t == n.options[1]) ours = add_row(c, m, s, t == n.options[0]); }
    opens(c, m);
    if (ours && (u32)c.r[3] && out) if (const u32 o = ld32(m + out)) if (const u32 p = panel_of(m, o)) if (const u32 row = child(m, p, "RecompRow")) show_value(c, m, row, "Open");      // only an open page draws the words
}
static bool on_our_row(Ppu& c, u8* m, u32 scene) { for (u32 p = 0; p < ld32(m + scene + FOCUS_COUNT) && p < 4; p++) if (const u32 w = (u32)call_game(c, m, 0xDAB028, TOC_UI, { scene, 1, p }); w && ld64(m + w + WIDGET_TAG) == names(c, m).row) return true; return false; }
static TM_FUNC(own_hears) {                                           // a scene hears a button (r3, r5 its name, r6: 0 pressed, 1 let go, 2 held): 1 = it was for it
    const u32 s = (u32)c.r[3], event = (u32)c.r[6]; const u64 key = c.r[5], tag = ld64(m + s + TAG); const Names& n = names(c, m); const bool a = key == ld64(m + KEY_A), b = key == ld64(m + KEY_B), x = key == ld64(m + KEY_X);
    if (traced() && event < 2) log("menu: %s hears %X, %u", name_text(m, s + TAG).c_str(), (u32)(key >> 32), event);
    if (!a && !b && !x) return hears(c, m);
    if (tag == n.ours) { if (event == 1 && still_open(c, m) && s == page) { if (b) close_page(c, m); else if (x) { recomp::defaults(); words(c, m); } } c.r[3] = 1; return; }      // never what the copied page would do itself
    if (a && (tag == n.options[0] || tag == n.options[1]) && on_our_row(c, m, s)) { if (event == 1) open_page(c, m, s); c.r[3] = 1; return; }
    hears(c, m);
}
static TM_FUNC(own_row_hears) {                                       // a row with a value (r3) hears left or right (r4: +10 what happened, +20 which): the value changes when the button is let go or held, as the game's own do
    const u32 w = (u32)c.r[3], e = (u32)c.r[4]; const u64 alias = ld64(m + e + 0x20); const bool left = alias == ld64(m + ALIAS_LEFT); if (!left && alias != ld64(m + ALIAS_RIGHT)) return row_hears(c, m);
    if (ld64(m + w + WIDGET_TAG) == names(c, m).row) { c.r[3] = 1; return; }
    const auto i = std::find(rows.begin(), rows.end(), w); if (i == rows.end() || !still_open(c, m)) return row_hears(c, m);
    if (const u32 event = ld8(m + e + 0x10); event == 1 || event == 2) { const u32 k = (u32)(i - rows.begin()); if (recomp::step(k, left ? -1 : 1)) sound(c, m, ld64(m + w + (left ? LESS_CUE : MORE_CUE))); if (still_open(c, m)) show_value(c, m, w, recomp::value(k)); }
    c.r[3] = 1;
}
static TM_FUNC(own_arrow) {                                           // how the left or right arrow of a row looks: without a value of the game's behind it, it would be switched off
    const u32 w = (u32)c.r[3]; if (std::find(rows.begin(), rows.end(), w) == rows.end()) return arrow(c, m);
    const bool lit = call_game(c, m, 0xE19BAC, TOC_UI, { w, 0, 0 }) & 0xFFFFFFFF; const u32 k = ld32(m + (lit ? 0x102A9688 : 0x102A9694)); if (!k) return arrow(c, m); c.r[3] = k;
}
void recomp_menu_ready() { if (const char* e = getenv("TMX_RECOMP_MENU"); e && *e == '0') return; opens.take(0xE0FAE4, own_opens); hears.take(0xDCC700, own_hears); row_hears.take(0x1DC01C, own_row_hears); arrow.take(0x17A8F0, own_arrow); }
}
