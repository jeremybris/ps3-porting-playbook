// Values that nobody can read any more ("scratch"). The translated functions keep the console's registers in memory (Ppu& c), because the next function finds them there. But most of what is written into the condition register, r0, r11, r12, f0, v0, v1, the counter
// and the carry is read by the next line or two and never again: a compiler of the console may not count on them after a call. Clang cannot know that and stores them all, four bytes for every comparison.
// So here is a look at the whole program: for each function, which of them it reads before it writes them (li), and which of them somebody reads after it has returned (ret). Nothing is assumed about the console's rules for functions; what code reads is what counts.
// Calls through a pointer go to any function whose address stands somewhere in the program's data. A function without surprises then keeps these registers in a local variable, takes in what is in li, and gives out only what is asked for: at a call, at a jump to another function, at its end.
#include "ppu.h"
#include <algorithm>
#include <atomic>
#include <unordered_map>
using S = std::string;
namespace {
enum : u32 { R0 = 1u << 20, R11 = 1u << 21, R12 = 1u << 22, F0 = 1u << 23, V0 = 1u << 24, V1 = 1u << 25, CTR = 1u << 26, CA = 1u << 27, ALL = (1u << 28) - 1 };
struct Token { const char* text; u32 bit; const char* to; };
const Token kTokens[] = { { "c.r[0]", R0, "l.r0" }, { "c.r[11]", R11, "l.r11" }, { "c.r[12]", R12, "l.r12" }, { "c.f[0]", F0, "l.f0" }, { "c.v[0]", V0, "l.v0" }, { "c.v[1]", V1, "l.v1" }, { "c.ctr", CTR, "l.ctr" }, { "c.ca", CA, "l.ca" } };
int place(u32 field) { return field == 0 ? 0 : field == 1 ? 4 : field >= 5 ? (int)(8 + (field - 5) * 4) : -1; }      // of a field of the condition register among the bits; -1: 2, 3 and 4 outlive a call
u32 field_bits(u32 field) { int k = place(field); return k < 0 ? 0 : 15u << k; }
u32 cr_bit(u32 n) { int k = place(n / 4); return k < 0 ? 0 : 1u << (k + n % 4); }
bool is_name(char x) { return isalnum((u8)x) || x == '_'; }
struct Effect { u32 use, def; };
u32 number(const S& s, size_t at) { return (u32)strtoul(s.c_str() + at, nullptr, 0); }
bool stops(const Program& p, u32 a, u32 w) { const u32 o = f_op(w), x = f_xo(w); return f_d(w) == 31 && (o == 2 || o == 3 || (o == 31 && (x == 4 || x == 68))) && !p.patches.count(a); }      // a trap without a condition: the runtime ends the program there, and nothing is read behind it. Unless a patch takes it out
bool assigned(const S& s, size_t end) { return s.compare(end, 3, " = ") == 0; }
// What is read out of a copy of the whole condition register (mfcr). Most are only saved, at the beginning of functions that use the fields 2, 3 and 4: then what lies in the others means nothing. But some take single bits out of the copy.
// Followed along every path of the function until the copy is overwritten: a store keeps it, rlwinm takes bits, anything else may take all. So does a call or a jump to elsewhere that can be given the copy, and a copy of which nothing is seen at all
u32 read_of_copy(Emitter& em, const Program& p, const Function& x, size_t k) {
    const u32 r = f_d(p.im.w(x.code[k])); const S name = fmt("c.r[%u]", r); u32 bits = 0; bool seen = false, all = false; std::vector<bool> been(x.code.size()); std::vector<size_t> todo;
    auto go = [&](u32 t) { auto q = std::lower_bound(x.code.begin(), x.code.end(), t); if (q == x.code.end() || *q != t) { all = true; return; } if (const size_t i = (size_t)(q - x.code.begin()); !been[i]) { been[i] = true; todo.push_back(i); } };
    for (go(x.code[k] + 4); !all && !todo.empty();) {
        const u32 a = x.code[todo.back()], w = p.im.w(a), o = f_op(w); todo.pop_back(); if (p.patches.count(a)) return ALL;
        if (is_jump(w) && !(w & 1)) {
            if (o != 19) go(jump_target(a, w)); else if (auto q = p.tables.find(a); q != p.tables.end()) { for (u32 t : q->second.targets) go(t); } else if (r == 3 || (f_xo(w) == 528 && r >= 3 && r <= 12)) return ALL;
            if (!jump_always(w)) go(a + 4); continue;
        }
        if (o == 17 || (is_jump(w) && (o == 19 || jump_target(a, w) != a + 4))) { if (r >= 3 && r <= 10) return ALL; if (r >= 14) go(a + 4); continue; }      // r0, r11 and r12 do not outlive a call
        const S s = em.one(w); u32 read = 0, written = 0; for (size_t j = 0; (j = s.find(name, j)) != S::npos; j += name.size()) (assigned(s, j + name.size()) ? written : read)++;
        if (read == 1 && o == 21 && f_c(w) <= (w >> 1 & 31)) { seen = true; for (u32 n = 0; n < 32; n++) if (const u32 at = (n - f_b(w)) & 31; at >= f_c(w) && at <= (w >> 1 & 31)) bits |= cr_bit(n); }
        else if (read == 1 && s.compare(0, 2, "st") == 0 && s.size() > name.size() + 2 && s.compare(s.size() - name.size() - 2, S::npos, name + ");") == 0) seen = true;
        else if (read) return ALL;
        if (!written) go(a + 4);
    }
    return seen && !all ? bits : (u32)ALL;
}
Effect effect(const S& text, u32 w) {                                  // of one instruction's C++: what it reads before it writes it, and what it surely writes
    Effect e{};
    for (size_t a = 0; a < text.size();) {
        size_t b = text.find(';', a); if (b == S::npos) b = text.size(); const S s = text.substr(a, b - a); a = b + 1; u32 use = 0, def = 0;
        for (auto& t : kTokens) for (size_t i = 0; (i = s.find(t.text, i)) != S::npos; i += strlen(t.text)) { const size_t end = i + strlen(t.text); if (is_name(end < s.size() ? s[end] : ' ')) continue; if (i >= 2 && s.compare(i - 2, 2, "--") == 0) use |= t.bit, def |= t.bit; else if (assigned(s, end)) def |= t.bit; else use |= t.bit; }
        if (size_t i = s.find("memmove(&c.cr["); i != S::npos) { size_t k = s.find("&c.cr[", i + 12); def |= field_bits(number(s, i + 14) / 4); use |= field_bits(number(s, k + 6) / 4); }
        else for (size_t i = 0; (i = s.find("c.cr[", i)) != S::npos; i += 5) { const u32 bit = cr_bit(number(s, i + 5)); (assigned(s, s.find(']', i) + 1) ? def : use) |= bit; }
        for (const char* k : { "cmp_s(c, ", "cmp_u(c, ", "cmp_f(c, " }) if (size_t i = s.find(k); i != S::npos) def |= field_bits(number(s, i + 9));
        if (s.find("rc0(c, ") != S::npos || s.find("stcx(c, ") != S::npos) def |= field_bits(0); if (s.find("cr6(c, ") != S::npos || s.find("cr6_bounds(c, ") != S::npos) def |= field_bits(6);
        for (const char* k : { "add_c(c, ", "sraw(c, ", "srad(c, " }) if (s.find(k) != S::npos) def |= CA;
        if (size_t i = s.find("set_cr(c, "); i != S::npos) { u32 k = number(s, i + 10); for (u32 f = 0; f < 8; f++) if (k >> (7 - f) & 1) def |= field_bits(f); }
        if (s.find("get_cr(c)") != S::npos) { u32 k = w & 0x100000 ? w >> 12 & 255 : 255; for (u32 f = 0; f < 8; f++) if (k >> (7 - f) & 1) use |= field_bits(f); }
        if (s.find("system_call(") != S::npos) use |= R11;
        e.use |= use & ~e.def; e.def |= def;
    }
    return e;
}
void replace_all(S& s, const S& a, const S& b) { for (size_t i = 0; (i = s.find(a, i)) != S::npos; i += b.size()) s.replace(i, a.size(), b); }
}
S Scratch::out(u32 x) const { S s; for (u32 n = 0; n < 32; n++) if (x & cr_bit(n)) s += fmt("c.cr[%u] = l.cr[%u]; ", n, n); for (auto& t : kTokens) if (x & t.bit) s += S(t.text) + " = " + t.to + "; "; return s; }
S Scratch::in(u32 x) const { S s; for (u32 n = 0; n < 32; n++) if (x & cr_bit(n)) s += fmt("l.cr[%u] = c.cr[%u]; ", n, n); for (auto& t : kTokens) if (x & t.bit) s += S(t.to) + " = " + t.text + "; "; return s; }

