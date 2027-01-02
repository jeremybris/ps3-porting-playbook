// Waits that have to end at their time: the next picture above the console's rate (rate_wait), the display's signal, and a line of the console that another thread has been changing for long. Each prints what it measured; other programs on the PC spoil a try, so there are several
#include <tmx/spu.h>
#include "test.h"
#include "game.h"
#include "rate.h"
#include "waits.h"
namespace tmx::rt::gpu { u32 pipe_workers(bool prepared); }
void run_group(Ppu& c, u32 n, std::function<void(Spu&, u8*, u32)> f, std::function<void()> meanwhile = {});      // spu.cpp
static double own_time() { ULONG64 n = 0; QueryThreadCycleTime(GetCurrentThread(), &n); return (double)n / ticks_per_micro; }      // microseconds on a processor, resting or not
struct Late { double middle, p95, p99; };
static Late lateness(const std::vector<double>& at, double step) {    // each against its place on the grid. One that is more than half a step late begins a new grid, as in rate_wait, and so does one that is early: then the grid had begun late
    std::vector<double> late; double due = at[0]; for (size_t i = 1; i < at.size(); i++) { due += step; const double l = std::max(0., at[i] - due); late.push_back(l); if (at[i] < due || l > step / 2) due = at[i]; } std::sort(late.begin(), late.end()); auto q = [&](double x) { return late[(size_t)(x * (double)(late.size() - 1))]; }; return { q(.5), q(.95), q(.99) };
}
static double clock_us() { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart * 1e6 / (double)f.QuadPart; }
static void pictures_exact(Ppu&) {
    const u32 was = rate_now(); rate_set(125); bool good = false; for (int k = 0; k < 8 && !good; k++) {
        Sleep(20); rate_wait(); rate_wait(); std::vector<double> at; double busy = 0; for (int i = 0; i < 125; i++) { sleep_roughly(1500 + i * 37 % 900); const double b = own_time(); rate_wait(); busy += own_time() - b; at.push_back(clock_us()); }
        const Late l = lateness(at, 8000); busy /= 125; printf("  pictures at 125 a second: %.0f us late in the middle, %.0f of 20 one, %.0f of 100 one; %.0f us on a processor for each wait\n", l.middle, l.p95, l.p99, busy); good = l.middle < 60 && busy < (processors() <= 8 ? 1100 : 600); }
    CHECK(good); rate_set(was);      // sleeping all the way: late by 250 in the middle. Awake for the last millisecond: 750 on a processor
}
static std::vector<double> signals_at; static std::atomic<u32> signals_n; static std::atomic<int> signals_first; static std::atomic<double> signals_busy; static u64 on_signal(Ppu&, u8*) { signals_first = GetThreadPriority(GetCurrentThread()); const u32 n = signals_n; if (!n) signals_busy = -own_time(); if (n + 1 == signals_at.size()) signals_busy = signals_busy + own_time(); if (n < signals_at.size()) { signals_at[n] = clock_us(); signals_n = n + 1; } return 0; }
static void signal_exact(Ppu& c) {
    u32 p = mem(16), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); const bool was = rate_by_signal; const u32 told = signals_a_second; rate_by_signal = true; signals_a_second = 200; L(cellGcmSetVBlankHandler, native_descriptor(on_signal)); Sleep(50);
    bool good = false; for (int k = 0; k < 8 && !good; k++) { signals_n = 0; signals_at.assign(200, 0); for (int i = 0; i < 300 && signals_n < 200; i++) Sleep(10); CHECK(signals_n == 200); CHECK(signals_first == (processors() > 8 ? THREAD_PRIORITY_ABOVE_NORMAL : THREAD_PRIORITY_NORMAL)); const Late l = lateness(signals_at, 5000); printf("  signals: %.0f us late in the middle, %.0f of 20 one, %.0f of 100 one\n", l.middle, l.p95, l.p99); good = l.middle < 60; }
    signals_n = (u32)signals_at.size(); signals_a_second = 1500; Sleep(50); double part = 1; for (int k = 0; k < 5 && part >= .6; k++) { signals_at.assign(600, 0); signals_n = 0; for (int i = 0; i < 300 && signals_n < 600; i++) Sleep(10); CHECK(signals_n == 600); CHECK(signals_first == THREAD_PRIORITY_NORMAL); part = signals_busy / (signals_at[599] - signals_at[0]); }
    printf("  1500 signals a second: %.0f %% of a processor\n", part * 100); CHECK(part < .6);      // resting each time: all of it, and before the game's own threads
    signals_n = (u32)signals_at.size(); L(cellGcmSetVBlankHandler, 0); rate_by_signal = was; signals_a_second = told; if (processors() > 8) CHECK(good); else printf("  not checked: with %u processors the signal sleeps all the way\n", processors());
}
static void hold_exact(Ppu&) {                                        // a picture that is ready after another time each time is shown after the same time
    bool good = false; for (int k = 0; k < 8 && !good; k++) { std::vector<double> after; for (int i = 0; i < 160; i++) { const double from = (double)micros() / 1e6; sleep_roughly(1000 + i * 37 % 1500); rate_hold(from); if (i >= 60) after.push_back((double)micros() - from * 1e6); }
        std::sort(after.begin(), after.end()); printf("  pictures that are held: shown after %.0f us in the middle, the middle half within %.0f us\n", after[50], after[75] - after[25]); good = after[75] - after[25] < 350; }
    CHECK(good);      // without the wait: within 750
}
static void line_held_long(Ppu&) {                                    // the one who changes a line has lost its processor for 100 ms: the others do not stand there working meanwhile, and read the line as soon as it is back
    const u32 a = mem(128); volatile LONG* line = (volatile LONG*)&line_version(a); const LONG v = *line; CHECK(!(v & 1)); static std::atomic<u32> back; static std::atomic<u64> busy; static std::atomic<double> last; static u32 at; at = a; back = 0; busy = 0; last = 0; InterlockedExchange(line, v | 1); const double t = clock_us();
    HANDLE h[4]; for (auto& x : h) x = CreateThread(nullptr, 0, [](void*) -> DWORD { const double b = own_time(); const u32 v = line_read(at); last = clock_us(); busy += (u64)(own_time() - b); back += !(v & 1); return 0; }, nullptr, 0, nullptr);
    Sleep(100); CHECK(!back); const double freed = clock_us(); InterlockedExchange(line, v + 2); for (auto x : h) { WaitForSingleObject(x, INFINITE); CloseHandle(x); } CHECK(back == 4); printf("  four threads at a line that is held for %.0f ms: %.1f ms on processors together, the last reads it %.2f ms after\n", (freed - t) / 1000, (double)busy / 1000, (last - freed) / 1000); CHECK((double)busy < (freed - t));      // without stepping aside up to four times as long
}
static void line_busy(Ppu&) {                                         // a line that is held for 30 us, and one that gets a new odd number every 2: nobody sleeps half a millisecond for that
    static u32 at; at = mem(128); volatile LONG* line = (volatile LONG*)&line_version(at); static std::atomic<u32> go, done; static std::atomic<double> back; static std::atomic<u32> asides; static void (*held)(u32); held = line_held; go = done = 0; static std::atomic<bool> over; over = false;
    HANDLE h = CreateThread(nullptr, 0, [](void*) -> DWORD { for (u32 k = 0; !over;) { if (go == k) { _mm_pause(); continue; } k = go; line_read(at); back = clock_us(); done = k; } return 0; }, nullptr, 0, nullptr); auto wait = [](double us) { for (const double t = clock_us(); clock_us() - t < us;) _mm_pause(); };
    auto middle = [&](int times) { std::vector<double> late; for (u32 k = 0; k < 101; k++) { const LONG v = *line; InterlockedExchange(line, v | 1); go = go + 1; for (int i = 0; i < times; i++) wait(times == 1 ? 30 : 2), InterlockedExchange(line, *line + (i + 1 < times ? 2 : 1)); const double freed = clock_us(); while (done != go) _mm_pause(); late.push_back(std::max(0., back - freed)); } std::sort(late.begin(), late.end()); return late[50]; };
    const double once = middle(1); line_held = [](u32 round) { asides++; held(round); }; asides = 0; const double often = middle(100); line_held = held; over = true; WaitForSingleObject(h, INFINITE); CloseHandle(h);
    printf("  held for 30 us: read %.1f us after; a new number a hundred times: %.1f us after, stepped aside %u times\n", once, often, asides.load()); CHECK(once < 100); CHECK(often < 100); CHECK(asides < 101 * 100);
}
static void line_places(Ppu&) {                                       // every line within 8 MB has a number of its own, and neighbours' lie in different cache lines of the PC
    std::vector<u8> seen(0x10000); for (u32 i = 0; i < 0x10000; i++) { const u32 ea = 0x01000000 + i * 128; seen[&line_version(ea) - g_line]++; CHECK(&line_version(ea) == &line_version(ea + 127) && &line_version(ea) == &line_version(ea + 0x800000)); CHECK(((uintptr_t)&line_version(ea) >> 6) != ((uintptr_t)&line_version(ea + 128) >> 6)); }
    CHECK(std::count(seen.begin(), seen.end(), 1) == 0x10000);
}
static void spu_puts(Ppu& c) {                                        // for measuring only: five SPUs with small transfers, each into a place of its own, while a sixth waits for a line. Each transfer looks at what every SPU sleeps on
    const u32 to = mem(0x2000), line = mem(128); std::atomic<u32> left{ 5 }; std::atomic<u64> n{ 0 }; const double t = clock_us();
    run_group(c, 6, [&](Spu& s, u8*, u32 me) { auto out = [&](u32 k, u32 x) { spu_out(s, s.ls, k, x); }; auto cmd = [&](u32 op, u32 lsa, u32 ea, u32 size) { s.at = 0x1000; out(16, lsa); out(17, 0); out(18, ea); out(19, size); out(20, 0); out(21, op); };
        if (me == 5) { out(1, 0x400); while (left) { cmd(0xD0, 0x4000, line, 128); spu_in(s, s.ls, 27); if (!left) break; spu_in(s, s.ls, 0); out(2, 0x400); } return; }
        u64 k = 0; for (const double end = clock_us() + 200000; clock_us() < end;) for (int i = 0; i < 1000; i++, k++) cmd(0x20, 0x4000, to + me * 0x400, 16); n += k; if (!--left) cmd(0x20, 0x4000, line, 4), st32(g + line, 1); });
    printf("  five SPUs put %.1f million small pieces a second\n", (double)n / 200000); (void)t;
}
static void pipe_workers(Ppu&) {                                      // threads that make pipelines: as many as the processors that the game may use allow, not as many as the PC has
    DWORD_PTR own = 0, all = 0; CHECK(GetProcessAffinityMask(GetCurrentProcess(), &own, &all)); DWORD_PTR few = 0; for (u32 i = 0; i < 64 && std::popcount((u64)few) < 4; i++) few |= own & 1ull << i; if (std::popcount((u64)few) < 4) return;
    CHECK(SetProcessAffinityMask(GetCurrentProcess(), few)); CHECK(processors() == 4); CHECK(gpu::pipe_workers(false) == 3 && gpu::pipe_workers(true) == 2); CHECK(SetProcessAffinityMask(GetCurrentProcess(), own));
}
static Test t1("picturesexact", pictures_exact), t2("signalexact", signal_exact), t3("lineheld", line_held_long), t4("lineplaces", line_places), t5("spuputs", spu_puts), t6("pipeworkers", pipe_workers), t7("holdexact", hold_exact), t8("linebusy", line_busy);
