// Another frame rate than the console's 30, changed while the game runs. Three things hold the game at 30, and only all together may be changed:
//  - FE52DC, before each picture is handed over, sleeps until two signals of the display have passed since the last one (counted at 102DAD08, the last picture at 102DAD00). The kit's rate_wait() holds the distance instead;
//  - 3F8C78, the clock of the game, measures nothing: each picture is 1/30 s (GDeltaTime 10181848, GCurrentTime 1025EDE0, GLastTime 10290800, all doubles). Here it gets the time that really passed.
//  - F2EF74, the queue of the players' input, writes GDeltaTime again in whole milliseconds: 16 for 16.67, 7 or 8 for 8.33. The real step is put back. In a network session it is a fixed .033 s, so there the console's rate stays.
// The physics splits its time by itself (steps of 1/50 s at most). The vibration (944A44) is told a fixed .033 s and gets the real time too; the sticks are also told .033 s, but there it is a measure of how far
// they are pushed, and the script multiplies by the time itself: that stays. At 30 all of it is the game's own. TMX_TRACE_RATE=1: every five seconds the pictures and the game's clock go into the log. TMX_PLAIN_CLOCK=1: the clock as the game has it, for the test; TMX_PLAIN_QUEUE=1: the whole milliseconds
#include "game.h"
#include "rt.h"
#include "own.h"
#include "rate.h"
#include "recomp_menu.h"
#include <algorithm>
#include <bit>
namespace tmx::rt {
static Own wait, clock_, vibration, queue; static constexpr u32 DELTA = 0x10181848, NOW = 0x1025EDE0, LAST = 0x10290800, STARTED = 0x102907F0;
static double step = 1 / 30., given; static bool measured;            // given: what the game was told in all, for the trace
static double number(const u8* p) { return std::bit_cast<double>(ld64(p)); } static void put(u8* p, double x) { st64(p, std::bit_cast<u64>(x)); }
static bool in_network(const u8* m) { const u32 n = ld32(m + 0x102A9F30); return n && ld32(m + n + 8); }
static TM_FUNC(own_wait) { if (rate_now() == 30 || in_network(m)) return wait(c, m); st64(m + 0x102DAD00, ld64(m + 0x102DAD08)); }      // also asked by the start-up thread: nothing of ours is kept here
static void note(u8* m) {
    static u32 n; static u64 since = micros(); static double from = number(m + NOW); n++; const u64 now = micros(); if (now - since < 5000000) return;
    const double s = (double)(now - since) / 1e6; log("rate: %.2f pictures a second, asked for %u; in %.3f s the game's clock went %.3f s, its step %.3f s", n / s, rate_now(), s, number(m + NOW) - from, given); n = 0; given = 0; since = now; from = number(m + NOW);
}
static TM_FUNC(own_clock) {
    static const bool plain = getenv("TMX_PLAIN_CLOCK") != nullptr, traced = getenv("TMX_TRACE_RATE") != nullptr;
    static u64 last; const u32 rate = rate_now();
    if (rate == 30 || plain || in_network(m) || !ld8(m + STARTED)) { last = 0; clock_(c, m); step = 1 / 30.; measured = false; }
    else {
        const u64 now = micros(); step = last ? std::clamp((double)(now - last) / 1e6, 1. / RATE_MOST, RATE_LONGEST) : 1. / (rate ? rate : 60); last = now;
        const double t = number(m + NOW); put(m + LAST, t); put(m + DELTA, step); put(m + NOW, t + step); measured = true;
    }
    if (traced) note(m); recomp_menu_tick(c, m);
}
static TM_FUNC(own_vibration) { c.f[1] *= 30 * step; vibration(c, m); }
static TM_FUNC(own_queue) { static const bool as_is = getenv("TMX_PLAIN_QUEUE") != nullptr; queue(c, m); if (measured && !as_is && !in_network(m)) put(m + DELTA, step); given += number(m + DELTA); }
void framerate_ready() { wait.take(0xFE52DC, own_wait); clock_.take(0x3F8C78, own_clock); vibration.take(0x944A44, own_vibration); queue.take(0xF2EF74, own_queue); }
}
