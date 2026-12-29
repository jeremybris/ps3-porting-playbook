// "Recomp Settings" in the game's own Options and in its pause menu: resolution, frame rate and the other settings of this PC version. The game draws and works the panel like its own; each change works at once and is written into user/settings.ini.
// The rows, their words and their values are those of launcher/src/options.cpp; here stands only which of them the panel has.
//
// The menus of this game are data: pages (BXML, a tree of parts) and scripts (Lua 5.1, plain text), both in the package MXUI. The port changes two of each on their way from the disc into the game, in memory only:
//   OptionsFrontEnd.lyr, the Options of the main menu     one more row in the list, and the panel beside it
//   PauseMenuLayer (PauseMenu.lyr), the pause menu        the panel; its script makes the entry in the list
//   the scripts OptionsFrontEnd and PauseMenu             src/menu_script.h behind the game's own text
// The added script asks and tells the port by the game's own functions for settings and texts, with names that begin with PC_. A page is changed only when its script was, and the script does nothing before PC_ready says that the page has the panel:
// if a file does not look as expected, the game keeps its own menu.
// TMX_TRACE_MENU=1: names of pages and scripts, and every change, go into the log. TMX_GAME_MENU=0: nothing of all this.
#include "own.h"
#include "gamemenu.h"
#include "menu_data.h"
#include "menu_script.h"
#include "../../ps3-kit-reflex/kit/launcher/src/pc_settings.h"
#include "dialogs.h"
#include "programs.h"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
namespace tmx::rt {
using menu_data::Bytes; using menu_data::Node; using menu_data::Tree;
std::string sound_device_row();                                          // connect.cpp of the kit: asks Windows for the outputs
static Own page_file, script, setting, set_setting, text_of;
static const char* const kRows[] = { "resolution", "frame_rate", "screen_mode", "window_size", "vsync", "cursor", "overlay", "pause_background", "sound_device", "night_mode" };      // in this order; one that the table does not have, or not on this PC, is left out
struct Menu { const char *layer, *type; bool options; std::atomic<bool> script, page; };
static Menu menus_[] = { { "OptionsFrontEnd.lyr", "OptionsFrontEnd", true, false, false }, { "PauseMenuLayer", "PauseMenu", false, false, false } };
static bool traced() { static const bool on = getenv("TMX_TRACE_MENU") != nullptr; return on; }
struct Row { std::string key; pc::Row now; };                           // the choices as the panel shows them; one that this PC cannot have is not among them
static SRWLOCK lock = SRWLOCK_INIT; struct Hold { Hold() { AcquireSRWLockExclusive(&lock); } ~Hold() { ReleaseSRWLockExclusive(&lock); } };
static std::vector<Row> rows;
static bool fresh(Row& r) {
    if (!pc::row(r.key, r.now) || r.now.is_key) return false; auto& c = r.now.choices; const std::string v = pc::value(r.key); std::erase_if(c, [&](const pc::Choice& x) { return !x.unavailable.empty() && x.value != v; });
    auto at = std::find_if(c.begin(), c.end(), [&](const pc::Choice& x) { return x.value == v; }); if (at == c.end()) at = c.insert(c.end(), { v, v, "", "" }); r.now.index = (int)(at - c.begin()); return true;
}
static void choose_rows() { if (!rows.empty()) return; for (const char* k : kRows) { Row r{ k, {} }; if (fresh(r) && (r.now.choices.size() > 1 || r.key == "sound_device")) rows.push_back(r); else log("menu: no row %s", k); } }
static std::string letters(const std::string& s, size_t most) { std::string o; for (char x : s) if (x >= ' ' && x <= '~') o += x; else if ((unsigned char)x >= 0xC0) o += '?'; if (o.size() > most) o.resize(most); return o; }      // the game's letters: plain ones

// ---- the panel, 480 wide like the game's own beside the pause list. Its parts are made like those of the game's Options: the same letters, colours, arrows and sounds
static constexpr int WIDE = 492, FIRST = 31, STEP = 27, LABEL = 28, VALUE = 30, HELP = 120;
static Node part(const char* type, const std::string& name, const std::string& at, const std::string& size, std::vector<Node> more) {
    std::vector<Node> k{ Node("Name", name), Node("Focusable", "True"), Node("Enabled", "True"), Node("Visible", "True"), Node("Position", at), Node("Size", size) }; for (Node& n : more) k.push_back(std::move(n)); return Node("UIComponent", "", { { "type", type } }, std::move(k));
}
static std::string two(int a, int b) { return std::to_string(a) + ", " + std::to_string(b); }
static Node image(const char* name, const char* colour, int wide, int high, std::vector<Node> more = {}) { more.push_back(Node("VisibleColor", colour)); more.push_back(Node("VisibleMaterial", "1x1White")); return part("UIImageComponent", name, "0, 0", two(wide, high), std::move(more)); }
static Node words(const char* name, const std::string& at, const std::string& size, int most, bool head, std::vector<Node> more = {}) {
    more.push_back(Node("VisibleFont", head ? "ParalucentCondDemBol48" : "ParalucentCondLight28")); more.push_back(Node("VisibleColor", head ? "255, 255, 255, 255" : "170, 169, 151, 255")); if (head) more.push_back(Node("TextHeight", "28")), more.push_back(Node("FocusableColor", "14, 15, 15, 255")); else more.push_back(Node("FocusedColor", "14, 15, 15, 255"));
    more.push_back(Node("DynamicTextLength", std::to_string(most))); return part("UITextComponent", name, at, size, std::move(more));
}
static Node arrow(const char* name, int x, bool left) { std::vector<Node> m{ Node("VisibleMaterial", "NavigationListArrowSmall"), Node("FocusedColor", "0, 0, 0, 255"), Node("VisibleColor", "255, 255, 255, 0") }; if (left) m.push_back(Node("MirrorX", "True")); return part("UIImageComponent", name, two(x, -4), "16, 32", std::move(m)); }
static Node on_key(const char* where, const char* what) { return Node("Trigger", "", { { "type", "UIKeypressTrigger" } }, { Node("ExitExclusiveMode", "False"), Node("MapKey", "MapKey_UI_Accept"), Node("EnterExclusiveMode", "False"), Node("ScriptComponent", where), Node("ScriptFunction", what) }); }
static Node bar() { return image("Background", "39, 49, 51, 255", WIDE, 23, { Node("FocusableColor", "12, 23, 25, 128"), Node("FocusedColor", "217, 164, 65, 255") }); }
static Node panel() {
    std::vector<Node> list{ Node("Focused", "True"), Node("ScrollSoundEvent", "UpDownDirectional"), Node("NoScrollSoundEvent", "DirectionalFail"), Node("FocusedComponentIndex", "0"), Node("AllowWrap", "True") }; int y = FIRST;
    for (size_t i = 0; i < rows.size(); i++, y += STEP) {
        Node value = part("UIDynamicList", "List", "196, -1", "290, 30", { Node("Focused", "True"), Node("NavigationType", "LeftRight"), Node("ScrollSoundEvent", "LeftRightDirectional"), Node("FocusedComponentIndex", "0"), Node("NoScrollSoundEvent", "DirectionalFail"),
            words("Item0", "146, -1", "250, 30", VALUE, false, { Node("HorizontalJustification", "Center"), Node("Focused", "True") }) });
        list.push_back(part("UIFocusContainer", "RecompRow" + std::to_string(i), two(4, y), "512, 30", { Node("FocusedComponentIndex", "2"), bar(), words("Title", "8, -2", "200, 30", LABEL, false), std::move(value), arrow("LeftArrow", 202, true), arrow("RightArrow", 472, false) })); if (!i) list.back().kids.push_back(Node("Focused", "True"));
    }
    list.push_back(part("UIFocusContainer", "RecompDefaults", two(4, y), "512, 30", { Node("FocusedComponentIndex", "-1"), on_key("../../..", "OnRecompDefaults"), bar(), words("RecompDefaultsText", "8, -2", "261, 30", LABEL, false) })); y += STEP; const int high = y + 4 + 3 * 24;
    Node head = part("UIContainer", "RecompHead", "4, 4", "512, 26", { Node("FocusedComponentIndex", "-1"), image("Background", "39, 49, 51, 255", WIDE, 23, { Node("FocusableColor", "204, 95, 41, 255") }), words("RecompTitle", "4, -2", "256, 26", LABEL, true) });
    Node p = part("UIContainer", "RecompPanel", "641, 72", two(WIDE + 8, high), { image("RecompBacking", "0, 0, 0, 140", WIDE + 8, high), std::move(head), part("UIListContainer", "RecompList", "0, 0", two(512, y), std::move(list)), words("RecompHelp", two(10, y + 2), two(WIDE - 12, 3 * 24), HELP, false, { Node("AllowWordWrap", "True"), Node("ResizeToText", "False") }) });
    p.child("Visible")->value.text = "False"; return p;
}
static Node tick() { return Node("Trigger", "", { { "type", "UIElapsedTimeTrigger" } }, { Node("ExitExclusiveMode", "False"), Node("Time", "500"), Node("FireOnce", "False"), Node("ScriptFunction", "OnRecompTick"), Node("ScriptComponent", ".") }); }
static constexpr int ENTRY = 13;                                          // our row's place in the game's list: its thirteen others come first, then ours, then the one for storage devices, which this console's version hides and whose place on the screen ours takes
static bool change_page(Node& root, bool options) {                      // false: the page is not as expected, nothing is changed
    if (root.part("RecompPanel")) return false; if (options) {
        Node* holder = root.part("ColorContainer"); Node* list = holder ? holder->part("NavList") : nullptr; if (!list) return false; int n = 0; size_t i = 0; for (; i < list->kids.size() && !list->kids[i].named("SelectStorageDeviceContainer"); i++) n += list->kids[i].name == "UIComponent"; if (i == list->kids.size() || n != ENTRY || !list->kids[i].child("Position", "4, 462")) return false;
        list->kids.insert(list->kids.begin() + (ptrdiff_t)i, part("UIFocusContainer", "RecompContainer", "4, 462", "512, 30", { Node("FocusedComponentIndex", "-1"), on_key("../../..", "OnRecompKeypress"), bar(), words("RecompEntry", "8, -2", "261, 30", LABEL, false) }));
    } else if (!root.part("PauseList") || !root.part("PauseOptions.component")) return false;
    root.kids.push_back(tick()); root.kids.push_back(panel()); return true;
}
// ---- the files on their way into the game. 330588 makes a page: r4 a stream of the game (the fourth function of its table reads: this, to, bytes; it does not say how long it is), r5 the name, r7 where the finished page goes
// The game then reads from a stream of ours: first from memory, what follows from its own
static bool more_of(Ppu& c, u8* m, u32 stream, u32 bytes, Bytes& d) {   // the next bytes of the game's stream
    if (!bytes) return true; if (bytes > 1 << 20 || !readable(stream, 16) || !readable(ld32(m + stream), 16) || !readable(ld32(m + ld32(m + stream) + 12), 8)) return false; const u32 at = library_memory.take(bytes, 0x1000); if (!at) return false;
    const Ppu before = c; guest_call(c, ld32(m + ld32(m + stream) + 12), { stream, at, bytes }); c = before; d.insert(d.end(), m + at, m + at + bytes); library_memory.give(at); return true;
}
static u64 read_ours(Ppu& c, u8* m) {
    const u32 s = A(0), to = A(1), bytes = A(2), size = ld32(m + s + 8), at = ld32(m + s + 12), have = std::min(bytes, size - at); memcpy(m + to, m + ld32(m + s + 4) + at, have); st32(m + s + 12, at + have); if (have == bytes) return 1;
    const u32 game = ld32(m + s + 24); return guest_call(c, ld32(m + ld32(m + game) + 12), { game, to + have, bytes - have });
}
static u64 not_ours(Ppu&, u8*) { log("menu: the game asks our page for more than reading"); return 0; }
static void with(Ppu& c, u8* m, const Bytes& d) {
    static const u32 table = [&] { const u32 t = library_memory.take(64, 16); const u32 no = native_descriptor(not_ours); for (u32 i = 0; i < 64; i += 4) st32(m + t + i, no); st32(m + t + 12, native_descriptor(read_ours)); return t; }();
    const u32 at = library_memory.take((u32)d.size() + 64, 0x1000); if (!at) stop("menu: no memory for a page of %u bytes", (u32)d.size()); memset(m + at, 0, 32); st32(m + at, table); st32(m + at + 4, at + 32); st32(m + at + 8, (u32)d.size()); st32(m + at + 24, (u32)c.r[4]); if (!d.empty()) memcpy(m + at + 32, d.data(), d.size());
    c.r[4] = at; page_file(c, m); library_memory.give(at);
}
static bool whole_page(Ppu& c, u8* m, u32 stream, Bytes& d) { return more_of(c, m, stream, 32, d) && (d[6] & 1 ? more_of(c, m, stream, 4, d) && more_of(c, m, stream, menu_data::le32(&d[32]), d) : more_of(c, m, stream, menu_data::le32(&d[12]) + menu_data::le32(&d[16]) + 12 * menu_data::le32(&d[20]) + 32 * menu_data::le32(&d[24]), d)); }
static std::string text_at(u32 at) { return readable(at, 1) ? string_at(at, 63) : ""; }
static TM_FUNC(own_page_file) {
    const std::string name = text_at((u32)c.r[5]); if (traced()) log("menu: page %s", name.c_str()); const bool options = name.starts_with("OptionsFrontEnd"), pause = name.starts_with("PauseMenu"); if (!options && !pause) return page_file(c, m);
    Menu& mine = menus_[pause]; Bytes d; Tree t; bool ok = mine.script && whole_page(c, m, (u32)c.r[4], d) && menu_data::read(d, t, gpu::inflate) && t.root.named(mine.layer);
    if (ok) { Hold h; choose_rows(); ok = change_page(t.root, options); } log("menu: page %s %s", name.c_str(), ok ? "has our part" : "stays the game's own"); if (ok) mine.page = true; if (d.empty()) page_file(c, m); else with(c, m, ok ? menu_data::write(t) : d);
}
// 7D568C is Lua's luaL_loadbuffer: r3 its state, r4 the text, r5 its length, r6 what it is called
static TM_FUNC(own_script) {
    const std::string name = text_at((u32)c.r[6]); if (traced()) log("menu: script %s", name.c_str());
    for (Menu& x : menus_) if (name == std::string(x.type) + "_Chunk") {
        const u32 from = (u32)c.r[4], n = (u32)c.r[5]; std::string s = n < 1 << 20 && readable(from, n) ? std::string((const char*)m + from, n) : ""; const std::string t = x.type; bool ok = true;
        for (const char* f : { ":Start(", ":End(", ":OnBackKeypress(" }) ok = ok && s.find("function " + t + f) != s.npos; ok = ok && s.find("function " + t + (x.options ? ":OnOptionsListFocusedChanged(" : ":OnFormatPauseList(")) != s.npos; x.script = ok; log("menu: script %s %s", t.c_str(), ok ? "has our part" : "stays the game's own"); if (!ok) break;
        std::string more = std::string(menu_script::kBoth) + (x.options ? menu_script::kOptions : menu_script::kPause); auto fill = [&](const std::string& a, const std::string& b) { for (size_t i; (i = more.find(a)) != more.npos;) more.replace(i, a.size(), b); }; fill("$CLASS", t); fill("$ROW", std::to_string(ENTRY));
        while (!s.empty() && !s.back()) s.pop_back(); s += "\n" + more; const u32 at = library_memory.take((u32)s.size() + 1, 0x1000); if (!at) break; memcpy(m + at, s.c_str(), s.size() + 1); c.r[4] = at; c.r[5] = s.size(); script(c, m); if ((s32)c.r[3]) log("menu: Lua refuses the script %s (%d)", t.c_str(), (s32)c.r[3]); library_memory.give(at); return;
    }
    script(c, m);
}
// ---- what the added script asks and tells
static int number(const std::string& s, const char* before) { const size_t n = strlen(before); return s.starts_with(before) && s.size() > n && s[n] >= '0' && s[n] <= '9' ? atoi(s.c_str() + n) : -1; }
static TM_FUNC(own_setting) {                                             // 5AB6AC GetUISetting: (name, whose) gives a number
    const std::string n = text_at((u32)c.r[3]); if (!n.starts_with("PC_")) return setting(c, m); Hold h; int v = 0, i;
    if (n == "PC_ready") v = menus_[0].page || menus_[1].page; else if (n == "PC_rows") v = (int)rows.size(); else if ((i = number(n, "PC_count_")) >= 0 && i < (int)rows.size()) { if (!i && traced()) log("menu: the panel asks"); fresh(rows[(size_t)i]); v = (int)rows[(size_t)i].now.choices.size(); } else if ((i = number(n, "PC_index_")) >= 0 && i < (int)rows.size()) v = rows[(size_t)i].now.index;
    c.r[3] = (u64)(s64)v;
}
// Changes one row and writes it. A value that is in force but could not be written (the file is read-only, or another program holds it) stays: the player is told, and the next change writes it as well
static bool keep(const std::string& key, const std::string& v) {
    static std::atomic<bool> unsaved; if (pc::keep(key, v)) { if (unsaved && pc::save()) unsaved = false, log("menu: what could not be written before is written now"); return true; } if (pc::value(key) != v) return false;
    log("menu: %s = %s works, but settings.ini cannot be written", key.c_str(), v.c_str()); if (!unsaved.exchange(true)) notice("This setting works now, but it could not be saved: settings.ini cannot be written."); return true;
}
static TM_FUNC(own_set_setting) {                                         // 5AA560 SetUISetting: (name, number, whose)
    const std::string n = text_at((u32)c.r[3]); if (!n.starts_with("PC_")) return set_setting(c, m); const int to = (s32)c.r[4], i = number(n, "PC_row_"); c.r[3] = 0;
    if (n == "PC_defaults") { for (const char* k : kRows) { pc::Row r; if (pc::row(k, r) && r.grey.empty() && r.original >= 0 && r.original < (int)r.choices.size() && r.original != r.index) keep(k, r.choices[(size_t)r.original].value); } log("menu: the defaults"); return; }
    std::string key, v; { Hold h; if (i >= 0 && i < (int)rows.size() && to >= 0 && to < (int)rows[(size_t)i].now.choices.size()) key = rows[(size_t)i].key, v = rows[(size_t)i].now.choices[(size_t)to].value; } if (key.empty() || v == pc::value(key)) return;
    log(keep(key, v) ? "menu: %s = %s" : "menu: %s cannot be %s", key.c_str(), v.c_str());      // the panel looks twice a second what is in force and puts a refused row back
}
static TM_FUNC(own_text_of) {                                             // 5A8DEC GetUIVariableString: (name) gives a text, which the script copies at once
    const std::string n = text_at((u32)c.r[3]); if (!n.starts_with("PC_")) return text_of(c, m); std::string s; Hold h; int i;
    if ((i = number(n, "PC_label_")) >= 0 && i < (int)rows.size()) s = letters(rows[(size_t)i].now.label, LABEL - 1);
    else if ((i = number(n, "PC_help_")) >= 0) { if (i < (int)rows.size()) { const pc::Row& r = rows[(size_t)i].now; s = letters(!r.grey.empty() ? r.grey : r.help, HELP - 32) + (r.live ? "" : " Counts from the next start."); } else s = "Puts the rows above back to what this version starts with."; }
    else if ((i = number(n, "PC_text_")) >= 0 && i < (int)rows.size()) { const int k = atoi(n.c_str() + n.rfind('_') + 1); const Row& r = rows[(size_t)i]; if (k >= 0 && k < (int)r.now.choices.size()) { s = letters(r.now.choices[(size_t)k].label, VALUE - 1); if (const size_t p = s.find(" ("); r.key != "sound_device" && s.size() > 22 && p != s.npos) s.resize(p); } }
    static u32 buffer; if (!buffer) buffer = library_memory.take(256, 16); memcpy(m + buffer, s.c_str(), s.size() + 1); c.r[3] = buffer;
}
void menu_ready() {
    if (const char* e = getenv("TMX_GAME_MENU"); e && *e == '0') return; sound_device_row();
    page_file.take(0x330588, own_page_file); script.take(0x7D568C, own_script); setting.take(0x5AB6AC, own_setting); set_setting.take(0x5AA560, own_set_setting); text_of.take(0x5A8DEC, own_text_of);
}
}