void Scratch::find(const Program& p) {
    const size_t n = p.functions.size(); f.assign(n, {}); std::unordered_map<u32, size_t> of; for (size_t i = 0; i < n; i++) of[p.functions[i].start] = i; std::vector<std::vector<Effect>> e(n); std::atomic<bool> overflow = false;
    parallel(n, [&](size_t i) {
        Emitter em(p); const Function& x = p.functions[i]; em.fn = &x; Info& y = f[i]; y.live.assign(x.code.size() + 1, 0); y.local = x.start != p.set_jump && x.start != p.long_jump;
        for (u32 a : x.code) { const u32 w = p.im.w(a); em.at = a; S s = em.one(w); auto one_bit = [&]() -> u32 {      // mfocrf r, field; rlwinm r, r, n, 31, 31: only this bit is read, the others may never have been written
                if (f_op(w) != 31 || f_xo(w) != 19 || !(w & 0x100000) || !std::binary_search(x.code.begin(), x.code.end(), a + 4) || x.labels.count(a + 4)) return ~0u; const u32 v = p.im.w(a + 4); return f_op(v) == 21 && f_d(v) == f_d(w) && f_a(v) == f_d(w) && f_c(v) == 31 && (v >> 1 & 31) == 31 ? cr_bit((31 + f_b(v)) % 32) : ~0u; }; if (p.patches.count(a) || (f_op(w) == 18 && w & 1 && p.set_jumps.count(jump_target(a, w))) || s.empty() || s.find("c.so = ") != S::npos) y.local = false; if (s.find("c.so = ") != S::npos) overflow = true; Effect z = effect(s, w); z.use &= one_bit(); if (f_op(w) == 31 && f_xo(w) == 19 && !(w & 0x100000)) z.use &= read_of_copy(em, p, x, e[i].size());  if (auto q = p.patches.find(a); q != p.patches.end()) {      // 1 something before it, 3 and 7 something behind it, 6 the same out of a register: it is carried out all the same. Else it may be, or something instead of it
            const int k = q->second.kind; if (k == 0) { const Effect o = effect(em.one(q->second.word), q->second.word); z.use |= o.use; z.def &= o.def; } else if (k != 1 && k != 3 && k != 6 && k != 7) z.def = 0; } e[i].push_back(z); }
    });
    so_set = overflow; std::vector<bool> taken(n); for (auto& s : p.im.segs) for (u64 k = 0; k + 4 <= s.fsz; k += 4) if (u32 x = p.im.be((size_t)(s.off + k)); p.im.code(x)) if (auto q = of.find(x); q != of.end()) taken[q->second] = true;
    std::vector<bool> called = taken; for (auto& x : p.functions) for (u32 a : x.code) if (const u32 w = p.im.w(a); is_jump(w) && w & 1 && f_op(w) != 19) if (auto q = of.find(jump_target(a, w)); q != of.end()) called[q->second] = true;
    // Functions that never come back (the end of the program, errors): what stands behind a call of one is not its continuation. A function comes back if a way through it, over calls that come back, reaches its end. What the runtime puts in the place of one (hooks) may always come back
    std::vector<bool> back(n); for (size_t i = 0; i < n; i++) back[i] = p.hooks.count(p.functions[i].start) != 0; for (bool more = true; more;) {
        more = false; for (size_t i = 0; i < n; i++) if (!back[i]) {
            const Function& x = p.functions[i]; std::vector<bool> seen(x.code.size()); std::vector<size_t> todo; bool yes = false; auto comes_back = [&](u32 t) { auto q = of.find(t); return q == of.end() || back[q->second]; };
            auto go = [&](u32 t) { if (t < x.start || t >= x.end) { yes |= comes_back(t); return; } auto q = std::lower_bound(x.code.begin(), x.code.end(), t); if (q == x.code.end() || *q != t) { yes = true; return; } const size_t k = (size_t)(q - x.code.begin()); if (!seen[k]) { seen[k] = true; todo.push_back(k); } };
            go(x.start); while (!yes && !todo.empty()) {
                const u32 a = x.code[todo.back()], w = p.im.w(a), o = f_op(w); todo.pop_back(); auto last_call = [&] { u32 b = a; while (b > x.start && p.im.w(b) == 0x60000000) b -= 4; const u32 v = p.im.w(b); auto q = of.find(x.end); return a + 4 >= x.end && is_jump(v) && v & 1 && (q == of.end() || called[q->second]); };      // the compiler lets no function run into the next one: whoever ends with a call does not come back from it. But what only jumps lead to is no next one, only a piece of this one that another function shares
                if (last_call() || stops(p, a, w)) continue; if (!is_jump(w)) { go(a + 4); continue; }
                if (w & 1) { if (o == 19 || !jump_always(w) || jump_target(a, w) == a + 4 || comes_back(jump_target(a, w))) go(a + 4); continue; }
                if (!jump_always(w)) go(a + 4); if (o != 19) go(jump_target(a, w)); else if (auto q = p.tables.find(a); f_xo(w) == 528 && q != p.tables.end()) for (u32 t : q->second.targets) go(t); else yes = true;
            }
            if (yes) back[i] = true, more = true;
        }
    }
    for (size_t i = 0; i < n; i++) never += !back[i]; auto lost = [&](u32 a, u32 w) { if (!is_jump(w) || !(w & 1) || f_op(w) == 19 || !jump_always(w) || p.patches.count(a)) return false; auto q = of.find(jump_target(a, w)); return q != of.end() && !back[q->second]; };      // an unconditional call that does not come back
    if (getenv("TMX_SCRATCH_LIST")) for (size_t i = 0; i < n; i++) {      // where a function reads one before it writes it, or after a call: each function alone
        const Function& x = p.functions[i]; std::vector<u32> v(x.code.size() + 1); auto in_here = [&](u32 t) -> u32 { if (t < x.start || t >= x.end) return 0; auto q = std::lower_bound(x.code.begin(), x.code.end(), t); return q != x.code.end() && *q == t ? v[(size_t)(q - x.code.begin())] : 0; };
        for (bool again = true; again;) { again = false; for (size_t k = x.code.size(); k-- > 0;) { const u32 a = x.code[k], w = p.im.w(a), o = f_op(w); const Effect& z = e[i][k]; const bool call = is_jump(w) && w & 1 && !(o != 19 && jump_target(a, w) == a + 4); u32 next = in_here(a + 4), g = next; if (is_jump(w) && !(w & 1)) { g = 0; if (o != 19) g = in_here(jump_target(a, w)); else if (f_xo(w) == 528) { if (auto q = p.tables.find(a); q != p.tables.end()) for (u32 t : q->second.targets) g |= in_here(t); } if (!jump_always(w)) g |= next; } u32 r = z.use | (g & ~z.def); if (call) r = z.use; if (r & ~v[k]) { v[k] |= r; again = true; } } }
        if (!x.code.empty() && v[0]) printf("  begins with %07X at %08X\n", v[0], x.start);
        for (size_t k = 0; k < x.code.size(); k++) { const u32 a = x.code[k], w = p.im.w(a); if (is_jump(w) && w & 1 && !(f_op(w) != 19 && jump_target(a, w) == a + 4)) if (u32 r = lost(a, w) ? 0 : in_here(a + 4)) printf("  after the call at %08X of %08X: %07X\n", a, f_op(w) == 19 ? 0 : jump_target(a, w), r); }
    }
    // Twice. First only what a function itself reads, at once or after a call, with nothing asked for at its end: that is what calls through a pointer have to give (any_li) and to get back (any_ret). Then everything, with what is only handed through on behalf of a caller:
    // a pointer's function cannot be meant to make such a value, so it is put into memory before the call and taken from there after it
    for (int pass = 0; pass < 2; pass++) {
        const bool all = pass == 1; if (all) for (auto& y : f) { y.li = 0; std::fill(y.live.begin(), y.live.end(), 0u); }
        for (bool more = true; more; rounds++) {
            more = false; auto grow = [&](u32& a, u32 b) { if (b & ~a) { a |= b; more = true; } };
            if (all) for (size_t i = 0; i < n; i++) if (taken[i]) grow(f[i].ret, any_ret);
            for (size_t i = n; i-- > 0;) {
                const Function& x = p.functions[i]; Info& y = f[i]; auto to = [&](u32 t) -> u32 {                     // what must be right in memory or here when control goes to t
                    if (t >= x.start && t < x.end) { auto q = std::lower_bound(x.code.begin(), x.code.end(), t); return q != x.code.end() && *q == t ? y.live[(size_t)(q - x.code.begin())] : (u32)ALL; }
                    u32 r = all ? y.ret : 0; if (auto q = of.find(t); q != of.end()) { if (all) grow(f[q->second].ret, y.ret); r |= f[q->second].li; } return r; };
                for (bool again = true; again;) {
                    again = false; for (size_t k = x.code.size(); k-- > 0;) {
                        const u32 a = x.code[k], w = p.im.w(a), o = f_op(w); const Effect& z = e[i][k]; u32 next = lost(a, w) || stops(p, a, w) ? 0 : k + 1 < x.code.size() && x.code[k + 1] == a + 4 ? y.live[k + 1] : is_jump(w) && jump_always(w) && !(w & 1) ? 0 : to(a + 4), r;
                        if (!is_jump(w) || (w & 1 && o != 19 && jump_target(a, w) == a + 4)) r = z.use | (next & ~z.def);
                        else if (w & 1) {
                            u32 li = 0; if (o != 19) { if (auto q = of.find(jump_target(a, w)); q != of.end()) { if (all) grow(f[q->second].ret, next); li = f[q->second].li; } } else { if (!all) any_ret |= next; li = any_li; }
                            r = z.use | ((li | next) & ~z.def);
                        } else {
                            u32 go = 0; if (o != 19) go = to(jump_target(a, w)); else if (f_xo(w) == 16) go = all ? y.ret : 0; else if (auto q = p.tables.find(a); q != p.tables.end()) { for (u32 t : q->second.targets) go |= to(t); } else go = any_li | (all ? y.ret : 0);
                            if (!jump_always(w)) go |= next; r = z.use | (go & ~z.def);
                        }
                        if (r & ~y.live[k]) { y.live[k] |= r; again = true; }
                    }
                }
                if (!x.code.empty()) grow(y.li, x.code[0] == x.start ? y.live[0] : (u32)ALL);
            }
            if (!all) for (size_t i = 0; i < n; i++) if (taken[i] && p.functions[i].start != p.im.be((size_t)std::max<s64>(0, p.im.off(p.im.entry)))) grow(any_li, f[i].li);
        }
    }
    for (size_t i = 0; i < n; i++) { index[p.functions[i].start] = i; locals += f[i].local; with_li += f[i].li != 0; with_ret += f[i].ret != 0; }
}
u32 Scratch::li_of(u32 start) const { auto q = index.find(start); return q == index.end() ? 0 : f[q->second].li; }

