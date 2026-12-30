// Raw SPUs: the PPU works them by hand, through registers. The registers are reached as translated code does it (device_load, device_store), loads go as games do them: pieces of at most 4000 bytes, each waited for.
// The two SPU programs are C++ functions behind the entry of a "translated program", as in spu.cpp; their images lie at a fixed place in main memory. What is not written has to stop the program: rawstops starts this program itself for each such case.
#include <tmx/spu.h>
#include "test.h"
#include <thread>
#undef A
constexpr u32 IMAGE = 0x1F000000, BYTES = 0x5000, OTHER = IMAGE + 0x10000, PARAMETERS = 0x5000, RAW = 0xE0000000;                     // the first image goes to local store 60, its parameters lie in what counts as code
static std::function<void(Spu&, u8*)> first_body, second_body; static std::atomic<u32> begun;
static u32 enter_first(Spu& c, u8* ls, u32) { begun++; first_body(c, ls); return kSpuExit; }
static u32 enter_second(Spu& c, u8* ls, u32) { begun++; second_body(c, ls); return kSpuExit; }
static SpuFn* const kFirst[(BYTES + 0x60 - 0x90) / 4] = { enter_first }; static SpuFn* const kSecond[0x400] = { enter_second }; static const u32 kRuns1[][2] = { { 0x90, 0x4800 }, { 0x4900, BYTES + 0x60 } }, kRuns2[][2] = { { 0x90, 0x1090 } };
extern SpuProgram raw_first, raw_second; SpuProgram raw_first{ "rawpart", 0, 0x90, BYTES + 0x60, 0x90, false, IMAGE, BYTES, kFirst, 0x30, 2, kRuns1 }, raw_second{ "rawother", 0, 0x90, 0x1090, 0x90, false, OTHER, 0x1030, kSecond, 0x30, 1, kRuns2 };
extern SpuProgram apart;                                               // spu.cpp: a program in two segments
namespace tmx::rt { extern u32 raw_wait; void failures_start(); }
void spu_images(); void run_group(Ppu& c, u32 n, std::function<void(Spu&, u8*, u32)> f, std::function<void()> meanwhile);      // spu.cpp
static u32 in(Spu& c, u32 k) { c.at = 0x1230; return spu_read_channel(c, c.ls, k); }
static void out(Spu& c, u32 k, u32 x) { c.at = 0x1234; spu_write_channel(c, c.ls, k, x); }
static void mfc(Spu& c, u32 op, u32 lsa, u32 ea, u32 size) { out(c, 16, lsa); out(c, 17, 0); out(c, 18, ea); out(c, 19, size); out(c, 20, 0); out(c, 21, op); }
static void reg(Ppu& c, u32 n, u32 o, u32 x) { device_store(c, g, RAW + n * 0x100000 + o, x, 4); }
static u32 reg(Ppu& c, u32 n, u32 o) { u64 x = device_load(c, g, RAW + n * 0x100000 + o, 4); CHECK(!(x >> 32)); return (u32)x; }
static void piece(Ppu& c, u32 n, u32 to, u32 from, u32 size) { reg(c, n, 0x43004, to); reg(c, n, 0x43008, 0); reg(c, n, 0x4300C, from); reg(c, n, 0x43010, size << 16); reg(c, n, 0x43014, 0x40); CHECK(!(reg(c, n, 0x43014) & 3)); reg(c, n, 0x4321C, 1); CHECK(reg(c, n, 0x4322C) == 1); }
static void load(Ppu& c, u32 n, u32 from, u32 size) { for (u32 to = 0x60; size;) { u32 k = std::min(size, 0x4000u); piece(c, n, to, from, k); to += k; from += k; size -= k; } }
static void start(Ppu& c, u32 n) { reg(c, n, 0x44034, 0x90); reg(c, n, 0x4401C, 1); }
static void halt(Ppu& c, u32 n) { reg(c, n, 0x4401C, 0); }
static void wait_for(std::atomic<u32>& x, u32 want) { u64 t = micros(); while (x != want) { if (micros() - t > 5000000) { CHECK(!"waited in vain for an SPU"); return; } SwitchToThread(); } }
static void images() { spu_images(); CHECK(commit(IMAGE, 0x20000)); u32 x = 7; for (u32 i = 0; i < 0x12000; i += 4) { x = x * 69069 + 1; st32(g + IMAGE + i, x); } }
static u32 make(Ppu& c) { u32 p = mem(16); st32(g + p, 99); CHECK(!S(160, p, 0)); return rd(p); }
static void parameters(u32 line, u32 answer, u32 factor) { u32 p = IMAGE + PARAMETERS - 0x60; st32(g + p, line); st32(g + p + 4, answer); st32(g + p + 8, factor); }      // as a game writes them: into the image, before it is loaded
static void body_of_first(Spu& c, u8* ls) {                                // waits for a word, then answers every change of a line in main memory
    CHECK(!memcmp(ls + 0x60, g + IMAGE, BYTES)); CHECK(ls == g + RAW); CHECK(c.loaded_count == 1 && c.loaded[0].program == &raw_first && c.loaded[0].lo == 0x90 && c.loaded[0].hi == BYTES + 0x60); CHECK(!c.int_enabled && !c.interpreted && !in(c, 11));
    u32 line = (u32)ld32(ls + PARAMETERS), answer = (u32)ld32(ls + PARAMETERS + 4), factor = (u32)ld32(ls + PARAMETERS + 8); CHECK(in(c, 29) == line + factor); out(c, 1, 0x400);
    for (u32 last = 0;;) {
        for (;;) { mfc(c, 0xD0, 0x8000, line, 128); in(c, 27); if (ld32(ls + 0x8000) != last) break; CHECK(in(c, 0) == 0x400); out(c, 2, 0x400); }
        last = (u32)ld32(ls + 0x8000); st32(ls + 0x8080, last * factor); mfc(c, 0x20, 0x8080, answer, 4);
    }
}
static void talk(Ppu& c, u32 line, u32 answer, u32 factor, u32 from, u32 to) {      // every second change is a plain store, which the SPU sees a little later
    u64 plain = 0, sure = 0;
    for (u32 i = from; i < to; i++) {
        if (i % 16 == 0) Sleep(1); u64 t = micros(); if (i & 1) st32(g + line, i); else { do reserve32(c, g, line); while ((stcx(c, g, line, i, 4), !c.cr[2])); if (line_sleepers) line_changed(line, 4); }
        while (*(volatile u32*)(g + answer) != _byteswap_ulong(i * factor)) { if (micros() - t > 3000000) { CHECK(!"no answer through the watched line"); return; } _mm_pause(); } (i & 1 ? plain : sure) += micros() - t;
    }
    printf("  a raw SPU answers through a watched line: %.1f us after a conditional store, %.1f after a plain one\n", 2. * sure / (to - from), 2. * plain / (to - from));
}
static void raw_spu(Ppu& c) {
    images(); u32 p = mem(16); raw_spus = 0; CHECK(S(160, p, 0) == EAGAIN_); CHECK(!S(169, 6, 2)); CHECK(!S(169, 6, 0)); CHECK(S(169, 7, 5) == EINVAL_); CHECK(S(160, 0, 0) == EFAULT_);
    { const u32 nothing = mem(16); st32(g + nothing, 0); CHECK(!S(160, p, nothing)); CHECK(rd(p) == 0); } CHECK(make(c) == 1); CHECK(S(160, p, 0) == EAGAIN_); CHECK(!S(161, 0)); CHECK(S(161, 0) == ESRCH_); CHECK(S(161, 5) == ESRCH_); CHECK(!readable(RAW, 4)); CHECK(make(c) == 0); CHECK(!readable(RAW + 0x40000, 4)); CHECK(!readable(RAW + 0x43000, 4));
    memset(g + RAW, 0xA5, 0x40000); halt(c, 0); CHECK(!S(161, 0)); CHECK(make(c) == 0); u8 any = 0; for (u32 i = 0; i < 0x40000; i++) any |= g[RAW + i]; CHECK(!any);      // new memory; a stop before the first start is nothing special
    u32 line = mem(128), answer = mem(128); first_body = body_of_first; begun = 0; parameters(line, answer, 3); load(c, 0, IMAGE, BYTES); CHECK(!memcmp(g + RAW + 0x60, g + IMAGE, BYTES)); for (u32 i = 0; i < 0x60; i++) any |= g[RAW + i] | g[RAW + 0x60 + BYTES + i]; CHECK(!any);
    reg(c, 0, 0x4400C, line + 3); CHECK(!begun); start(c, 0); talk(c, line, answer, 3, 1, 200); CHECK(begun == 1); CHECK(S(161, 0) == EBUSY_);      // the word came before the start
    Sleep(5); CHECK(line_sleepers == 1); u64 t = micros(); halt(c, 0); CHECK(micros() - t < 1000000); CHECK(!line_sleepers); st32(g + line, 7777); Sleep(5); CHECK(rd(answer) == 199 * 3);      // stopped while it waited for the line
    // again with other parameters and two words, of which the second is left; then it is started without a new load
    u32 line2 = mem(128), answer2 = mem(128); parameters(line2, answer2, 5); load(c, 0, IMAGE, BYTES); start(c, 0); reg(c, 0, 0x4400C, line2 + 5); reg(c, 0, 0x4400C, line2 + 5); talk(c, line2, answer2, 5, 1, 40); halt(c, 0); st32(g + line2, 0); start(c, 0); talk(c, line2, answer2, 5, 50, 90); CHECK(begun == 3); halt(c, 0);
    // another program over the first: what the first left behind must not be looked for, its host stack is gone. It ends by itself
    std::atomic<u32> step{ 0 }; second_body = [&](Spu& c, u8* ls) { CHECK(c.loaded[c.loaded_count - 1].program == &raw_second); CHECK(!memcmp(ls + 0x90, g + OTHER + 0x30, 0x1000)); step = 1; CHECK(in(c, 29) == 4); out(c, 28, 11); step = 3; CHECK(spu_stop(c, ls, 0x102, 0x300) == kSpuExit); };
    piece(c, 0, 0x60, OTHER, 0x1030); start(c, 0); wait_for(step, 1); reg(c, 0, 0x4400C, 4); wait_for(step, 3); for (int i = 0; i < 2000 && S(161, 0) == EBUSY_; i++) Sleep(1); CHECK(make(c) == 0);
    // a second word for the PPU, which cannot take the first: the SPU waits as on the console, and can be stopped
    second_body = [&](Spu& c, u8*) { CHECK(spu_channel_count(c, c.ls, 28) == (step == 4)); out(c, 28, 12); step = step + 1; };
    step = 4; piece(c, 0, 0x60, OTHER, 0x1030); start(c, 0); wait_for(step, 5); halt(c, 0); begun = 0; start(c, 0); wait_for(begun, 1); Sleep(20); CHECK(step == 5); halt(c, 0); CHECK(step == 5);
    // the other way to wait for copies: the question for all tags, then until no copy waits (the sign bit)
    piece(c, 0, 0x60, OTHER, 0x1030); reg(c, 0, 0x4321C, 1); reg(c, 0, 0x43204, 2); CHECK((s32)reg(c, 0, 0x43104) < 0); CHECK((reg(c, 0, 0x43104) & 0xFFFF) == 8); CHECK(reg(c, 0, 0x4322C) == 1);
    // five words into a mailbox of four: the last place gets the last one
    u32 got[4]{}; second_body = [&](Spu& c, u8*) { for (u32& x : got) x = in(c, 29); CHECK(!spu_channel_count(c, c.ls, 29)); step = 20; in(c, 29); }; for (u32 i = 1; i < 6; i++) reg(c, 0, 0x4400C, i); start(c, 0); wait_for(step, 20); CHECK(got[0] == 1 && got[1] == 2 && got[2] == 3 && got[3] == 5); halt(c, 0);
    // code that a plain store has changed is no longer believed to be the program's, the rest is
    load(c, 0, IMAGE, BYTES); st32(g + RAW + 0x5058, 1); first_body = [&](Spu& c, u8*) { u32 k = 0; while (k < c.loaded_count && c.loaded[k].program != &raw_first) k++; CHECK(k < c.loaded_count && c.loaded[k].lo == 0x90 && c.loaded[k].hi == 0x5058); step = 30; }; start(c, 0); wait_for(step, 30); halt(c, 0);
    // each segment of a program is compared with its own place in the file
    second_body = [&](Spu& c, u8*) { u32 bytes = 0; for (u32 k = 0; k < c.loaded_count; k++) if (c.loaded[k].program == &apart) bytes += c.loaded[k].hi - c.loaded[k].lo; CHECK(bytes == 0x600); step = 40; }; piece(c, 0, 0x60, OTHER, 0x1030); for (u32 k = 0; k < 2; k++) piece(c, 0, apart.parts[k].at, apart.guest + apart.parts[k].file, apart.parts[k].bytes); start(c, 0); wait_for(step, 40); halt(c, 0);
    CHECK(!S(161, 0)); CHECK(!S(161, 1));
}
// Local store of a raw SPU is main memory: other SPUs, of a group and raw ones, copy into it and out of it; who watches a line there wakes
static void raw_reach(Ppu& c) {
    images(); raw_spus = 2; CHECK(make(c) == 0); CHECK(make(c) == 1); std::atomic<u32> step{ 0 }; const u32 HERE = RAW + 0x7A00;
    first_body = [&](Spu& c, u8* ls) {
        out(c, 1, 0x400); for (u32 i = 1; i <= 100; i++) { for (;;) { mfc(c, 0xD0, 0x9000, HERE, 128); in(c, 27); if (ld32(ls + 0x9000) == i) break; in(c, 0); out(c, 2, 0x400); } CHECK(ld32(ls + 0x7A00) == i && ld32(ls + 0x7A0C) == i * 7); step = i; }      // it comes from outside, into its own memory
        for (u32 i = 0; i < 128; i++) ls[0xA000 + i] = 0; mfc(c, 0x40, 0xA000, HERE, 128); CHECK(!memcmp(ls + 0xA000, ls + 0x7A00, 128)); mfc(c, 0x20, 0xA000, RAW + 0xB000, 128); CHECK(!memcmp(ls + 0xB000, ls + 0x7A00, 128)); step = 1000; };      // and by that address it reaches itself
    load(c, 0, IMAGE, BYTES); start(c, 0); run_group(c, 1, [&](Spu& c, u8* ls, u32) { for (u32 i = 1; i <= 50; i++) { st32(ls + 0x5000, i); st32(ls + 0x500C, i * 7); mfc(c, 0x20, 0x5000, HERE, 16); wait_for(step, i); } mfc(c, 0x40, 0x6000, RAW + 0x100, 0x1000); CHECK(!memcmp(ls + 0x6000, g + IMAGE + 0xA0, 0x1000)); }, {});
    second_body = [&](Spu& c, u8* ls) {
        CHECK(ls == g + RAW + 0x100000); for (u32 i = 51; i <= 100; i++) { st32(ls + 0x5000, i); st32(ls + 0x500C, i * 7); mfc(c, 0x20, 0x5000, HERE, 16); while (step != i && step != 1000) _mm_pause(); }
        CHECK(c.loaded_count == 1 && c.loaded[0].hi == 0x1090); mfc(c, 0x40, 0xF90, RAW + 0x7A00, 128); CHECK(c.loaded_count == 1 && c.loaded[0].lo == 0x90 && c.loaded[0].hi == 0xF90); wait_for(step, 1000); step = 2000; };      // over its own code, out of another's memory
    piece(c, 1, 0x60, OTHER, 0x1030); start(c, 1); wait_for(step, 2000); for (u32 n = 0; n < 2; n++) { halt(c, n); CHECK(!S(161, n)); }
}
static void raw_restart(Ppu& c) {                                         // stopped again and again while it waits for a word, a line, the clock or a signal, or gives one command after the other
    images(); raw_spus = 1; CHECK(make(c) == 0); u32 line = mem(128); std::atomic<u32> what{ 0 }; u64 worst = 0;
    second_body = [&](Spu& c, u8*) {
        u32 k = what; CHECK(!in(c, 11)); if (k == 0) in(c, 29); if (k == 1) for (;;) { mfc(c, 0xD0, 0x8000, line, 128); in(c, 27); } if (k == 2) { out(c, 1, 0x400); mfc(c, 0xD0, 0x8000, line, 128); in(c, 27); in(c, 0); CHECK(!"woken without a reason"); }
        if (k == 3) { out(c, 1, 0x20); out(c, 7, 0x7FFFFFFF); in(c, 0); } if (k == 4) in(c, 3); };
    for (u32 i = 0; i < 400; i++) { what = i % 5; piece(c, 0, 0x60, IMAGE, 0x1030); piece(c, 0, 0x60, OTHER, 0x1030); u32 was = begun; start(c, 0); if (i % 3) wait_for(begun, was + 1); if (i % 7 == 0) Sleep(1); u64 t = micros(); halt(c, 0); worst = std::max(worst, micros() - t); }
    printf("  the longest of 400 stops took %llu us\n", worst); CHECK(worst < 2000000); CHECK(!line_sleepers); CHECK(!S(161, 0));
}
// The SPU watches a word of its local store that the PPU writes with a plain store: told of it, it comes at once; not told, it comes all the same; meanwhile it sleeps; and it can be stopped there
static void raw_word(Ppu& c) {
    images(); raw_spus = 1; CHECK(make(c) == 0); constexpr u32 AT = 0x6000, WORD = RAW + AT; static std::atomic<u64> seen, used; static std::atomic<bool> last; seen = 0; last = false;
    second_body = [](Spu&, u8* ls) { for (u32 was = 0; !last;) { u64 a = 0, b = 0; QueryThreadCycleTime(GetCurrentThread(), &a); spu_wait_word(AT, was); QueryThreadCycleTime(GetCurrentThread(), &b); used = b - a; CHECK((u32)ld32(ls + AT) != was); was = (u32)ld32(ls + AT); seen = was; } };
    auto begin = [&] { st32(g + WORD, 0); seen = 0; piece(c, 0, 0x60, IMAGE, 0x1030); piece(c, 0, 0x60, OTHER, 0x1030); start(c, 0); };
    auto comes = [&](u32 x) { u64 t = micros(); while (seen != x) { if (micros() - t > 3000000) { CHECK(!"the SPU did not see the word"); break; } _mm_pause(); } return micros() - t; };
    begin(); std::vector<u64> told, untold; for (u32 i = 1; i <= 60; i++) { Sleep(3); st32(g + WORD, i); if (i & 1) spu_word_written(WORD); (i & 1 ? told : untold).push_back(comes(i)); }
    std::sort(told.begin(), told.end()); std::sort(untold.begin(), untold.end()); printf("  a word that the PPU has written: told %llu us, not told %llu us\n", told[15], untold[15]); CHECK(told[15] < 300); CHECK(untold[15] < 5000);
    { Sleep(5); u64 t = __rdtsc(); Sleep(200); st32(g + WORD, 100); spu_word_written(WORD); comes(100); t = __rdtsc() - t; Sleep(5); printf("  the wait for it kept a processor busy for %.1f %% of the time\n", 100.0 * used / t); CHECK(used < t / 5); }
    spu_word_written(RAW - 4); spu_word_written(RAW + 0x100000 + AT); spu_word_written(0x1000);                 // nobody there: nothing happens
    { Sleep(20); u64 t = micros(); halt(c, 0); CHECK(micros() - t < 1000000); }                                 // stopped while it waits
    { u32 was = begun; begin(); wait_for(begun, was + 1); Sleep(20); } last = true; st32(g + WORD, 7); spu_word_written(WORD); comes(7); halt(c, 0); CHECK(!S(161, 0));
}
// The SPU asks something through its interrupt mailbox, the PPU's thread for interrupts answers with signal 2, 2000 times; then words of the SPU that nobody answers, one behind the other; and the plain mailbox to the PPU
static std::atomic<u32> int_runs, int_sum, int_back; static u32 int_word;
static u64 on_interrupt(Ppu& c, u8*) {
    CHECK(c.r[3] == 0x77 && c.r[4] == 0x500000005ull); u32 x = 0; CHECK(!S(153, 0, 2, 1)); CHECK(!S(163, 0, int_word)); x = rd(int_word); int_sum += x; if (x < 0x10000) reg(c, 0, 0x5C00C, x * 2); CHECK(!S(153, 0, 2, 1)); int_runs++;      // taken back once more after the answer, when the next word may be there already
    S(88); int_back++; return 0;
}
static void raw_interrupts(Ppu& c) {
    images(); raw_spus = 2; CHECK(make(c) == 0); u32 p = mem(64); int_word = mem(16); int_runs = int_sum = int_back = 0; begun = 0; const u32 N = 2000; static std::atomic<bool> go_on; go_on = false;
    second_body = [N](Spu& c, u8* ls) {
        CHECK(spu_channel_count(c, ls, 30) == 1); for (u32 i = 1; i <= N; i++) { out(c, 30, i); CHECK(in(c, 4) == i * 2); }
        out(c, 28, 0x5A); while (!go_on) SwitchToThread(); for (u32 i = 0; i < 100; i++) out(c, 30, 0x10000); out(c, 28, 0x5B); in(c, 29);
    };
    CHECK(S(150, 1, 2, 0, p) == ESRCH_); CHECK(S(150, 0, 1, 0, p) == EINVAL_); CHECK(!S(150, 0, 2, 0xFFFFFFFE, p)); const u32 tag = rd(p); st32(g + p + 8, 0); CHECK(!L(sys_ppu_thread_create, p + 8, native_descriptor(on_interrupt), 0, 500, 0x4000, 2, str("answers"))); const u32 thread = (u32)ld64(g + p + 8);
    CHECK(S(84, p + 16, tag + 0x100, thread, 0x77, 5) == ESRCH_); CHECK(S(84, p + 16, tag, thread + 1000, 0x77, 5) == ESRCH_); CHECK(!S(84, p + 16, tag, thread, 0x77, 0x500000005ull)); CHECK(S(84, p + 16, tag, thread, 0x77, 5) == ESTAT_);
    CHECK((reg(c, 0, 0x44014) & 0xFFFFFF) == 0x400); reg(c, 0, 0x4400C, 1); CHECK((reg(c, 0, 0x44014) & 0xFF00) == 0x300);
    piece(c, 0, 0x60, OTHER, 0x1030); start(c, 0); wait_for(begun, 1); Sleep(20); CHECK(!int_runs); CHECK(!S(154, 0, 2, p + 24) && ld64(g + p + 24) == 1); CHECK((reg(c, 0, 0x44014) >> 16 & 0xFF) == 1); CHECK(!S(153, 0, 2, 1)); CHECK(!S(154, 0, 2, p + 24) && ld64(g + p + 24) == 1);      // nobody listens yet, and a word that lies there cannot be taken back
    CHECK(!S(151, 0, 2, 1)); CHECK(!S(152, 0, 2, p + 24) && ld64(g + p + 24) == 1); u64 t = micros(); while (!(reg(c, 0, 0x44014) & 1) && micros() - t < 5000000) SwitchToThread(); CHECK(int_runs == N && int_sum == N * (N + 1) / 2); CHECK(reg(c, 0, 0x44004) == 0x5A); CHECK(!(reg(c, 0, 0x44014) & 1)); printf("  an interrupt of a raw SPU is answered in %.1f us\n", (micros() - t) / (double)N);
    int_runs = int_sum = 0; go_on = true; t = micros(); while (!(reg(c, 0, 0x44014) & 1) && micros() - t < 5000000) SwitchToThread(); CHECK(reg(c, 0, 0x44004) == 0x5B); t = micros(); while (int_runs != 100 && micros() - t < 1000000) Sleep(1); CHECK(int_runs == 100 && int_sum == 0x640000); CHECK(!int_back);
    halt(c, 0); CHECK(!S(161, 0)); CHECK(make(c) == 0); CHECK(!S(152, 0, 2, p + 24) && !ld64(g + p + 24)); CHECK(!S(161, 0));
}
// Words for the PPU, taken without a look at the state first: each of them comes, in their order, also when the PPU looks at the very moment the SPU writes
static void raw_mail(Ppu& c) {
    images(); raw_spus = 1; CHECK(make(c) == 0); begun = 0; const u32 N = 4000, BASE = 0x01000000; second_body = [N, BASE](Spu& c, u8*) { for (u32 i = 1; i <= N; i++) { out(c, 28, BASE + i); for (volatile u32 k = 0; k < i % 400; k = k + 1) ; } in(c, 29); };
    while (reg(c, 0, 0x44014) & 1) reg(c, 0, 0x44004); piece(c, 0, 0x60, OTHER, 0x1030); start(c, 0); u32 last = 0, lost = 0; const u64 t = micros(); while (last < N && micros() - t < 8000000) { const u32 x = reg(c, 0, 0x44004); if (x > BASE + last && x <= BASE + N) { lost += x - BASE - last - 1; last = x - BASE; } }      // an empty mailbox gives its last word again, at first one of an earlier test
    CHECK(last == N); CHECK(!lost); halt(c, 0); CHECK(!S(161, 0));
}
struct Case { const char *name, *words; std::function<void(Ppu&)> f; };
static std::vector<Case> cases() {
    auto spu = [](std::function<void(Spu&, u8*)> f) { return [f](Ppu& c) { second_body = f; piece(c, 0, 0x60, OTHER, 0x1030); start(c, 0); Sleep(4000); }; };
    auto copy_ = [](u32 lsa, u32 eah, u32 eal, u32 size, u32 op = 0x40) { return [=](Ppu& c) { reg(c, 0, 0x43004, lsa); reg(c, 0, 0x43008, eah); reg(c, 0, 0x4300C, eal); reg(c, 0, 0x43010, size); reg(c, 0, 0x43014, op); }; };
    auto running = [](std::function<void(Ppu&)> f) { return [f](Ppu& c) { second_body = [](Spu& c, u8*) { in(c, 29); }; piece(c, 0, 0x60, OTHER, 0x1030); start(c, 0); f(c); }; };
    auto load_ = [](u32 o) { return [o](Ppu& c) { reg(c, 0, o); }; }; auto store_ = [](u32 o, u32 x) { return [o, x](Ppu& c) { reg(c, 0, o, x); }; };
    return {
        // registers that nobody has written, and accesses that are none
        { "status", "raw SPU 0: load from register 44024, status, which is not written yet", load_(0x44024) },
        { "npc", "raw SPU 0: load from register 44034, address of the next instruction", load_(0x44034) },
        { "question", "raw SPU 0: store of 7 to register 43204, kind of question about tags, which is not", store_(0x43204, 7) },
        { "nowhere", "raw SPU 0: store of 7 to register 43018, a register without a name here", store_(0x43018, 7) },
        { "wide", "store of 8 bytes at register 4400C of raw SPU 0, mailbox to the SPU: only words", [](Ppu& c) { device_store(c, g, RAW + 0x4400C, 1, 8); } },
        { "narrow", "load of 2 bytes at register 43014 of raw SPU 0", [](Ppu& c) { device_load(c, g, RAW + 0x43014, 2); } },
        { "unmade", "store at E0144034: raw SPU 1 was not made", [](Ppu& c) { reg(c, 1, 0x44034, 0x90); } },
        { "sixth", "store at E0544034, which is no register of a raw SPU", [](Ppu& c) { reg(c, 5, 0x44034, 0x90); } },
        { "memory", "load at D0044034, which is no register", [](Ppu& c) { device_load(c, g, 0xD0044034, 4); } },
        { "store", "store at E0001000, which is no register", store_(0x1000, 1) },
        { "forgotten", "write to guest address E004400C, which has no memory", [](Ppu&) { st32(g + RAW + 0x4400C, 1); } },      // an instruction that the list of patches does not have
        // copies
        { "put", "raw SPU 0: copy command 20, of which only 40", copy_(0x60, 0, IMAGE, 0x100000, 0x20) },
        { "large", "raw SPU 0: copy of 4010 bytes from 0_1F000000 to 60 with tag 0, which cannot be", copy_(0x60, 0, IMAGE, 0x40100000) },
        { "odd", "copy of 18 bytes", copy_(0x60, 0, IMAGE, 0x180000) }, { "nothing", "copy of 0 bytes", copy_(0x60, 0, IMAGE, 0) },
        { "beside", "copy of 20 bytes from 0_1F000000 to 68", copy_(0x68, 0, IMAGE, 0x200000) }, { "beside2", "copy of 20 bytes from 0_1F000008 to 60", copy_(0x60, 0, IMAGE + 8, 0x200000) },
        { "end", "copy of 20 bytes from 0_1F000000 to 3FFF0", copy_(0x3FFF0, 0, IMAGE, 0x200000) }, { "far", "copy of 20 bytes from 0_1F000000 to 40000", copy_(0x40000, 0, IMAGE, 0x200000) },
        { "high", "copy of 20 bytes from 1_1F000000 to 60", copy_(0x60, 1, IMAGE, 0x200000) }, { "tag", "to 60 with tag 20, which cannot be", copy_(0x60, 0, IMAGE, 0x200020) }, { "empty", "copy of 20 bytes from 0_7FF00000", copy_(0x60, 0, 0x7FF00000, 0x200000) },
        { "running", "raw SPU 0: a copy by the PPU while the SPU runs", running(copy_(0x60, 0, IMAGE, 0x200000)) },
        // start and stop
        { "twice", "raw SPU 0 is started while it runs", running(store_(0x4401C, 1)) }, { "moved", "raw SPU 0 gets an address to start at (100) while it runs", running(store_(0x44034, 0x100)) },
        { "nostart", "raw SPU 0 is started without an address", store_(0x4401C, 1) }, { "goon", "raw SPU 0 is started without an address", running([](Ppu& c) { halt(c, 0); reg(c, 0, 0x4401C, 1); }) },
        { "control", "raw SPU 0: 2 written to its run control", store_(0x4401C, 2) }, { "bits", "raw SPU 0: 91 is no address to start at", store_(0x44034, 0x91) }, { "outside", "raw SPU 0: 40000 is no address to start at", store_(0x44034, 0x40000) },
        { "attributes", "a raw SPU with attributes", [](Ppu& c) { raw_spus = 2; const u32 attributes = mem(16); st32(g + attributes, 1); S(160, mem(16), attributes); } },
        { "deaf", "raw SPU 0 was told to stop and goes on", [](Ppu& c) { raw_wait = 300; begun = 0; second_body = [](Spu&, u8*) { for (;;) Sleep(10); }; piece(c, 0, 0x60, OTHER, 0x1030); start(c, 0); wait_for(begun, 1); halt(c, 0); } },
        // what the SPU does
        { "code", "raw SPU 0 stops with signal 111 before 304", spu([](Spu& c, u8* ls) { spu_stop(c, ls, 0x111, 0x304); }) }, { "yield", "raw SPU 0 stops with signal 100 before 304", spu([](Spu& c, u8* ls) { spu_stop(c, ls, 0x100, 0x304); }) },
        { "halted", "raw SPU 0 halted itself at 304", spu([](Spu& c, u8* ls) { spu_stop(c, ls, 0x10000, 0x304); }) },
        { "unasked", "an interrupt is said to be over in a thread that has none", [](Ppu& c) { S(88); } }, { "errors", "a thread for the errors of raw SPU 0", [](Ppu& c) { u32 p = mem(16); S(150, 0, 0, 0xFFFFFFFE, p); S(84, p, rd(p), 1, 0, 0); } },
        { "group", "raw SPU 0: transfer to F0100000, an SPU of its group: a raw SPU has none", spu([](Spu& c, u8*) { mfc(c, 0x20, 0x5000, 0xF0100000, 16); }) },
        { "register", "raw SPU 0: transfer to E004400C, a register of raw SPU 0", spu([](Spu& c, u8*) { mfc(c, 0x20, 0x500C, RAW + 0x4400C, 4); }) }, { "stranger", "raw SPU 0: transfer to E0100000, no such raw SPU", spu([](Spu& c, u8*) { mfc(c, 0x20, 0x5000, RAW + 0x100000, 16); }) },
    };
}
static void raw_stops(Ppu& c) {
    auto all = cases(); if (const char* n = getenv("TMX_RAW_CASE"); n && *n) {
        failures_start(); images(); raw_spus = 1; CHECK(make(c) == 0); for (auto& x : all) if (!strcmp(x.name, n)) x.f(c); if (strcmp(n, "log")) return;
        first_body = [](Spu& c, u8*) { in(c, 29); }; load(c, 0, IMAGE, BYTES); start(c, 0); halt(c, 0); halt(c, 0); report_spus(stdout); begun = 0; start(c, 0); wait_for(begun, 1); Sleep(100); report_spus(stdout); halt(c, 0); return;
    }
    char me[MAX_PATH]; GetModuleFileNameA(nullptr, me, MAX_PATH);
    auto child = [&](const char* name, int& code) { std::string t; FILE* f = _popen(("set TMX_RAW_CASE=" + std::string(name) + "&&\"" + me + "\" rawstops").c_str(), "rb"); char b[4096]; for (size_t n; f && (n = fread(b, 1, sizeof b, f)) > 0;) t.append(b, n); code = f ? _pclose(f) : -1; return t; };
    static const char* const lines[] = { "raw SPU 0 is made, its local store at E0000000", "raw SPU 0: loaded 5000 bytes from 1F000000 to 60, in 2 pieces", "raw SPU 0 starts at 90, loaded rawpart", "raw SPU 0 stops: ", "raw SPU 0 is told to stop and did not run", "is stopped", "raw SPU 0 starts at 90, loaded rawpart", "waits for its mailbox", "raw SPU 0 stops: " };
    all.push_back({ "log", "", {} }); std::atomic<u32> next{ 0 }; std::vector<std::thread> pool;
    for (int i = 0; i < 6; i++) pool.emplace_back([&] {
        for (u32 k; (k = next++) < all.size();) {
            auto& x = all[k]; int code; std::string t = child(x.name, code); size_t at = t.find("STOPPED: "); bool good = code == 3 && at != t.npos && t.find(x.words, at) != t.npos;
            if (!strcmp(x.name, "log")) { good = !code; at = 0; for (const char* w : lines) if (good && (at = t.find(w, at)) == t.npos) { good = false; printf("  not in the log, or not in this order: %s\n", w); } }
            CHECK(good); if (!good) printf("  %s: exit %d, wanted: %s\n%s\n", x.name, code, x.words, t.substr(0, 1500).c_str());
        } });
    for (auto& x : pool) x.join(); printf("  %zu cases\n", all.size());
}
static Test t1("rawspu", raw_spu), t2("rawreach", raw_reach), t3("rawrestart", raw_restart), t4("rawstops", raw_stops), t5("rawint", raw_interrupts), t6("rawword", raw_word), t7("rawmail", raw_mail);
