// The page "Recomp" as a change of the game's own menu movies, in memory (README.md; the test: page_made.cpp). Nothing of the game stands here.
// The pages of the game's menus are data: a function of the class menuData builds, in the bytecode of ActionScript 2, menus.NAME = new Screen(movie, text, flags, [pages], ..) and new OptionsScreen(movie, text, flags, [rows], ..).
// Behind the line that makes the list of the options we put two of ours: menus.recomp = new OptionsScreen(..our rows..) and menus.OPTIONS.links.push(menus.recomp). Every movie carries its own copy of that class, and the first one
// loaded counts, so every movie that has it is changed. The rows are the game's own class Option, which reads and sets a variable of the game by its name; ours are answered by the port.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
namespace tmx::rt::menu_page {
struct Choice { const char *value, *label; };
struct Row { const char *label, *help, *key; std::vector<Choice> choices; };
struct Page { std::string title, help, prefix; const std::vector<Row>& rows; };      // prefix: before the key, in the name of the variable
using Bytes = std::vector<uint8_t>; using std::string;
inline uint32_t low(const Bytes& d, size_t at, int n) { if (at + (size_t)n > d.size()) throw std::runtime_error("the movie ends too early"); uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)d[at + (size_t)i] << 8 * i; return v; }
inline void put(Bytes& d, size_t at, uint32_t v, int n) { for (int i = 0; i < n; i++) d[at + (size_t)i] = (uint8_t)(v >> 8 * i); }
struct Code {                                                         // writes bytecode
    enum { POP = 0x17, NEW_OBJECT = 0x53, GET_VARIABLE = 0x1C, ARRAY = 0x42, OBJECT = 0x43, MEMBER = 0x4E, SET_MEMBER = 0x4F, CALL_METHOD = 0x52, PUSH = 0x96 };
    Bytes d; Code& op(int v) { d.push_back((uint8_t)v); return *this; }
    void push(int kind, const Bytes& b) { d.push_back(PUSH); const size_t n = b.size() + 1; if (n > 0xFFFF) throw std::runtime_error("a text is too long"); d.push_back((uint8_t)n); d.push_back((uint8_t)(n >> 8)); d.push_back((uint8_t)kind); d.insert(d.end(), b.begin(), b.end()); }
    Code& text(const string& s) { Bytes b(s.begin(), s.end()); b.push_back(0); push(0, b); return *this; }
    Code& number(int v) { Bytes b(4); put(b, 0, (uint32_t)v, 4); push(7, b); return *this; }
    Code& nothing() { push(2, {}); return *this; } Code& reg(int r) { push(4, { (uint8_t)r }); return *this; }
    Code& menu(const string& name) { return reg(1).text("menus").op(MEMBER).text(name).op(MEMBER); }      // register 1 is _global in both functions
    Code& make(const char* what) { return text("as").op(GET_VARIABLE).text("shared").op(MEMBER).text("datatypes").op(MEMBER).text(what).op(NEW_OBJECT); }
};
inline Bytes page_code(const Page& p, const string& movie, const string& options) {
    Code c; c.reg(1).text("menus").op(Code::MEMBER).text("recomp");
    c.text("titleText").text(p.title).text("helpText").text(p.help).number(2).op(Code::OBJECT);
    for (size_t i = p.rows.size(); i--;) { const Row& r = p.rows[i];   // the last is pushed first: a list takes its first member from the top
        c.text("onCloseSetDvar").text(p.prefix + r.key).text("toggle").number(1).text("helpText").text(r.help).number(3).op(Code::OBJECT);
        for (int part = 0; part < 2; part++) { for (size_t k = r.choices.size(); k--;) c.text(part ? r.choices[k].label : r.choices[k].value); c.number((int)r.choices.size()).op(Code::ARRAY); }
        c.number(0).text(r.label).nothing().number(6).make("Option"); }
    c.number((int)p.rows.size()).op(Code::ARRAY).number(0).text(p.title).text(movie).number(5).make("OptionsScreen").op(Code::SET_MEMBER);
    c.menu("recomp").number(1).menu(options).text("links").op(Code::MEMBER).text("push").op(Code::CALL_METHOD).op(Code::POP); return c.d;
}
// Puts `more` behind the first SET_MEMBER that follows a push with both texts, in the code from `at` to `end`; lengths of functions and jumps around the place are put right. 0: not here
struct Insert {
    Bytes& d; const Bytes& more; const string first, second; std::vector<string> pool; size_t place = 0;
    bool pushes(size_t p, size_t end) const {                         // the texts next to each other in one push
        string before; while (p < end) { const int k = d[p++]; string s; switch (k) { case 0: { size_t e = p; while (e < end && d[e]) e++; s.assign(d.begin() + (ptrdiff_t)p, d.begin() + (ptrdiff_t)e); p = e + 1; break; } case 1: case 7: p += 4; break; case 2: case 3: break; case 4: case 5: p++; break; case 6: p += 8; break;
            case 8: case 9: { const size_t i = low(d, p, k - 7); p += (size_t)k - 7; if (i < pool.size()) s = pool[i]; break; } default: throw std::runtime_error("an unknown kind of value"); }
            if (!s.empty() && s == second && before == first) return true; before = s; } return false;
    }
    bool run(size_t at, size_t end) {
        struct Jump { size_t where, from, to; }; std::vector<Jump> jumps; bool seen = false, done = false; size_t p = at;
        while (p < end) { const int op = d[p]; if (op < 0x80) { p++; if (seen && op == Code::SET_MEMBER && !place) { place = p; done = true; } continue; }
            const size_t n = low(d, p + 1, 2), b = p + 3, next = b + n; if (next > end) throw std::runtime_error("code outside its place");
            if (op == 0x88) { pool.clear(); size_t q = b + 2; for (uint32_t i = low(d, b, 2); i--;) { size_t e = q; while (e < next && d[e]) e++; pool.emplace_back(d.begin() + (ptrdiff_t)q, d.begin() + (ptrdiff_t)e); q = e + 1; } }
            else if (op == Code::PUSH) { if (!place && !seen && pushes(b, next)) seen = true; }
            else if (op == 0x99 || op == 0x9D) jumps.push_back({ b, next, next + (size_t)(ptrdiff_t)(int16_t)low(d, b, 2) });
            else if (op == 0x8E || op == 0x9B) { const size_t size = low(d, next - 2, 2); if (!place && !seen && run(next, next + size)) { if (size + more.size() > 0xFFFF) throw std::runtime_error("the function gets too long"); put(d, next - 2, (uint32_t)(size + more.size()), 2); done = true; } p = next + size; continue; }
            p = next; }
        if (!done) return false;
        for (const Jump& j : jumps) { const bool from = j.from > place, to = j.to > place; if (from == to) continue; const ptrdiff_t v = (ptrdiff_t)j.to - (ptrdiff_t)j.from + (to ? 1 : -1) * (ptrdiff_t)more.size(); if (v != (int16_t)v) throw std::runtime_error("a jump gets too long"); put(d, j.where, (uint32_t)v, 2); }
        return true;
    }
};
inline size_t first_tag(const Bytes& d) { return 8 + (5 + 4 * (size_t)(d.at(8) >> 3) + 7) / 8 + 4; }
// One list of options in the movies. text and movie: the two texts next to each other in the line that makes it; options: its name in the table `menus`; rows: the movie that shows our page
struct Table { const char *text, *movie, *options, *rows; };
// d: an unpacked movie ("GFX"), without what may lie behind the length in its head. Several tables may be in one movie. How many were changed
inline int add_page(Bytes& d, const Page& page, const std::vector<Table>& tables) {
    int n = 0;
    for (auto& k : tables) { const Bytes more = page_code(page, k.rows, k.options);
        for (size_t p = first_tag(d); p + 2 <= d.size();) { const uint32_t v = low(d, p, 2); const bool big = (v & 63) == 63; const size_t b = p + (big ? 6 : 2), size = big ? low(d, p + 2, 4) : v & 63; if (b + size > d.size()) throw std::runtime_error("a part outside the movie");
            if (v >> 6 == 59 && big) { Insert i{ d, more, k.text, k.movie, {} }; if (i.run(b + 2, b + size)) { d.insert(d.begin() + (ptrdiff_t)i.place, more.begin(), more.end()); put(d, p + 2, (uint32_t)(size + more.size()), 4); put(d, 4, low(d, 4, 4) + (uint32_t)more.size(), 4); n++; break; } }
            if (!(v >> 6)) break; p = b + size; } }
    return n;
}
// The same in a movie whose own copy of the class does not count, since another movie, from a place that is not changed, was loaded before: at the end of its start code the page is put into the table that is there, unless it has one.
// options: the list's name in the table; rows: the movie that shows our page. The start code is all DoInitAction (59) tags; the last one runs when every class is there. False: the movie has none
inline bool add_late(Bytes& d, const Page& page, const string& options, const string& rows) {
    size_t last = 0; for (size_t p = first_tag(d); p + 2 <= d.size();) { const uint32_t v = low(d, p, 2); const bool big = (v & 63) == 63; const size_t b = p + (big ? 6 : 2), size = big ? low(d, p + 2, 4) : v & 63; if (b + size > d.size()) throw std::runtime_error("a part outside the movie"); if (v >> 6 == 59 && big) last = p; if (!(v >> 6)) break; p = b + size; }
    if (!last) return false; const size_t size = low(d, last + 2, 4), end = last + 6 + size; if (size < 3 || d[end - 1]) throw std::runtime_error("start code without an end");
    const Bytes ours = page_code(page, rows, options); if (ours.size() > 0x7FFF) throw std::runtime_error("a jump gets too long");
    Code c; c.text("_global").op(Code::GET_VARIABLE); c.d.insert(c.d.end(), { 0x87, 1, 0, 1, Code::POP });      // register 1 is _global, as page_code wants it
    c.menu("recomp"); c.d.insert(c.d.end(), { 0x9D, 2, 0, 0, 0 }); put(c.d, c.d.size() - 2, (uint32_t)ours.size(), 2); c.d.insert(c.d.end(), ours.begin(), ours.end());
    d.insert(d.begin() + (ptrdiff_t)(end - 1), c.d.begin(), c.d.end()); put(d, last + 2, (uint32_t)(size + c.d.size()), 4); put(d, 4, low(d, 4, 4) + (uint32_t)c.d.size(), 4); return true;
}
// The page's own movie in the main menu is the one of another page of options with another title, which stands in a text field there
inline bool retitle(Bytes& d, const string& was, const string& title) {
    for (size_t p = first_tag(d); p + 2 <= d.size();) { const uint32_t v = low(d, p, 2); const bool big = (v & 63) == 63; const size_t b = p + (big ? 6 : 2), size = big ? low(d, p + 2, 4) : v & 63; if (b + size > d.size()) throw std::runtime_error("a part outside the movie");
        if (v >> 6 == 37) { const auto from = d.begin() + (ptrdiff_t)b, end = from + (ptrdiff_t)size; if (const auto at = std::search(from, end, was.begin(), was.end()); at != end) {
            Bytes t(from, at); t.insert(t.end(), title.begin(), title.end()); t.insert(t.end(), at + (ptrdiff_t)was.size(), end); Bytes o(d.begin(), d.begin() + (ptrdiff_t)p); o.resize(p + 6); put(o, p, 37 << 6 | 63, 2); put(o, p + 2, (uint32_t)t.size(), 4); o.insert(o.end(), t.begin(), t.end()); o.insert(o.end(), end, d.end()); put(o, 4, low(d, 4, 4) + (uint32_t)(o.size() - d.size()), 4); d = std::move(o); return true; } }
        if (!(v >> 6)) break; p = b + size; } return false;
}
}