// One instruction of a function that keeps its scratch registers here
S Scratch::rewrite(S s, const Program& p, const Info& y, u32 a, u32 w, u32 next) const {      // next: what is read behind this instruction
    (void)p; if (is_jump(w)) {
        if (w & 1) { if (f_op(w) == 19 || jump_target(a, w) != a + 4) { const u32 li = f_op(w) == 19 ? any_li : li_of(jump_target(a, w)); size_t i = f_op(w) == 19 ? s.find("call(c, m, ") : s.find("f_"); if (i == S::npos) i = s.find("tmx::bad_call("); if (i == S::npos) die("call at %08X: %s", a, s.c_str()); size_t b = s.find(");", i) + 2; s.insert(b, " " + S(so_set ? "l.so = c.so; " : "") + in(next) + noise('l', next) + noise('c', 0)); s.insert(i, out(li | next)); } }
        else if (f_op(w) == 19 && f_xo(w) == 528 && s.find("switch (") == S::npos) { size_t i = s.find("{ call(c, m, "); if (i == S::npos) die("jump at %08X: %s", a, s.c_str()); s.insert(i + 2, out(any_li | y.ret)); }
        else tails(s, y);
    }
    if (size_t i = s.find("tmx::system_call(c, m)"); i != S::npos) s.replace(i, 22, "c.r[11] = l.r11; tmx::system_call(c, m); " + noise('c', ~(u32)R11));
    names(s); return s;
}
// A test (--poison): what nobody may read by this look is overwritten with nonsense, so that a mistake in it changes what the program does. In a function that keeps its registers here, everything in memory is nonsense (at its beginning, and again after each call)
// until out() puts something there, and so are its own variables that were not taken in. A function that works in memory spoils what is not read: at its beginning, before and after calls, and where it leaves
S Scratch::noise(char where, u32 unless) const { const u32 x = ALL & ~unless; return poison && x ? fmt("tmx::poison(%c, 0x%Xu); ", where, x) : S(); }
S Scratch::noise_code() {                                              // other nonsense each time; one that stays 0 would often be right by chance. Bits stay 0 or 1: a copy of the whole condition register holds fields that count beside these
    S s = "namespace tmx {\nTM_INLINE u64 nonsense() { static u64 n; n += 0x9E3779B97F4A7C15ull; return n ^ n >> 29; }\n";
    for (const bool own : { true, false }) { s += own ? "static __declspec(noinline) void poison(Local& l, u32 x) { u64 k = nonsense();" : "static __declspec(noinline) void poison(Ppu& c, u32 x) { u64 k = nonsense();"; for (u32 n = 0; n < 32; n++) if (u32 b = cr_bit(n)) s += fmt(" if (x & 0x%Xu) %c.cr[%u] = k >> %u & 1;", b, own ? 'l' : 'c', n, n + 20);
        for (auto& t : kTokens) s += fmt(" if (x & 0x%Xu) %s = ", t.bit, own ? t.to : t.text) + (t.bit == CA ? "k >> 60 & 1;" : t.bit == F0 ? "u2d(k);" : t.bit & (V0 | V1) ? "_mm_set1_epi64x((s64)k);" : "k;"); s += " }\n"; }
    return s + "}\n";
}
S Scratch::spoil(S s, const Info& y, u32 a, u32 w, u32 next) const {   // one instruction of a function that works in memory
    if (!poison || !is_jump(w)) return s;
    if (f_op(w) == 19 && f_xo(w) == 528) if (const size_t i = s.find("call(c, m, "), k = s.find("(tmx::u32)c.ctr & ~3u", i == S::npos ? 0 : i); i != S::npos && k != S::npos) { s.replace(k, strlen("(tmx::u32)c.ctr & ~3u"), "to"); const size_t at = s.find("{ call(c, m, "); s.insert(at == S::npos ? i : at + 2, "const tmx::u32 to = (tmx::u32)c.ctr & ~3u; "); }      // the jump itself still reads the counter, before the nonsense
    if (w & 1) { if (f_op(w) == 19 || jump_target(a, w) != a + 4) { const u32 li = f_op(w) == 19 ? any_li : li_of(jump_target(a, w)); size_t i = f_op(w) == 19 ? s.find("call(c, m, ") : s.find("f_"); if (i == S::npos) return s; const size_t j = s.find("TMX_SETJMP("), b = s.find(");", j == S::npos ? i : j) + 2; s.insert(b, " " + noise('c', next)); s.insert(i, noise('c', li | next)); } }      // behind setjmp: a longjmp comes back there, too
    else if (size_t i = s.find("call(c, m, "); f_op(w) == 19 && f_xo(w) == 528 && i != S::npos) s.insert(i, noise('c', any_li | y.ret));
    else tails(s, y);
    return s;
}
void Scratch::tails(S& s, const Info& y) const {                       // jumps to other functions, and the end of this one
    for (size_t i = 0; (i = s.find("[[clang::musttail]] return f_", i)) != S::npos;) { const u32 x = li_of((u32)strtoul(s.c_str() + i + 29, nullptr, 16)) | y.ret; const S o = y.local ? out(x) : noise('c', x); s.insert(i, o); i += o.size() + 29; }
    if (const S o = y.local ? out(y.ret) : noise('c', y.ret); !o.empty()) for (size_t i = 0; (i = s.find("return;", i)) != S::npos;) { s.insert(i, o); i += o.size() + 7; }
}
void Scratch::names(S& s) const {
    // What was put in by out() and in() must stay: "c.x = l.x" and "l.x = c.x" are hidden first
    std::vector<S> kept; for (size_t i = 0; i < s.size(); i++) { size_t b = S::npos; if (s.compare(i, 2, "c.") == 0 && (!i || !is_name(s[i - 1])) && (b = s.find(" = l.", i)) != S::npos && b - i < 9) {} else if (s.compare(i, 2, "l.") == 0 && (!i || !is_name(s[i - 1])) && (b = s.find(" = c.", i)) != S::npos && b - i < 9) {} else continue; b = s.find(';', i); kept.push_back(s.substr(i, b - i)); s.replace(i, b - i, fmt("@%zu@", kept.size() - 1)); i = s.find(';', i); }
    for (auto& t : kTokens) for (size_t i = 0; (i = s.find(t.text, i)) != S::npos;) { const size_t end = i + strlen(t.text); if ((i && is_name(s[i - 1])) || (end < s.size() && is_name(s[end]))) { i = end; continue; } s.replace(i, strlen(t.text), t.to); i += strlen(t.to); }
    for (size_t i = 0; (i = s.find("c.cr[", i)) != S::npos; i += 5) if (cr_bit(number(s, i + 5))) s[i] = 'l';
    for (const char* k : { "cmp_s(c, ", "cmp_u(c, ", "cmp_f(c, " }) if (size_t i = s.find(k); i != S::npos && field_bits(number(s, i + 9))) s[i + 6] = 'l';
    for (auto [k, to] : { std::pair{ "rc0(c, ", "rc0(l, " }, { "cr6(c, ", "cr6(l, " }, { "cr6_bounds(c, ", "cr6_bounds(l, " }, { "add_c(c, ", "add_c(l, " }, { "sraw(c, ", "sraw(l, " }, { "srad(c, ", "srad(l, " }, { "get_cr(c)", "get_cr(l, c)" }, { "set_cr(c, ", "set_cr(l, c, " }, { "stcx(c, ", "stcx(l, c, " } }) replace_all(s, k, to);
    for (size_t k = 0; k < kept.size(); k++) replace_all(s, fmt("@%zu@", k), kept[k]);
}
