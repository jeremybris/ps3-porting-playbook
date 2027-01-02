// Waiting for a few microseconds without sleeping, and where threads run (threads.cpp).
// Putting a thread to sleep and waking it takes Windows 5 to 10 microseconds, a sleep for a set time ends up to half a millisecond late. What the console's
// threads wait for often comes sooner. AMD's processors since Zen, and Intel's since Alder Lake, can rest until a cache line is written or a time is over, and leave the core to its other thread meanwhile.
#pragma once
#include "rt.h"
#include <algorithm>
#include <bit>
namespace tmx::rt {
extern double ticks_per_micro;                                        // of __rdtsc
bool can_rest();                                                      // this processor has such instructions
void rest_arm(const volatile void* line);                             // from here on a write to the 64 bytes at `line` ends the next rest
void rest(u64 ticks);                                                 // until then, or until so many ticks are over; may end early. Without such instructions: a few pauses. Then the thread steps aside if processors are few
void rest_short(u64 ticks);                                           // the same without stepping aside: who looks for the news first calls step_aside() after it
void step_aside();
template <class F> bool rest_until(const volatile void* line, u64 micros_, F ready, bool aside = true) {   // looks at least when the line is written and every 20 microseconds; false: the time is over. aside: with few processors the thread lets others run meanwhile, and may have to queue for its processor when the news is there
    u64 end = __rdtsc() + (u64)(micros_ * ticks_per_micro), step = (u64)(20 * ticks_per_micro);
    for (;;) { if (ready()) return true; u64 now = __rdtsc(); if (now >= end) return false; rest_arm(line); if (ready()) return true; rest_short(std::min(step, end - now)); if (ready()) return true; if (aside) step_aside(); }
}
void sleep_roughly(u64 us);                                           // a real sleep, up to half a millisecond too long
void sleep_to(u64 due, u64 early);                                    // until micros() is `due`, to a few microseconds: a real sleep that is to end `early` microseconds before (it may take half a millisecond longer), and the remainder resting
inline u32 processors() {                                             // how many this process may use; its owner may have given it fewer than there are: affinity (this process's group only) and default CPU sets, whichever leaves fewer. Here, so that the tests of the pictures need no threads.cpp
    DWORD_PTR own = 0, all = 0; ULONG sets = 0; u32 n = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); if (GetProcessAffinityMask(GetCurrentProcess(), &own, &all) && own && own != all) n = std::min(n, (u32)std::popcount((u64)own));
    GetProcessDefaultCpuSets(GetCurrentProcess(), nullptr, 0, &sets); if (sets) n = std::min(n, (u32)sets); return std::max(n, 1u);
}
struct Cpu { unsigned long set; u32 core, cache, kind; bool first, awake; };   // a logical processor: kind = how fast the core is, first = the first of its core, awake = not parked by Windows
struct Places { std::vector<unsigned long> spu, other; };             // CPU sets for the SPUs and for the threads a picture waits for besides them; empty: Windows decides
std::vector<Cpu> cpus(); Places places_for(const std::vector<Cpu>& all); std::vector<ULONG> quick_cores(const std::vector<Cpu>& all);      // quick_cores: the processors of the quickest kind where there are several kinds, else none

void place_sound();                                                     // the calling thread is one of the sound engine's
void heavy_thread(u32 spu = 0);                                         // spu: 1 + its number. the calling thread is one that a picture waits for (the game's first, the one that draws, the one that talks to the driver), or an SPU
bool quick_enough(const std::vector<Cpu>& all);                         // several kinds of cores, and four of the quickest kind at least
void quick_way(u32 way); u32 quick_way();                               // game.h, quick_ways: changes it while the game runs
inline std::atomic<u32> idle_looks{ 300 };      // idle_looks: after how many looks in vain an SPU sleeps
void place_own(const char* name); void place_thread(bool spu);                                          // the calling thread
}
