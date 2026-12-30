// The page in a movie that is made up here, so without any game: a function that jumps over the place where ours is put in, in a tag of its own
#include "page_movie.h"
#include <cstdio>
using namespace tmx::rt::menu_page; static int bad, good; static void check(bool ok, const char* what) { if (ok) good++; else { bad++; printf("WRONG: %s\n", what); } }
static Bytes u16(size_t v) { return { (uint8_t)v, (uint8_t)(v >> 8) }; } static void add(Bytes& a, const Bytes& b) { a.insert(a.end(), b.begin(), b.end()); }
struct Made { Bytes d; size_t tag, inner, before, after, back, outer, place; };      // the lengths and jumps that have to be put right
static Made made(size_t filler, bool pool) {
    Made r{}; Code f; auto jump = [&](Bytes& to, int op) { add(to, { (uint8_t)op, 2, 0, 0, 0 }); return to.size(); };
    if (pool) { f.op(0x88); add(f.d, u16(2 + 14 + 8));      // the texts in the function's own list
       add(f.d, u16(2)); add(f.d, { '@', 'M', 'E', 'N', 'U', '_', 'O', 'P', 'T', 'I', 'O', 'N', 'S', 0, 'o', 'p', 't', 'i', 'o', 'n', 's', 0 }); }
    f.reg(1).text("options").text("options").op(Code::SET_MEMBER);      // the second text alone is another line
    const size_t start = f.d.size(); const size_t over = jump(f.d, 0x9D); f.reg(1).text("menus").op(Code::MEMBER); if (pool) add(f.d, { 0x96, 4, 0, 8, 0, 8, 1 }); else add(f.d, { 0x96, 24, 0, 0, '@', 'M', 'E', 'N', 'U', '_', 'O', 'P', 'T', 'I', 'O', 'N', 'S', 0, 0, 'o', 'p', 't', 'i', 'o', 'n', 's', 0 });
    f.op(Code::SET_MEMBER); const size_t place = f.d.size(); add(f.d, { 0x99, 2, 0, 1, 0, Code::POP });      // a jump that does not cross the place
    for (size_t i = 0; i < filler; i++) f.op(Code::POP); const size_t end = f.d.size(), back = jump(f.d, 0x99); put(f.d, over - 2, (uint32_t)(end - over), 2); put(f.d, back - 2, (uint32_t)(start - back), 2);
    Bytes c; const size_t skip = jump(c, 0x9D); add(c, { 0x9B, 5, 0, 0, 0, 0 }); add(c, u16(f.d.size())); const size_t body = c.size(); add(c, f.d); put(c, skip - 2, (uint32_t)(c.size() - skip), 2); c.push_back(0);
    Bytes d = { 'G', 'F', 'X', 8, 0, 0, 0, 0, 0, 0, 30, 1, 0 }; const size_t tag = d.size(); add(d, u16(59 << 6 | 63)); add(d, Bytes(4)); put(d, tag + 2, (uint32_t)(c.size() + 2), 4); add(d, u16(7)); const size_t at = d.size(); add(d, c); add(d, { 0x40, 0, 0, 0 }); put(d, 4, (uint32_t)d.size(), 4);
    r.d = d; r.tag = tag; r.inner = at + body - 2; r.before = at + body + over; r.after = at + body + end; r.back = at + body + back; r.outer = at + skip; r.place = at + body + place; return r;
}
int main() {
    const std::vector<Row> rows = { { "First", "Help", "one", { { "0", "Off" }, { "1", "On" } } } }; const Page page{ "PAGE", "Help", "own_", rows }; const std::vector<Table> tables = { { "@MENU_OPTIONS", "options", "options", "rows" } }; const size_t more = page_code(page, "rows", "options").size();
    for (bool pool : { false, true }) { const Made a = made(5, pool); Bytes d = a.d; check(add_page(d, page, tables) == 1, "the table is found"); check(d.size() == a.d.size() + more, "ours is in it once"); check(low(d, 4, 4) == d.size(), "the length in the head"); check(low(d, a.tag + 2, 4) == low(a.d, a.tag + 2, 4) + more, "the length of the part"); check(low(d, a.inner, 2) == low(a.d, a.inner, 2) + more, "the length of the function");
        auto to = [](const Bytes& m, size_t next) { return (int)next + (int16_t)low(m, next - 2, 2); }; check(to(d, a.before) == to(a.d, a.before) + (int)more, "a jump over ours, forward"); check(to(d, a.back + more) == to(a.d, a.back), "a jump over ours, back"); check(to(d, a.outer) == to(a.d, a.outer) + (int)more, "a jump over the whole function");
        Bytes without = d; without.erase(without.begin() + (ptrdiff_t)a.place, without.begin() + (ptrdiff_t)(a.place + more)); for (size_t at : { (size_t)4, a.tag + 2 }) put(without, at, low(a.d, at, 4), 4); for (size_t at : { a.inner, a.before - 2, a.back - 2, a.outer - 2 }) put(without, at, low(a.d, at, 2), 2); check(without == a.d, "nothing else is changed"); }
    { Made a = made(5, false); Bytes d = a.d; check(!add_page(d, page, { { "@MENU_OPTIONS", "other", "x", "y" } }) && d == a.d, "a movie without the table stays"); }
    { Made a = made(5, false); Bytes d = a.d; check(add_late(d, page, "options", "rows"), "the end of the start code is found"); const size_t end = a.d.size() - 5, n = d.size() - a.d.size(); check(low(d, 4, 4) == d.size() && low(d, a.tag + 2, 4) == low(a.d, a.tag + 2, 4) + n, "the lengths, put in late"); check(!d[end + n], "the end of the code stays the last"); const Bytes ours = page_code(page, "rows", "options"); check(std::equal(ours.begin(), ours.end(), d.begin() + (ptrdiff_t)(end + n - ours.size())), "our lines are the last ones"); const size_t j = end + n - ours.size() - 5; check(d[j] == 0x9D && low(d, j + 3, 2) == ours.size(), "a page that is there jumps to the end");
      d.erase(d.begin() + (ptrdiff_t)end, d.begin() + (ptrdiff_t)(end + n)); put(d, 4, low(a.d, 4, 4), 4); put(d, a.tag + 2, low(a.d, a.tag + 2, 4), 4); check(d == a.d, "nothing else is changed, put in late"); Bytes none = { 'G', 'F', 'X', 8, 15, 0, 0, 0, 0, 0, 30, 1, 0, 0, 0 }; check(!add_late(none, page, "options", "rows") && none.size() == 15, "a movie without start code stays"); }
    { Made a = made(32700, false); Bytes d = a.d; bool said = false; try { add_page(d, page, tables); } catch (const std::exception&) { said = true; } check(said, "a jump that gets too long is said"); }
    { Made a = made(5, false); a.d.resize(a.d.size() - 20); bool said = false; try { add_page(a.d, page, tables); } catch (const std::exception&) { said = true; } check(said, "a movie that breaks off is said"); }
    printf("%d right, %d wrong\n", good, bad); return bad != 0;
}
