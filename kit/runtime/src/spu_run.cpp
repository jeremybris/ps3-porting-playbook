// Runs SPU code: translated where the address can be entered, interpreted everywhere else.
#include <tmx/spu.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace tmx {
void spu_load(Spu& c, const SpuProgram* p, u32 at, u32 from, u32 to) {
    u32 bias = p->relocatable ? at : 0, lo = p->lo + bias, hi = p->hi + bias; lo = lo > from ? lo : from; hi = hi < to ? hi : to; if (lo >= hi) return;
    if (bias & 15) spu_bad(c, lo, "a program loaded at an address that is not a multiple of 16");      // the translated code counts on it
    for (u32 k = c.loaded_count; k--;) if (auto& l = c.loaded[k]; l.program != p || l.bias != bias) spu_overwritten(c, k, lo, hi); else if (l.lo <= hi && l.hi >= lo) { lo = lo < l.lo ? lo : l.lo; hi = hi > l.hi ? hi : l.hi; l = c.loaded[--c.loaded_count]; }      // a part of the same program that joins on
    if (c.loaded_count == 16) { u32 old = 0; for (u32 k = 1; k < 16; k++) if (c.loaded[k].used < c.loaded[old].used) old = k; spu_overwritten(c, old, 0, 0x40000); }   // the one not used for longest; interpreted if anybody wants it
    c.loaded[c.loaded_count++] = { p, bias, lo, hi, ++c.clock };
}
// The console jumps to addresses, translated code returns to callers. When the code of a caller is gone its return address means nothing any more:
// the code that stands there now may pass through the same address, and a run that ended there would go on in the middle of the old program.
void spu_overwritten(Spu& c, u32 k, u32 from, u32 to) {
    auto& l = c.loaded[k]; from = from > l.lo ? from : l.lo; to = to < l.hi ? to : l.hi; if (from >= to) return;
    if (from - l.lo >= l.hi - to) { to = l.hi; } else from = l.lo;           // the larger rest stays
    for (SpuUntil* u = c.until; u; u = u->outer) if (u->pc >= from && u->pc < to) u->pc = kNowhere;
    if (to == l.hi) l.hi = from; else l.lo = to; if (l.lo >= l.hi) { l = c.loaded[--c.loaded_count]; }
}
int spu_repair(const SpuProgram& p, u32 k, u8* memory, u32& there) {
    const SpuRepair& r = p.repairs[k]; u8* at = memory + p.guest + r.at; there = (u32)ld32(at); if (there == r.is) return 0; if (there != r.was) return -1; st32(at, r.is); return 1;
}
// TMX_SPU_STEPS=1: where the interpreter had to begin, how often, and how many instructions it did from there, until translated code could go on. For natives.txt (`entry`) and for the translator; spu_steps_report writes it at the end of the log
struct Step { std::atomic<u64> key, times, count; }; static Step steps[4096]; static const bool steps_on = [] { const char* e = getenv("TMX_SPU_STEPS"); return e && *e == '1'; }();
static Step* step_at(Spu& c, u32 pc) {
    u32 k = c.loaded_count; for (u32 i = 0; i < c.loaded_count; i++) if (pc >= c.loaded[i].lo && pc < c.loaded[i].hi) { k = i; break; } const SpuProgram* p = k < c.loaded_count ? c.loaded[k].program : nullptr; const u64 key = (u64)(uintptr_t)p >> 3 << 18 | ((p ? pc - c.loaded[k].bias : pc) & 0x3FFFF);
    for (u32 i = (u32)((key ^ key >> 21) * 0x9E3779B1u >> 7) & 4095, n = 0; n < 64; i = (i + 1) & 4095, n++) { u64 was = 0; if (steps[i].key == key + 1 || steps[i].key.compare_exchange_strong(was, key + 1) || was == key + 1) return &steps[i]; } return nullptr;
}
void spu_steps_report(FILE* f) {
    if (!steps_on) return; std::vector<const Step*> v; for (auto& s : steps) if (s.key) v.push_back(&s); std::sort(v.begin(), v.end(), [](auto a, auto b) { return a->count > b->count; });
    fprintf(f, "  interpreted SPU code: program, address as it was linked, times begun, instructions\n"); for (size_t i = 0; i < v.size() && i < 200; i++) { const u64 k = v[i]->key - 1; const SpuProgram* p = (const SpuProgram*)(uintptr_t)(k >> 18 << 3); fprintf(f, "  step %-28s %05X %10llu %12llu\n", p ? p->name : "-", (u32)(k & 0x3FFFF), (unsigned long long)v[i]->times.load(), (unsigned long long)v[i]->count.load()); }
}
bool (*spu_recognise)(Spu& c, const u8* ls, u32 pc);                      // spu_threads.cpp: is this code of a program that is known, although nobody saw it come? Then it counts as loaded
bool (*spu_moved)(Spu& c, const u8* ls, u32 pc);                          // spu_threads.cpp: a job begins; does another program stand there than the one that is known? Then what is loaded has been put right
// Code that a program writes for itself: eight or more loads and stores of fixed places in a row (lqa, stqa), as a handler of interrupts makes them to save and bring back most registers, at an address that belongs to no program. Done in one go,
// with the branch back behind them (bi without a change of the interrupts); each word is read when its turn comes, as spu_step does. It ends where a known program begins and where a caller waits. pc: nothing was done
bool spu_moves_at_once = true;                                          // tests
static u32 moves_at_once(Spu& c, u8* ls, u32 pc) {
    auto move = [&](u32 at) { const u32 op = (u32)ld32(ls + at) >> 23; return op == 0x61 || op == 0x41; }; if (!spu_moves_at_once || c.int_enabled || pc > 0x40000 - 32) return pc; for (u32 k = 0; k < 8; k++) if (!move(pc + 4 * k)) return pc;
    u32 end = 0x40000; for (u32 k = 0; k < c.loaded_count; k++) { const auto& l = c.loaded[k]; if (pc >= l.lo && pc < l.hi) return pc; if (l.lo > pc && l.lo < end) end = l.lo; } for (SpuUntil* u = c.until; u; u = u->outer) if (u->pc > pc && u->pc < end) end = u->pc;
    const u32 from = pc; for (; pc < end && move(pc); pc += 4) { const u32 w = (u32)ld32(ls + pc), at = (u32)((s32)(s16)(w >> 7) * 4); if (w >> 23 == 0x61) c.r[w & 127] = spu::lqa(ls, at); else spu::stqa(ls, c.r[w & 127], at); }
    c.interpreted += (pc - from) / 4; c.interpreted_at = pc - 4; if (pc < end) if (const u32 w = (u32)ld32(ls + pc); (w & 0xFFFFC07F) == 0x35000000) { c.interpreted++; c.interpreted_at = pc; return spu::go(c.r[w >> 7 & 127]); } return pc & 0x3FFFC;
}
u32 spu_run(Spu& c, u8* ls, u32 pc, u32 until) {
    u32 bias = c.bias, depth = c.depth; c.depth = 0; SpuUntil here{ until, c.until }; c.until = &here; Step* step = nullptr; bool strange = false;      // strange: the interpreter is at work already
    // A nested run also ends where an outer one does: the callers in between see an address that is not theirs and return too
    auto ends = [&] { for (SpuUntil* u = c.until; u; u = u->outer) if (pc == u->pc) return true; return pc == kSpuExit; };
    while (!ends()) {
        SpuFn* f = nullptr; pc &= 0x3FFFC; const SpuProgram* p = nullptr;
        for (u32 k = 0; k < c.loaded_count && !f; k++) if (pc >= c.loaded[k].lo && pc < c.loaded[k].hi && (f = spu_find(*c.loaded[k].program, c.loaded[k].bias, pc))) { c.bias = c.loaded[k].bias; c.loaded[k].used = ++c.clock; if (pc == c.loaded[k].program->entry + c.bias) p = c.loaded[k].program; }
        if (p && p->kind == 1 && spu_moved && spu_moved(c, ls, pc)) continue;
        if (p && p->kind == 1 && spu_natives) if (SpuNative* n = spu_natives(*p); n && n(c, ls)) { pc = spu::go(c.r[0]); continue; }    // a job at its beginning, done by effects_*.cpp
        if (!f && !strange) if (const u32 on = moves_at_once(c, ls, pc); on != pc) { pc = on; continue; }
        if (!f && !strange && spu_recognise && spu_recognise(c, ls, pc)) { strange = true; continue; } strange = !f;
        if (!f) { c.interpreted++; c.interpreted_at = pc; if (steps_on) { if (!step && (step = step_at(c, pc))) step->times++; if (step) step->count++; } } else step = nullptr;
        pc = f ? f(c, ls, pc) : spu_step(c, ls, pc); if (pc == kUnwind) { if (here.outer) break; pc = c.resume; continue; } if (!f && c.int_enabled) pc = spu_interrupt(c, pc, true);
    }
    c.until = here.outer; c.bias = bias; c.depth = depth; return pc;
}
u32 spu_interrupt(Spu& c, u32 next, bool window) { if (!c.int_enabled || !spu_event_due(c, window)) return next; c.srr0 = next; c.int_enabled = false; return 0; }
#ifdef TMX_SPU_COUNT
thread_local u32 spu_count_why; SpuSite* spu_sites; SpuHit* spu_hits; SpuSize* spu_sizes;                                                          // the register that was not as expected, and what about it
#define NO(k) { spu_count_why = n.r << 4 | k; return false; }
#else
#define NO(k) return false;
#endif
bool spu::holds_all(const V* r, const Need* need, u32 count) {
    for (u32 i = 0; i < count; i++) {
        const Need& n = need[i]; V x = r[n.r]; if (!_mm_testz_si128(x, quad(n.kz[1], n.kz[0])) || !_mm_testc_si128(x, quad(n.ko[1], n.ko[0]))) NO(1)
        if (n.lane && !same(x, n.lane == 4 ? _mm_srai_epi32(x, 31) : n.lane == 2 ? _mm_srai_epi16(x, 15) : _mm_cmpgt_epi8(zero(), x))) NO(2)
        if (n.canon && !same(x, vi(_mm_and_ps(vf(x), _mm_cmpneq_ps(vf(x), _mm_setzero_ps()))))) NO(3)   // NaN patterns are unequal to 0 and stay
        if (n.e < 200 && any(_mm_cmpgt_epi32(size(x), i32((u32)((n.e + 127) << 23) - 1)))) NO(4)
    }
    return true;
}
u32 spu_odd(Spu& c, u8* ls, u32 pc) { c.interpreted++; c.interpreted_at = pc; pc = spu_step(c, ls, pc); return c.int_enabled && pc < 0x40000 ? spu_interrupt(c, pc, true) : pc; }
// A call to an address its own program cannot enter: another program, or code nobody translated
u32 spu_call_outside(Spu& c, u8* ls, u32 pc, u32 back) {
    // Programs also call what never returns: SPURS and its modules hand the SPU to each other that way. Those runs would pile up, so at some point the
    // outermost one takes over; whoever does return then enters its caller at the return address.
    if (c.depth >= kSpuDepth || c.nested >= kSpuNested) { c.resume = pc; return kUnwind; }
    u32 depth = c.depth; c.nested++; u32 n = spu_run(c, ls, pc, back); c.nested--; c.depth = depth; return n;
}
}
