// cellGcmSys: memory of the graphics chip, address tables, the command queue, vertical sync and flips. The queue's reader follows the commands, does everything
// other processors can see (labels, reports, references, flips) and hands every command to rsx.cpp, which draws.
// Settings from the environment: TMX_NULL_GPU=1 (nothing is drawn), TMX_WINDOW=0, TMX_FULLSCREEN=1, TMX_VSYNC=0, TMX_SCALE=2, TMX_VK_CHECK=1 (Vulkan's validation layer),
// TMX_SHOT=folder with TMX_SHOT_AT=300,12.5s,+5s (flip 300, 12.5 seconds after the start, every 5 seconds), TMX_STATS=1 (where the time goes, every 300 flips)
#include "rt.h"
#include "relay.h"
#include "rate.h"
#include "window.h"
#include "waits.h"
#include "gpu.h"
#include "rsx.h"
#include "photo_hooks.h"
#include "programs.h"
#include "mirror.h"
#include "shelf.h"
#include "tiles.h"
#include "upscale.h"
#include "game.h"
#include "stutter.h"
#include <algorithm>
#include <thread>
#include <string>
#include <unordered_map>
#include <vector>
#ifdef __linux__
#include <functional>
namespace tmx::host { bool written_runs(void* at, size_t size, const std::function<void(u32 from, u32 to)>& tell); }      // linux/memory.cpp
#else
#include <tlhelp32.h>
#endif

namespace tmx::rt {
static const u32 kLocal = 0xC0000000, kLocalSize = 0x0F900000; static const u64 GCM_FAILURE = 0xFFFFFFFF802100FFull;
static u32 area, config, control, labels, device, reports, notices, first_context; static SRWLOCK map_lock = SRWLOCK_INIT; static u16 ea_of_io[0x200], io_of_ea[0x1000];  // in megabytes, 0xFFFF = nothing
// The game asks up to 25000 times with usleep(40) between (688398), then takes the chip for hung and stops itself. Our usleep is exact, so that is one second, and one long picture (new pipelines, a busy disk, a PC that
// was asleep) would end the game. After a tenth of a second every question therefore takes a millisecond: a chip that really hangs is still noticed, after about half a minute.
struct FlipStatus {
    std::atomic<u32> is{ 0 }; std::atomic<u64> since{ 0 };
    void operator=(u32 x) { u64 now = micros(); if (x) since = now; else if (is && now - since > 1000000) log("the game waited %.1f s for a picture", (now - since) / 1e6); is = x; }
    operator u32() { if (is && micros() - since > 100000) sleep_micros(1000); return is; }
}; static FlipStatus flip_status;
static std::atomic<u32> vblank_handler{ 0 }, second_handler{ 0 }, second_frequency{ 1 }, user_handler{ 0 }, queue_handler{ 0 }, flip_mode{ 2 }, flips{ 0 }, vblanks{ 0 }; struct Screen { u32 offset, pitch, width, height; }; static Screen screens[8];
u32 pictures_so_far() { return flips; }
static HANDLE vblank_event;
// A flip is done for the game only when the reader has read on behind it. The console's chip queues a flip and reads on at once, so when the game sees it done, the rest of that picture's commands (a label, the jump to
// the next buffer) was read long ago, and the game writes the next picture over them. Here the flip is done on the spot and that label can take longer than the game needs: the reader then met zeros or half a command.
// The game's functions for events of the chip: "the flip is done" and marks among the commands. The console calls them from an interrupt while the chip reads on, so they have a thread of their own here. On the thread that reads the commands one of them waited for a lock whose owner waited for that reader
static std::atomic<u32> flip_handler{ 0 }; static std::atomic<u64> last_flip{ 0 }, last_second{ 0 }; static SRWLOCK interrupt_lock = SRWLOCK_INIT; static CONDITION_VARIABLE interrupt_news = CONDITION_VARIABLE_INIT; static std::deque<std::pair<u32, u32>> interrupts;      // function, its number
static void interrupt(u32 f, u32 x) { AcquireSRWLockExclusive(&interrupt_lock); interrupts.push_back({ f, x }); ReleaseSRWLockExclusive(&interrupt_lock); WakeConditionVariable(&interrupt_news); }
static void run_interrupts(Thread& t) { for (;;) { AcquireSRWLockExclusive(&interrupt_lock); while (interrupts.empty()) SleepConditionVariableSRW(&interrupt_news, &interrupt_lock, INFINITE, 0); auto [f, x] = interrupts.front(); interrupts.pop_front(); ReleaseSRWLockExclusive(&interrupt_lock); guest_call(t.cpu, f, { x }); } }
static std::atomic<bool> flip_due{ false }; static bool flip_unsaid; static void say_flipped() { if (flip_unsaid) { flip_unsaid = false; flip_status = 0; last_flip = micros(); flip_due = false; if (u32 f = flip_handler) interrupt(f, 1); } }                                      // only the reader's thread

static u32 io_address(u32 offset) { u32 p = offset >> 20; if (p >= 0x200) return 0; u16 e = *(volatile u16*)&ea_of_io[p]; return e == 0xFFFF ? 0 : (u32)e << 20 | (offset & 0xFFFFF); }
static u64 map_io(u32 ea, u32 io, u32 size) {
    if (ea & 0xFFFFF || io & 0xFFFFF || size & 0xFFFFF || (u64)io + size > 0x20000000) return GCM_FAILURE; AcquireSRWLockExclusive(&map_lock);
    for (u32 i = 0; i < size >> 20; i++) { ea_of_io[(io >> 20) + i] = (u16)((ea >> 20) + i); io_of_ea[(ea >> 20) + i] = (u16)((io >> 20) + i); } ReleaseSRWLockExclusive(&map_lock); gpu::mirror_moved(); return OK;
}
static u64 to_offset(u32 ea, u32& offset) { if (ea >= kLocal && ea < kLocal + kLocalSize) { offset = ea - kLocal; return OK; } u16 p = io_of_ea[ea >> 20]; if (p == 0xFFFF) return GCM_FAILURE; offset = (u32)p << 20 | (ea & 0xFFFFF); return OK; }

// ---- the reader of the command queue
static gpu::Tiles tiles;                                              // tiled areas of main memory (tiles.h)
static u32 rd(u32 a) { return (u32)ld32(g + a); }
struct GameMemory final : gpu::Memory {                               // what the chip's offsets lead to. Mapped memory lies in pieces of a megabyte; those that follow each other in the game's memory are one piece
    static u32 place(gpu::Space s, u32 offset, u32 size) {
        if (s == gpu::LOCAL) return (u64)offset + size <= kLocalSize ? kLocal + offset : 0; u32 a = io_address(offset); if (!a || (u64)offset + size > 0x20000000) return 0;
        if (size) for (u32 k = 1, last = ((offset + size - 1) >> 20) - (offset >> 20); k <= last; k++) if (io_address((offset & 0xFFF00000) + (k << 20)) != (a & 0xFFF00000) + (k << 20)) return 0; return a;
    }
    template <class F> static bool pieces(gpu::Space s, u32 offset, u32 size, F f) {
        if (u32 a = place(s, offset, size)) { f(a, 0, size); return true; } bool all = true;
        for (u32 at = 0; at < size;) { u32 n = std::min(size - at, 0x100000 - (offset + at & 0xFFFFF)), a = (u64)offset + at < 0x20000000 ? place(s, offset + at, n) : 0; f(a, at, n); all &= a != 0; at += n; } return all;
    }
    u8* at(gpu::Space s, u32 offset, u32 size) override { if (s == gpu::MAIN && tiles.first(offset, (u64)offset + std::max(1u, size))) return nullptr; u32 a = place(s, offset, size); return a ? g + a : nullptr; }
    template <bool kOut, class C> static bool tiled(gpu::Space s, u32 offset, u32 size, bool& all, u8* rows, C copy) {      // false: no tiled area here. copy(address or 0, which byte, how many)
        if (s != gpu::MAIN || !tiles.first(offset, (u64)offset + size)) return false; all = true;
        tiles.split(offset, size, [&](u32 from, u32 n) { all &= pieces(s, from, n, [&](u32 a, u32 at, u32 m) { copy(a, from - offset + at, m); }); },
            [&](const gpu::Tile& t, u32 from, u32 n) { if (const u32 a = place(s, t.from, t.to - t.from)) { t.template copy<kOut>(g + a, from - t.from, rows + (from - offset), n); return; } t.each(from - t.from, n, [&](u32 stands, u32 row, u32 m) { const u32 a = t.from + stands < t.to ? io_address(t.from + stands) : 0; all &= a != 0; copy(a, t.from + row - offset, m); }); }); return true;
    }
    bool read(gpu::Space s, u32 offset, void* to, u32 size) override { if (bool all; tiled<true>(s, offset, size, all, (u8*)to, [&](u32 a, u32 at, u32 n) { if (a) memcpy((u8*)to + at, g + a, n); else memset((u8*)to + at, 0, n); })) return all; return pieces(s, offset, size, [&](u32 a, u32 at, u32 n) { if (a) memcpy((u8*)to + at, g + a, n); else memset((u8*)to + at, 0, n); }); }
    bool write(gpu::Space s, u32 offset, const void* from, u32 size) override { if (bool all; tiled<false>(s, offset, size, all, (u8*)from, [&](u32 a, u32 at, u32 n) { if (a) memcpy(g + a, (const u8*)from + at, n); })) return all; return pieces(s, offset, size, [&](u32 a, u32 at, u32 n) { if (a) memcpy(g + a, (const u8*)from + at, n); }); }
    bool written(gpu::Space s, u32 offset, u32 size, std::vector<u32>& pages) override {                       // a page of a tiled area holds pieces of many rows: all rows that could lie in it count as written
        if (s != gpu::MAIN || !tiles.first(offset & ~0xFFFu, ((u64)offset + size + 0xFFF) & ~0xFFFull)) return written_pages(s, offset, size, pages); const u32 begin = offset & ~0xFFFu; const u64 end = std::min<u64>(((u64)offset + size + 0xFFF) & ~0xFFFull, 0x20000000u); if (begin >= end) return true; bool known = true;
        tiles.split(begin, (u32)(end - begin), [&](u32 from, u32 n) { known &= written_pages(s, from, n, pages); }, [&](const gpu::Tile& t, u32 from, u32 n) {
            const u32 unit = t.unit(); for (u32 k = (from - t.from) / unit * unit; k < from + n - t.from; k += unit) { const u32 many = std::min(unit, t.to - t.from - k); static std::vector<u32> some; some.clear(); known &= written_pages(s, t.from + k, many, some); if (!some.empty()) for (u32 p = (t.from + k) >> 12; p < (t.from + k + many + 0xFFF) >> 12; p++) pages.push_back(p); } });
        return known;
    }
    static bool written_pages(gpu::Space s, u32 offset, u32 size, std::vector<u32>& pages) {                       // from Windows' record of written pages (memory_init asks for it)
        u32 from = offset & ~0xFFFu; u64 end = std::min<u64>((u64)offset + size + 0xFFF & ~0xFFFull, s == gpu::LOCAL ? kLocalSize : 0x20000000u); if (from >= end) return true; static void* list[4096]; bool known = true;
        pieces(s, from, (u32)(end - from), [&](u32 a, u32 at, u32 n) { if (!a) return;
#ifndef __linux__
            { ULONG_PTR k = 1; DWORD page; if (!GetWriteWatch(0, g + a, n, list, &k, &page) && !k) return; }     // forgetting makes every thread slower for a while, even when there is nothing to forget: so look first. Linux only touches pages that were written
#endif
            for (ULONG_PTR k = std::size(list); known && k == std::size(list);) { DWORD page; if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, g + a, n, list, &k, &page)) { known = false; break; } for (ULONG_PTR i = 0; i < k; i++) pages.push_back((from + at + (u32)((u8*)list[i] - (g + a))) >> 12); } });
        return known;
    }
#ifdef __linux__
    bool written_runs(gpu::Space s, u32 offset, u32 size, std::vector<std::pair<u32, u32>>& runs) override { if (s == gpu::MAIN && tiles.first(offset, (u64)offset + size)) return false; bool known = true; pieces(s, offset, size, [&](u32 a, u32 at, u32 n) { if (a) known &= host::written_runs(g + a, n, [&](u32 from, u32 to) { runs.push_back({ (offset + at + from) >> 12, (offset + at + to) >> 12 }); }); }); return known; }
#endif
};
static GameMemory game_memory; static gpu::State chip{};              // everything about the chip belongs to the thread "graphics"
static std::atomic<bool> reader_ready;                                // the thread "graphics" has the card and begins to read commands
static u64 late_pictures, late_longest;                               // look_for_stutter()
static bool drawing;                                                  // false: only what other processors see
static u64 waited[3]; enum { ON_LABEL, ON_COMMANDS, ON_SCREEN };      // microseconds
static u32 number(const char* name, u32 otherwise) { const char* x = getenv(name); return x && *x ? (u32)atoi(x) : otherwise; }
// The end. Whoever is inside the graphics driver when a program ends can leave it hanging there, so the thread "graphics" gives everything back first. WM_QUIT for the caller: it is the window's thread, and device_stop is waiting for it, the card is done with
namespace gpu { void pipes_halt(); extern std::atomic<bool> card_lost; } bool card_lost_early(); bool saves_running(); extern void (*card_quiet)(); void pads_quiet(bool close);
enum { UNUSED, USED, GIVEN_BACK, NEVER }; static std::atomic<int> card{ UNUSED }; static std::atomic<bool> over; static DWORD card_thread;      // over: another thread ends the program
bool card_unused() { int x = UNUSED; return card.compare_exchange_strong(x, NEVER) || x == NEVER; }      // true: and it stays so
static void quiet() { if (card_unused() || card == GIVEN_BACK || GetCurrentThreadId() == card_thread) return; over = true; gpu::pipes_halt(); MSG quit; for (int i = 0; i < 500 && card != GIVEN_BACK; i++) { if (PeekMessageW(&quit, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE | PM_QS_POSTMESSAGE)) return; Sleep(10); } if (card != GIVEN_BACK) log("the graphics card is still busy after 5 seconds"); }
static void close_when_asked() {                                      // before the first picture there is nothing the game would have to end
    if (!drawing || !(over || gpu::window_closed() || (gpu::window_asked() && !gpu::window_drawn() && !saves_running()))) return; bool others = over; pads_quiet(true); log("%llu pictures came late, the longest after %.0f ms", late_pictures, late_longest / 1000.0); gpu::pipes_halt(); gpu::chip_stop(); gpu::device_stop(true); drawing = false; card = GIVEN_BACK; if (others) for (;;) Sleep(1000); finish(0, "the window was closed");
}
template <class F> static void wait_a_little(u32 round, u32 at, F ready) { if (round < (long_waits_sleep & WAITS_OF_READER ? 20u : 1000u)) rest_until(g + at, 50, ready); else sleep_roughly(100); }   // for a word of guest memory; after 0.05 s without news the thread really sleeps, or after a millisecond if the game wants that (game.h)
static void answer_reports();
struct Waiting { u32 what, rounds = 0; u64 since = 0; ~Waiting() { if (since) waited[what] += micros() - since; } template <class F> void a_little(u32 at, F ready) { if (!since) { say_flipped(); answer_reports(); if (drawing) gpu::chip_idle(chip); since = micros(); } wait_a_little(rounds++, at, ready); if (!(rounds & 63)) { if (drawing) gpu::chip_idle(chip); close_when_asked(); } } };   // for the reader of the queue
static u32 semaphore_place(u32 dma, u32 offset) { return (dma == 0x56616660 || dma == 0x56616661 ? device : labels) + (offset & 0xFFF); }
static u64 spent[4];                                                  // ticks of the thread: draws, before labels (sending, waiting for the chip, giving memory back), flips, looking at memory after waits
static void write_report(u32 a, u64 samples) { st32(g + a + 8, (u32)samples); st32(g + a + 12, 0); _ReadWriteBarrier(); st64(g + a, micros() * 1000); if (game.reported) game.reported(a, samples); }
bool report_noted(u32 to, const char* exact) { return to == 0xFEED0001 || to == 0xFEED0000 || (exact && *exact && *exact != '0'); }      // to: register 0x1A8; exact: TMX_EXACT_REPORTS. Is the answer noted and written exactly, or is the newest one there good enough?
static void answer_reports() { if (drawing) gpu::chip_answers(chip, write_report); }
static void before_label(bool counts = false) { gpu::Ticks t{ spent[1] }; answer_reports(); gpu::chip_before_label(chip, counts); }
static u64 idled;
#ifdef __linux__
static u64 own_time() { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 10000000ull + t.tv_nsec / 100; }
#else
static u64 own_time() { FILETIME a, b, k, u; GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u); auto n = [](FILETIME f) { return (u64)f.dwHighDateTime << 32 | f.dwLowDateTime; }; return n(k) + n(u); }      // the processor's time for this thread, in 100 ns; idled: of it while rate_wait() waited
#endif
#ifndef __linux__
static std::string threads_work(u32 pictures) {                       // the busiest threads: milliseconds of a processor for one picture. Whoever comes near the time of a picture holds it back
    struct One { std::string name; u64 time; }; static auto& was = *new std::unordered_map<DWORD, One>; std::unordered_map<DWORD, One> now; std::vector<std::pair<u64, std::string>> order; const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); if (all == INVALID_HANDLE_VALUE) return {}; THREADENTRY32 e{}; e.dwSize = sizeof e; const DWORD own = GetCurrentProcessId();
    for (BOOL k = Thread32First(all, &e); k; k = Thread32Next(all, &e)) if (e.th32OwnerProcessID == own) if (const HANDLE t = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, e.th32ThreadID)) {
        FILETIME a, b, c, u; if (GetThreadTimes(t, &a, &b, &c, &u)) { auto n = [](FILETIME f) { return (u64)f.dwHighDateTime << 32 | f.dwLowDateTime; }; One o{ {}, n(c) + n(u) }; const auto w = was.find(e.th32ThreadID); if (w != was.end()) o.name = w->second.name; else { wchar_t* l = nullptr; if (SUCCEEDED(GetThreadDescription(t, &l)) && l) { for (const wchar_t* q = l; *q; q++) o.name += *q < 128 ? (char)*q : '?'; LocalFree(l); } if (o.name.empty()) o.name = "thread " + std::to_string(e.th32ThreadID); } if (w != was.end() && o.time > w->second.time) order.push_back({ o.time - w->second.time, o.name }); now[e.th32ThreadID] = std::move(o); } CloseHandle(t); }
    CloseHandle(all); const bool first = was.empty(); was = std::move(now); if (first) return {}; std::sort(order.rbegin(), order.rend()); std::string s; char x[160]; u64 sum = 0; for (auto& o : order) sum += o.first; for (size_t i = 0; i < std::min<size_t>(order.size(), 7); i++) { snprintf(x, sizeof x, "%s%.100s %.2f", i ? ", " : "", order[i].second.c_str(), order[i].first / 1e4 / pictures); s += x; } snprintf(x, sizeof x, "; all together %.2f", sum / 1e4 / pictures); return s + x;
}
#endif
static void statistics(u32 n) {
    static const bool on = getenv("TMX_STATS") != nullptr; static u64 before; static u64 w[3], w2[4], ticks; static gpu::ChipStats c; static gpu::Statistics y; if (n % 300) return; u64 now = micros(); double k = 300 * 1000.0, all = (now - before) / k, l = (waited[0] - w[0]) / k, q = (waited[1] - w[1]) / k, v = (waited[2] - w[2]) / k; const gpu::ChipStats& x = gpu::chip_stats; const gpu::Statistics& z = gpu::statistics;
    if (on && before) log("a flip takes %.2f ms: the queue's thread waits %.2f for labels, %.2f for commands, %.2f for the screen, works %.2f; draws %llu, passes %llu, new pipelines %llu, lost %llu, waits for the chip %llu, given back %.1f MB", all, l, q, v, all - l - q - v, (x.draws - c.draws) / 300, (x.passes - c.passes) / 300, x.pipelines - c.pipelines, x.lost - c.lost, x.waits - c.waits, (x.written_back - c.written_back) / 300 / 1048576.0);
    if (on && before) { u32 w, h, p; gpu::size_now(w, h, p); log("  the graphics card works %.2f ms a flip (3D scene %ux%u, %u %%)", (z.card_work - y.card_work) / 300 / 1e6, w, h, p); }
    if (on) if (std::string x = spu_load(); !x.empty()) log("  SPUs at work: %s", x.c_str());
    if (on) if (std::string x = spu_handover(); !x.empty()) log("  SPUs, %s", x.c_str());
    u64 t = __rdtsc(); double ms = (double)(t - ticks) / all / 300; if (on && before) log("  of the work: draws %.2f ms (%.2f of it for %llu new pipelines, %.2f for new shaders), before labels %.2f (the thread waited %.2f for the card), flips %.2f, after waits %.2f; memory asked %llu times (%.2f ms), %llu pages written, %.1f MB hashed, %llu textures (%.1f MB) sent", (spent[0] - w2[0]) / ms / 300, (x.making - c.making) / ms / 300, x.pipelines - c.pipelines, (x.translating - c.translating) / ms / 300, (spent[1] - w2[1]) / ms / 300, (z.waited - y.waited) / ms / 300, (spent[2] - w2[2]) / ms / 300, (spent[3] - w2[3]) / ms / 300, (z.asked - y.asked) / 300, (z.ask_ticks - y.ask_ticks) / ms / 300, (z.pages_written - y.pages_written) / 300, (z.hashed - y.hashed) / 300 / 1048576.0, (z.uploads - y.uploads) / 300, (z.uploaded - y.uploaded) / 300 / 1048576.0);
    { static gpu::ShelfStats w; const gpu::ShelfStats& h = gpu::shelf_stats; if (on && before && gpu::shelf_wanted()) log("  the shelf, a picture: %.0f pieces there, %.0f kept off for a while (%.1f MB), %.0f just written, %.0f without room, %.1f put there (%.1f MB), %.0f in main memory (%.1f MB); indices: %.0f there, %.0f not; emptied %llu times", (h.there - w.there) / 300., (h.waits - w.waits) / 300., (h.waits_bytes - w.waits_bytes) / 300. / 1048576, (h.written - w.written) / 300., (h.no_room - w.no_room) / 300., (h.put - w.put) / 300., (h.put_bytes - w.put_bytes) / 300. / 1048576, (h.main - w.main) / 300., (h.main_bytes - w.main_bytes) / 300. / 1048576, (h.indices_there - w.indices_there) / 300., (h.indices_not - w.indices_not) / 300., h.emptied - w.emptied); w = h; }
    static gpu::MirrorStats m; const gpu::MirrorStats& o = gpu::mirror_stats; if (on && before) log("  sent to the card %llu times; %.1f MB of vertices drawn; the mirror: %llu pieces there, %llu not, %llu pages copied, %llu MB in use; commands came into sight %llu times, looked at memory for them %llu times, %llu gates opened, %llu commands counted; %llu descriptors written; %llu images made, %llu of textures used again; %llu waits for a free list of commands in 300 pictures",
        (z.submits - y.submits) / 300, (x.vertex_bytes - c.vertex_bytes) / 300 / 1048576.0, (o.found - m.found) / 300, (o.left - m.left) / 300, (o.copied - m.copied) / 300, o.places, (z.doubts - y.doubts) / 300, (z.looks - y.looks) / 300, (z.gates - y.gates) / 300, (z.counted - y.counted) / 300, (x.descriptors - c.descriptors) / 300, (z.images_made - y.images_made) / 300, (z.textures_again - y.textures_again) / 300, z.slot_waits - y.slot_waits); if (on && o.checked) log("  the mirror: %llu pieces compared, %llu had other bytes", o.checked, o.wrong); m = o;
#ifndef __linux__
    static std::atomic<bool> counting; if (on && !counting.exchange(true)) std::thread([] {          // Windows needs about 0.1 s to list all threads of the PC: never on the thread that draws
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); if (const std::string t = threads_work(300); !t.empty()) log("  threads at work, ms of a processor a picture: %s", t.c_str()); counting = false; }).detach();
#endif
    static u64 own; const u64 mine = on ? own_time() - idled : 0; if (on && before) log("  the thread itself needed %.2f ms of a processor for a picture", (mine - own) / 1e4 / 300); own = mine;
    static const bool swap = [] { const char* e = getenv("TMX_SWAP_PIXELS"); return e && atoi(e); }(); if (swap) { if (on && before) log("  these 300 pictures: named pixels %s", gpu::pixels_waited ? "waited for" : "late"); gpu::pixels_waited = !gpu::pixels_waited; }
    static const std::vector<u32> ways = [] { std::vector<u32> r; if (const char* e = getenv("TMX_SWAP_QUICK")) for (const char* p = e; *p; p += *p ? 1 : 0) { char* q; r.push_back((u32)strtoul(p, &q, 10)); p = q; if (!*p) break; } return r; }();      // TMX_SWAP_QUICK=0,1,3: another way every 300 pictures, to compare in one run
    if (!ways.empty()) { static u32 turn; if (on && before) log("  these 300 pictures: quick way %u", quick_way()); quick_way(ways[turn++ % ways.size()]); }
    before = now; memcpy(w, waited, sizeof w); memcpy(w2, spent, sizeof w2); ticks = t; c = x; y = z;
}
static std::atomic<bool> match_seen; static void look_for_match() { if (!match_seen && somebody_in_match()) { match_seen = true; log("the first match begins to load: somebody has a vehicle"); } }      // tests and the scripts that play look for these words
static void spot_flip() { static const u32 spot = [] { const char* e = getenv("TMX_SPOT"); return e ? (u32)strtoul(e, nullptr, 16) : 0; }(); if (!spot) return; static u64 was[2]; u64 now[2]; memcpy(now, g + kLocal + spot, 16); if (memcmp(now, was, 16)) { log("SPOT at flip %u: %016llX %016llX, before %016llX", flips + 1, _byteswap_uint64(now[0]), _byteswap_uint64(now[1]), _byteswap_uint64(was[0])); memcpy(was, now, 16); } }
// Pictures that came late are always in the log, with what the draws waited for: a player says "it stuttered", and here stands when and why. The first of a run and long pauses (loading) are no stutter.
// Late: 1.4 times what the rate allows; a line from twice as long on, if it is also half as long again as the middle one of the 15 before (stutter.h). Above 60 a second it is measured as if it were 60
// 400 lines at most. A film of 30 pictures a second in a menu of 60 once used them all up before the game was played: what is steadily slow is told every 30 s in one line, with the slowest ones
// TMX_PICTURES=FILE: a line for every picture, for measuring
#ifndef __linux__
// Was the game slow, or did other programs keep it waiting? Since the picture before: milliseconds in which the game's first thread had a processor; how busy the PC was, and how much of that was this program (Windows counts these two in steps of some 16 ms for each processor)
u64 first_thread_ticks();
struct Busy { double first, pc, own; };
static Busy busy_since(u64 ticks_a_ms) {
    static u64 was[4]; auto n = [](FILETIME f) { return (u64)f.dwHighDateTime << 32 | f.dwLowDateTime; }; FILETIME i{}, k{}, u{}, a, b, pk{}, pu{}; GetSystemTimes(&i, &k, &u); GetProcessTimes(GetCurrentProcess(), &a, &b, &pk, &pu); const u64 now[4]{ first_thread_ticks(), n(i), n(k) + n(u), n(pk) + n(pu) };
    const double all = (double)(now[2] - was[2]); Busy r{ ticks_a_ms ? (now[0] - was[0]) / (double)ticks_a_ms : 0, all > 0 ? 100 - (now[1] - was[1]) * 100. / all : 0, all > 0 ? (now[3] - was[3]) * 100. / all : 0 }; memcpy(was, now, sizeof was); return r;
}
#else
struct Busy { double first, pc, own; }; static Busy busy_since(u64) { return {}; }
#endif
static void look_for_stutter() { static Pace pace;
    static u64 before, making, translating, ticks, lines, pipelines, draws, stood[3], own; const u64 mine = own_time(), now = micros(), t = __rdtsc(), took = now - before, step = 1000000 / (rate_now() ? std::min(rate_now(), 60u) : 60); const gpu::ChipStats& x = gpu::chip_stats; const double ms = before ? (double)(t - ticks) / (took / 1000.0) : 1;
    const Busy busy = busy_since((u64)ms); if (before && took > step * 7 / 5 && took < 2000000) { late_pictures++; late_longest = std::max(late_longest, took); if (took > step * 2 && pace.sticks_out(took) && lines++ < 400) log("picture %u came after %.0f ms: waited %.0f for the game's labels, %.0f for its commands, %.0f for the screen; %llu draws, this thread worked %.0f ms; %llu pipelines took %.0f, new shaders %.0f; the game's first thread had a processor for %.0f ms, the PC was %.0f %% busy, this program %.0f", (u32)flips, took / 1000.0, (waited[ON_LABEL] - stood[ON_LABEL]) / 1000.0, (waited[ON_COMMANDS] - stood[ON_COMMANDS]) / 1000.0, (waited[ON_SCREEN] - stood[ON_SCREEN]) / 1000.0, x.draws - draws, (mine - own) / 10000.0, x.pipelines - pipelines, (x.making - making) / ms, (x.translating - translating) / ms, busy.first, busy.pc, busy.own); }
    static FILE* const file = [] { const char* e = getenv("TMX_PICTURES"); return e && *e ? fopen(e, "w") : nullptr; }(); if (before && file) { fprintf(file, "%u %.3f %.2f %.2f %.2f %.2f %llu %.2f %llu %.2f %.2f %.0f %.0f\n", (u32)flips, seconds(), took / 1000.0, (waited[ON_LABEL] - stood[ON_LABEL]) / 1000.0, (waited[ON_COMMANDS] - stood[ON_COMMANDS]) / 1000.0, (waited[ON_SCREEN] - stood[ON_SCREEN]) / 1000.0, x.draws - draws, (mine - own) / 10000.0, x.pipelines - pipelines, (x.making - making + x.translating - translating) / ms, busy.first, busy.pc, busy.own); if (!(flips % 64)) fflush(file); }
    if (before) { static u64 told; if (!told) told = now; pace.add(took); if (now - told >= 30000000) { told = now; if (const std::string s = pace.text(); !s.empty()) log("%s", s.c_str()); } }
    before = now; ticks = t; making = x.making; translating = x.translating; pipelines = x.pipelines; draws = x.draws; memcpy(stood, waited, sizeof stood); own = mine;
}
// With flips_behind (game.h): the flip is only noted, the reader goes on with the next picture, and the signal says that it is done. Until then label 1 is not 0, which is what cellGcmSetWaitFlip waits for. A second flip waits for the first
static void flip_behind() { for (const u64 since = micros(); flip_due && micros() - since < 100000;) { ResetEvent(vblank_event); if (flip_due) WaitForSingleObject(vblank_event, 20); } st32(g + labels + 0x10, 1); _ReadWriteBarrier(); flip_due = true; }
static void behind_shown() { flip_status = 0; last_flip = micros(); for (u32 i = 0; i < 16; i += 4) st32(g + labels + 0x10 + i, 0); st32(g + device + 0x10, 0); flip_due = false; if (u32 f = flip_handler) interrupt(f, 1); }      // only the display's thread
static void flip(u32 id, bool prepared) { bool behind = false; timeline_picture(); spot_flip(); look_for_stutter(); look_for_match(); say_flipped(); static const bool counted = getenv("TMX_STATS") != nullptr; { const u64 since = counted ? own_time() : 0; rate_wait(); if (counted) idled += own_time() - since; } if (flip_mode == 2 && (rate_now() == own_rate || rate_by_signal)) { u64 since = micros(); if (!prepared && flips_behind) { flip_behind(); behind = true; } else if (!prepared) { ResetEvent(vblank_event); flip_due = true; WaitForSingleObject(vblank_event, 100); } waited[ON_SCREEN] += micros() - since; } u32 n = ++flips; if (n <= 3 || !(n % 300)) log("flip %u, screen %u (%ux%u)", n, id, screens[id].width, screens[id].height); statistics(n); if (prepared || behind) return; for (u32 i = 0; i < 16; i += 4) st32(g + labels + 0x10 + i, 0); st32(g + device + 0x10, 0); flip_unsaid = true; }   // the library's own wait for a flip is label 1
// Recording of whole frames, as test material for the renderer: TMX_CAPTURE=folder, TMX_CAPTURE_AT=flip,flip,... Everything as the chip sees it, in the host's byte order,
// memory in the console's. "TMXF", version, number of commands; registers, vertex program, constants at the frame's start; { method, value }...; screens; { address space, offset, size }, bytes... until space = ~0; then the vertex program from 512 on
// TMX_CAPTURE_KEY=1: F9 in the game's window (player.cpp) records the next two frames and a picture, for a fault that only a player gets to. Five times at most: a frame is some hundred MB
std::atomic<u32> capture_asked; extern const bool capture_key; const bool capture_key = [] { const char* e = getenv("TMX_CAPTURE_KEY"); return e && *e && *e != '0' && getenv("TMX_CAPTURE"); }();
static struct Capture { bool on; const char* folder = getenv("TMX_CAPTURE"); std::vector<u32> at, commands; std::unique_ptr<gpu::State> start; } capture;
bool card_lost_early() { return gpu::card_lost && !match_seen; }          // nothing has been played yet: launcher/src/app.cpp may start the program once more
static void capture_flip(u32 id) {
    if (!capture.folder) return; if (capture.at.empty()) { const char* a = getenv("TMX_CAPTURE_AT"); for (std::string s = a ? a : capture_key ? "1" : "300"; !s.empty(); s = s.find(',') == s.npos ? "" : s.substr(s.find(',') + 1)) capture.at.push_back((u32)atoi(s.c_str())); }
    if (static u32 taken; capture_key && capture_asked.exchange(0) && taken < 5) { taken++; CreateDirectoryA(capture.folder, nullptr); log("F9: frames %u and %u are recorded", flips + 2, flips + 4); capture.at.push_back(flips + 2); capture.at.push_back(flips + 4);
        const gpu::Shown s{ gpu::LOCAL, screens[id].offset, screens[id].pitch, screens[id].width, screens[id].height }; char n[300]; snprintf(n, sizeof n, "%s/key%05u.png", capture.folder, flips + 1); if (drawing && !gpu::screenshot(s, n)) log("no picture of flip %u", flips + 1); }
    if (capture.on) {
        if (drawing) { gpu::write_back(gpu::LOCAL, 0, ~0u); gpu::write_back(gpu::MAIN, 0, ~0u); }
        char name[300]; snprintf(name, sizeof name, "%s/frame%05u.tmxf", capture.folder, flips + 1); FILE* f = fopen(name, "wb"); if (!f) stop("cannot write %s", name); u32 h[4] = { 0x46584D54, 1, (u32)capture.commands.size() / 2, id }; fwrite(h, 1, 16, f); const gpu::State& s = *capture.start;
        fwrite(s.reg, 1, sizeof s.reg, f); fwrite(s.program, 1, 512 * 16, f); fwrite(s.constants, 1, sizeof s.constants, f); fwrite(capture.commands.data(), 4, capture.commands.size(), f); fwrite(screens, 1, sizeof screens, f);
        std::vector<u8> piece(0x100000); auto part = [&](u32 space, u32 offset, u32 ea) { static const u8 none[4096] = {}; bool any = false; for (u32 i = 0, k; i < 0x100000; i += k) { MEMORY_BASIC_INFORMATION x; const bool known = VirtualQuery(g + ea + i, &x, sizeof x); k = known ? (u32)std::min<u64>(0x100000 - i, (u8*)x.BaseAddress + x.RegionSize - (g + ea + i)) : 0x1000; if (known && x.State == MEM_COMMIT && !(x.Protect & (PAGE_NOACCESS | PAGE_GUARD))) memcpy(&piece[i], g + ea + i, k); else memset(&piece[i], 0, k); } for (u32 i = 0; i < 0x100000 && !any; i += 4096) any = memcmp(&piece[i], none, 4096) != 0; if (any) { u32 p[3] = { space, offset, 0x100000 }; fwrite(p, 1, 12, f); fwrite(piece.data(), 1, 0x100000, f); } };      // a game may have mapped more than it has memory for
        for (u32 i = 0; i < kLocalSize >> 20; i++) part(0, i << 20, kLocal + (i << 20)); for (u32 i = 0; i < 0x200; i++) if (ea_of_io[i] != 0xFFFF) part(1, i << 20, (u32)ea_of_io[i] << 20); u32 end[3] = { ~0u, 0, 0 }; fwrite(end, 1, 12, f); fwrite(s.program[512], 1, sizeof s.program - 512 * 16, f); fclose(f); log("frame %u recorded: %zu commands", flips + 1, capture.commands.size() / 2); capture.on = false;
    }
    static std::vector<u32> marks = [] { std::vector<u32> v; if (const char* e = getenv("TMX_CAPTURE_DRAWS")) for (std::string s = e; !s.empty(); s = s.find(',') == s.npos ? "" : s.substr(s.find(',') + 1)) v.push_back((u32)atoi(s.c_str())); return v; }(); static u64 had; static u32 rest; u64 drawn = gpu::chip_stats.draws - had; had = gpu::chip_stats.draws; if (rest) rest--;
    for (size_t i = 0; !rest && !capture.on && i < marks.size(); i++) if (drawn >= marks[i] && drawn < marks[i] + 300) { marks.erase(marks.begin() + (long)i); rest = 300; capture.at.push_back(flips + 2); }
    for (u32 a : capture.at) if (a == flips + 2) { capture.on = true; capture.commands.clear(); if (!capture.start) capture.start = std::make_unique<gpu::State>(); *capture.start = chip; }
}
std::atomic<u32> shots_wanted;                                         // game.h
static void shots(const gpu::Shown& s) {                              // pictures of the running game
    static const char* folder = getenv("TMX_SHOT"); if (!folder || !drawing) return; struct Moment { double at, every; bool seconds, done; }; static std::vector<Moment> list; static bool read; double now = seconds();
    if (!read) { read = true; CreateDirectoryA(folder, nullptr); const char* a = getenv("TMX_SHOT_AT"); for (std::string x = a ? a : "+10s"; !x.empty(); x = x.find(',') == x.npos ? "" : x.substr(x.find(',') + 1)) { bool again = x[0] == '+'; char* end; double v = strtod(x.c_str() + again, &end); list.push_back({ v, again && v > 0 ? v : 0, *end == 's', false }); } }
    static const bool asked = getenv("TMX_SHOT_ASK") != nullptr; if (asked) if (std::string f = std::string(folder) + "/ask.txt"; FILE* q = fopen(f.c_str(), "rb")) {      // TMX_SHOT_ASK=1: a file ask.txt with a name in it asks for a picture of the next flip
        char n[80]{}; fread(n, 1, sizeof n - 1, q); fclose(q); remove(f.c_str()); if (capture_key && !strcmp(n, "frame")) capture_asked = 1; std::string to = std::string(folder) + "/" + n + ".png"; if (gpu::screenshot(s, to.c_str())) log("picture %s", to.c_str()); }
    bool shoot = false; for (Moment& m : list) if (!m.done && (m.seconds ? now >= m.at : flips + 1 >= m.at)) { shoot = true; if (m.every > 0) while (m.at <= (m.seconds ? now : flips + 1)) m.at += m.every; else m.done = true; }
    static const u32 row = [] { const char* e = getenv("TMX_SHOT_ROW"); return e ? (u32)std::max(1, atoi(e)) : 1u; }(); if (shots_wanted) { shots_wanted--; shoot = true; } else if (shoot) shots_wanted = row - 1;      /* TMX_SHOT_ROW: so many pictures one after the other at each moment */ if (!shoot) return; char name[300]; snprintf(name, sizeof name, "%s/shot_%05.1fs_flip%05u.png", folder, now, flips + 1); static const bool as_shown = getenv("TMX_SHOT_WINDOW") != nullptr; RECT r{}; if (as_shown) GetClientRect(gpu::window(), &r);       /* as the window shows it, scaled down */
    if (as_shown && r.right > 0 && r.bottom > 0 ? gpu::window_picture(s, (u32)r.right, (u32)r.bottom, name) : gpu::screenshot(s, name)) log("picture %s", name); else log("no picture of flip %u: nothing was drawn there", flips + 1);
}
static void tour() {                                                  // TMX_PICTURE_TOUR=70:resolution=2560x1440,75:effects=gpu,80:scale=2 (seconds after the start : what the menu would change)
    static const char* s = getenv("TMX_PICTURE_TOUR"); double at; char name[32], v[32]; int n = 0; while (s && sscanf(s, "%lf:%31[^=]=%31[^,]%n", &at, name, v, &n) == 3 && seconds() >= at) {
        log("tour: %s = %s from flip %u on", name, v, flips + 1); if (!strcmp(name, "resolution")) gpu::picture_size(gpu::lines_of(v), 0); else if (!strcmp(name, "scale")) gpu::picture_size(~0u, (float)atof(v)); else if (!strcmp(name, "fps")) rate_ask(v); else if (!game.option || !game.option(name, v)) log("tour: there is no such option"); s += n; s = *s == ',' ? s + 1 : nullptr; }
}
static struct Passed { u32 place, value, came, went, looks; } passed[64]; static u32 passed_count;      // the last labels that the reader waited for, for the log before a stop (lost_way)
static u32 released(u32 at, u32 back, u32 most = 1u << 18); static bool gate_ahead = false; static std::atomic<bool>& counts_anew(); static u32 behind_at = ~0u, behind_back, anew = ~0u; static constexpr u32 kNear = 1024;      // what follows the command at hand (~0: words that were taken along), and how much lies ahead of there, counted at the end of a wait
static void method(Thread& t, u32 at, u32 x) {
    if (at == 0x1800 && gpu::chip_asked(x)) answer_reports();
    if (at == 0x1800 && x >> 28 == 7 && game.marked) { game.marked(x >> 24 & 15); return; }      // no kind of report of the chip: a mark that the game's own part here put among the commands
    if (capture.on) { capture.commands.push_back(at); capture.commands.push_back(x); } if (at == 0x1808 && !x) { gpu::Ticks t{ spent[0] }; gpu::chip_method(chip, at, x); } else gpu::chip_method(chip, at, x);
    switch (at) {
    case 0x0100: if (auto* p = photo::hooks.load(); p && x == photo::kFlat) { p->flat(chip); } break;
    case 0x0050: before_label(); _ReadWriteBarrier(); st32(g + control + 8, x); break;
    case 0x0068: { u32 a = semaphore_place(chip(0x60), chip(0x64)); t.on = a; Passed& p = passed[passed_count++ & 63]; p = { a, x, (u32)(__rdtsc() >> 12), 0, 0 }; Waiting w{ ON_LABEL }; for (u32 i = 0; rd(a) != x; i++, p.looks++) { if (i == 1) t.doing = "label"; w.a_little(a, [&] { return rd(a) == x; }); } p.went = (u32)(__rdtsc() >> 12); t.doing = nullptr; if (behind_at != ~0u && !counts_anew()) { if (p.looks) anew = released(behind_at, behind_back); else { const bool was = gate_ahead; anew = released(behind_at, behind_back, kNear); if (anew == kNear) anew = ~0u, gate_ahead = was; } } if (drawing) { gpu::Ticks k{ spent[3] }; gpu::chip_waited(chip); } break; }      // counted before the look: a gate that was opened until now is covered by it. Where the label was there already only the next 1024 commands are looked through for a gate: a game had 25 such labels in a picture, and all of it was counted at each. A gate further on is missed if the game has written it over commands that were released, as many as before, and opens it before the reader comes
    case 0x0104: before_label(); if ((chip(0x180) & ~7u) == 0x66604208) { u32 a = io_address(0x0F100000 + ((chip(0x180) & 7) ^ 7) * 0x40); if (!a) { log("a notification, but its place is not mapped"); break; } st64(g + a, micros() * 1000); _ReadWriteBarrier(); st64(g + a + 8, 0); } else if (chip(0x180) == 0x66604200) { st64(g + notices, micros() * 1000); _ReadWriteBarrier(); st64(g + notices + 8, 0); } break;   // { time, 0 = done }
    case 0x006C: before_label(); st32(g + semaphore_place(chip(0x60), chip(0x64)), x); break;
    case 0x1D70: before_label(gpu::counting_label && chip(0x1D6C) == gpu::counting_label); st32(g + semaphore_place(0, chip(0x1D6C)), (x & 0xFF00FF00) | (x & 0xFF) << 16 | (x >> 16 & 0xFF)); break;
    case 0x1D74: before_label(); st32(g + semaphore_place(0, chip(0x1D6C)), x); break;
    case 0x1800: { const u32 to = chip(0x1A8), o = x & 0xFFFFFF, a = to == 0xBAD68000 ? io_address(0x0E000000 + o) : to == 0xFEED0001 ? io_address(o) : to == 0xFEED0000 ? kLocal + o : reports + (o & 0x7FFF); if (!a) { log("report to %X, which is not mapped", x); break; }      // where to: a window for reports in main memory, main memory itself (an early game waits 0.2 s for each that does not come), graphics memory, the library's own place
        // The other two places give the newest value that is there, a picture old: right for a game that asks about the same thing at the same place every time. One that takes the next places round and round gets the answer for another
        // thing, and what stands in plain sight is left out, a patch here and a patch there. Such a game sets TMX_EXACT_REPORTS=1 ([start]): its questions are noted too, and one wait answers all of them
        static const char* exact = [] { const char* e = getenv("TMX_EXACT_REPORTS"); return e ? e : exact_counts ? "1" : nullptr; }(); if (drawing && report_noted(to, exact)) { if (game.asked) game.asked(a); gpu::chip_ask(x, a); break; } before_label(); u64 samples = 0; gpu::chip_report(chip, x >> 24, samples); write_report(a, samples); break; }
    case 0xE920: case 0xE924: case 0xE940: { if (x > 7) stop("flip to screen %u", x); answer_reports(); gpu::Shown s{ gpu::LOCAL, screens[x].offset, screens[x].pitch, screens[x].width, screens[x].height }; { gpu::Ticks t{ spent[2] }; if (auto* p = photo::hooks.load()) { gpu::chip_tell(0x100); gpu::light_end(); p->flip(s); } gpu::show_moment = rate_moment(flips_shown + 1); gpu::hold_picture = rate_hold; gpu::chip_flip(chip, s); } tour(); shots(s); capture_flip(x); while (gpu::window_hooks.held && gpu::window_hooks.held()) { gpu::game_held++; close_when_asked(); Sleep(2); } flip(x, at == 0xE940); if (u32 f = at == 0xE940 ? queue_handler.load() : 0) interrupt(f, 1); close_when_asked(); break; }
    case 0xEB00: before_label(); if (u32 f = user_handler) interrupt(f, x); break;
    }
}
// What the library writes into the chip before the game's first command. Many games never say these again, for instance with which depth they clear. From memory: only registers whose 0 means nothing sensible, or the wrong end
static void first_registers(gpu::State& s) {
    static const u32 r[][2] = { { 0x1D8C, 0xFFFFFF00 } /* clears: the farthest depth, stencil 0 */, { 0x324, 0x01010101 } /* all components */, { 0xA6C, 0x201 }, { 0xA70, 1 } /* depth: less, written */, { 0x308, 0x207 } /* alpha: always */, { 0x314, 0x00010001 }, { 0x320, 0x80068006 } /* blending: one, nothing, added */, { 0x1830, 0x405 }, { 0x1834, 0x901 } /* faces */,
        { 0x378, 0x1503 } /* logic: copy */, { 0x32C, 0xFF }, { 0x330, 0x207 }, { 0x338, 0xFF }, { 0x33C, 0x1E00 }, { 0x340, 0x1E00 }, { 0x344, 0x1E00 }, { 0x34C, 0xFF }, { 0x350, 0x207 }, { 0x358, 0xFF }, { 0x35C, 0x1E00 }, { 0x360, 0x1E00 }, { 0x364, 0x1E00 } /* stencil: always, kept */, { 0x368, 0x1D01 } /* smooth */, { 0x1828, 0x1B02 }, { 0x182C, 0x1B02 } /* filled */, { 0x1D7C, 0xFFFF0000 } /* all samples */,
        { 0x8C0, 0x10000000 }, { 0x8C4, 0x10000000 }, { 0xA00, 0x10000000 }, { 0xA04, 0x10000000 } /* scissor and viewport: 4096 across and down */, { 0xA20, 0x45000000 }, { 0xA24, 0x45000000 }, { 0xA28, 0x3F000000 }, { 0xA30, 0x45000000 }, { 0xA34, 0x45000000 }, { 0xA38, 0x3F000000 }, { 0x398, 0x3F800000 } /* 2048, 2048, 0.5 and the depths 0 to 1 */, { 0x1EE0, 0x3F800000 }, { 0x3B8, 8 } /* points and lines of one pixel */ };
    for (auto [at, x] : r) s.reg[at >> 2] = x;
}
static void start_drawing() {
    first_registers(chip); chip.memory = &game_memory; for (u32 i = 0; i < 16; i++) chip.reg[(0x1C0C + i * 16) >> 2] = 0x3F800000;                 // vertex values without an array start as 0, 0, 0, 1 (assumed: the console's real defaults are not known)
    if (number("TMX_NULL_GPU", 0)) { log("nothing is drawn (TMX_NULL_GPU)"); return; } gpu::Settings s; s.window = number("TMX_WINDOW", 1) != 0; s.vsync = number("TMX_VSYNC", 1) != 0; s.check = number("TMX_VK_CHECK", 0) != 0; s.fullscreen = number("TMX_FULLSCREEN", 0) != 0; if (const char* x = getenv("TMX_SCALE")) if (atof(x) > 0) s.scale = (float)atof(x); if (const char* x = getenv("TMX_RESOLUTION")) s.lines = gpu::lines_of(x);
    const char* store = getenv("TMX_SHADER_STORE"); gpu::shader_store(store ? store : "build/run/shaders"); gpu::pipes_files(game_file().program_files(), { paths.disc, paths.update }); tell_player = s.window && !getenv("TMX_SECONDS") && !getenv("TMX_HIDDEN_WINDOW");
    if (std::string e = gpu::shader_trouble(); !e.empty()) stop("%s", e.c_str());
    card_thread = GetCurrentThreadId(); card_quiet = quiet; gpu::recorder_begins = [] { place_own("recorder"); heavy_thread(false); }; gpu::window_closes = gpu::pipes_halt; if (gpu::window_asked()) gpu::pipes_halt(); { int x = UNUSED; if (!card.compare_exchange_strong(x, USED)) for (;;) Sleep(1000); } gpu::upscale::home = paths.user + "/upscalers"; gpu::chip_start(chip, s); drawing = gpu::device.device != nullptr; if (drawing && game.card_start) game.card_start(g); if (!drawing) stop("The graphics card or its driver cannot be used: Vulkan 1.3 is needed. A newer driver may help.");
}
u32 chip_offset_of(u32 ea) { u32 o; return to_offset(ea, o) == OK ? o : ~0u; }      // game.h
u32 gate_word(u32 ea) {                                                // game.h. In the form 0x20000000 | offset, the only one that a game was seen to use as a gate
    if (!control) return 0; const u16 p = *(volatile u16*)&io_of_ea[ea >> 20 & 0xFFF]; return p == 0xFFFF ? 0 : 0x20000000 | (u32)p << 20 | (ea & 0xFFFFF);
}
u32 commands_read() { return control ? io_address(rd(control + 4)) : 0; }      // game.h: where the drawing thread reads
// gate_ahead: released() stopped at a closed gate
static u32 released(u32 at, u32 back, u32 most) {                               // how many steps of run_queue's loop lie ahead before PUT or a closed gate: what they draw was written before they were released, that is before now
    u32 put = rd(control), n = 0; gate_ahead = false; for (; at != put && n < most; n++) {
        u32 a = io_address(at); if (!a) break; u32 h = rd(a); if ((h & 0xE0000003) == 0x20000000 || (h & 3) == 1) { u32 to = (h & 3) == 1 ? h & 0xFFFFFFFC : h & 0x1FFFFFFC; if (to == at) { gate_ahead = true; break; } at = to; }
        else if ((h & 3) == 2) { if (back) break; back = at + 4; at = h & 0xFFFFFFFC; } else if ((h & 0xFFFF0003) == 0x00020000) { if (!back) break; at = back; back = 0; } else if (h & 0xA0030003) break; else at += 4 + (h >> 18 & 0x7FF) * 4;
    }
    gpu::statistics.counted += n; return n;
}
// Something that is no command where the reader is: what stands there and before it, and around the call it came in by. For the log, before the stop. Then a second look: words that are others now were being written at that moment
static struct Turn { u32 from, to, when; } turns[32]; static u32 turn_count, straight = ~0u;      // the reader's last jumps, calls and returns, for lost_way
void (*lost_more)();                                                  // tests: what a game's part has to say about it
static void lost_way(u32 get, u32 back) {
    if (lost_more) lost_more();
    { const u32 now = (u32)(__rdtsc() >> 12); for (u32 i = turn_count > 32 ? turn_count - 32 : 0; i < turn_count; i++) log("  the reader went from %X to %X, %d steps ago", turns[i & 31].from, turns[i & 31].to, (int)(now - turns[i & 31].when));  for (u32 k = 1; k <= 2 && k <= turn_count; k++) { const u32 from = turns[(turn_count - k) & 31].from; const u32 e = io_address(from); if (!e) continue; std::string b; char w[12]; for (int i = -24; i < 16; i++) { const u32 a = io_address(from + i * 4); snprintf(w, sizeof w, i ? " %08X" : " [%08X]", a ? rd(a) : 0); b += w; } log("  around %X (memory %08X):%s", from, e, b.c_str()); spu_moved_near(e - 0x40, e + 0x20); } }
    static u32 was[2][160]; const u32 from[2] = { get - 0x100, back - 0x240 }; for (int k = 0; k < 2; k++) for (u32 i = 0; i < 160; i++) { const u32 a = io_address(from[k] + i * 4); was[k][i] = a ? rd(a) : 0; }
    { const u32 now = (u32)(__rdtsc() >> 12); for (u32 i = passed_count > 24 ? passed_count - 24 : 0; i < passed_count; i++) { const Passed& p = passed[i & 63]; log("  the reader waited for label %X to be %X: came %d steps ago, went on after %d, looked %u times", p.place - labels, p.value, (int)(now - p.came), (int)(p.went - p.came), p.looks); } spu_moved_near(labels, labels + 0x1000); }
    log("what the SPUs have moved there last, a step is about 1 us:"); if (const u32 a = io_address(get)) spu_moved_near(a - 0x100, a + 0x100); log("and where the call is:"); if (const u32 a = io_address(back)) spu_moved_near(a - 0x40, a + 0x10);
    Sleep(20); log("graphics commands: the reader is at %X, came by a call before %X, put %X, flips %u", get, back, rd(control), (u32)flips); for (int k = 0; k < (back ? 2 : 1); k++) for (u32 i = 0; i < 160; i += 8) { char b[200]; int n = snprintf(b, sizeof b, "  %8X:", from[k] + i * 4); for (u32 j = 0; j < 8; j++) { const u32 a = io_address(from[k] + (i + j) * 4), now = a ? rd(a) : 0; n += snprintf(b + n, sizeof b - (size_t)n, now == was[k][i + j] ? " %08X" : " %08X!", was[k][i + j]); } log("%s", b); }
}
static std::atomic<u32> pass_by{ ~0u };                                 // the place that the reader must have gone through before the game may release more (reader_leaves); ~0: it has, or nobody asks
static std::atomic<u64> reader_at{ 0 };                                // where the reader is and, inside a called list, where it will go on afterwards (0: nowhere): in one piece, for next_segment
// The jump right behind a flip, read before the flip is done. The console's flip takes no time, ours waits for the screen. A game whose own label stands before the flip takes that label as the end of the picture and
// writes the next one over the jump meanwhile: read afterwards, it is the middle of some new command. 0: no jump, not handed over yet, or a gate, which is to be read when it opens
static u32 jump_behind(u32 at) { if (at == rd(control)) return 0; _ReadWriteBarrier(); const u32 a = io_address(at); if (!a) return 0; const u32 h = rd(a), to = (h & 0xE0000003) == 0x20000000 ? h & 0x1FFFFFFC : (h & 3) == 1 ? h & 0xFFFFFFFC : at; return to == at ? 0 : to; }
// The console's chip fetches commands ahead of what it does. A game that writes its label for "this picture is done" before the flip writes the next picture's commands over the flip and the jump behind it as soon as it sees that label:
// harmless there, here a flip to screen 1010101 or a command that is none, whenever the PC is busy. So before a label can be seen, the next commands are taken along, as far as they are released, up to a gate or a wait
static struct Kept {
    static constexpr u32 kMost = 64; struct { u32 at, word; } list[kMost]; u32 n = 0, i = 0, end = 0, gate = ~0u; bool told = true;      // gate: where the last one ended at a closed gate. told: the renderer knows that these came into sight
    bool has(u32 at) const { return i < n && list[i].at == at; }
    void take(u32 from) {
        if (i == n) i = n = 0, end = from; else if (i) { memmove(list, list + i, (n - i) * sizeof *list); n -= i; i = 0; }
        for (const u32 put = rd(control); end != put && n < kMost;) {
            const u32 a = io_address(end); if (!a) return; const u32 h = rd(a); told = false; if ((h & 0xE0000003) == 0x20000000 || (h & 3) == 1) { const u32 to = (h & 3) == 1 ? h & 0xFFFFFFFC : h & 0x1FFFFFFC; if (to == end) { gate = end; return; } list[n++] = { end, h }; end = to; continue; }
            const u32 many = h >> 18 & 0x7FF; if (h & 0xA0030003 || (h & 0xFFFC) <= 0x68 && (h & 0xFFFC) + many * 4 > 0x68 || n + 1 + many > kMost || (end & 0xFFFFF) + 4 + many * 4 > 0x100000 || (put > end && put - end < 4 + many * 4)) return;
            for (u32 k = 0; k <= many; k++) list[n++] = { end + k * 4, rd(a + k * 4) }; end += 4 + many * 4;
        }
    }
} kept;
std::atomic<bool> count_anew{ false };                                // set when the reader starts, and for good as soon as a game writes over commands that it has released; a test changes it
static std::atomic<bool>& counts_anew() { return count_anew; }
static void written_over(u32 at) { if (!count_anew.exchange(true)) log("graphics commands: the game writes over some that it has released (near %X): from now on they are counted anew behind each label", at); }
static void run_queue(Thread& t) {
    if (const u32 late = number("TMX_CARD_LATE", 0)) Sleep(late);       // for the test: a card that takes its time (milliseconds)
    start_drawing(); u32 get = rd(control + 4), back = 0, ahead = 0; reader_at = (u64)get << 32;
    // A label may let the game write over what comes behind it, and then the count of what lies ahead is wrong. The shelf and the mirror need it exact: they count anew behind every label. For a game with many labels in a picture that is most of
    // the reader's work (25 labels: 470000 commands counted a picture, a sixth of the thread's time). Without them the count only finds the gates: it goes on, and is made anew wherever the reader had to wait. A game that is seen to write over
    // commands it has released (words taken along are others in memory by now, or the count does not end where the commands do) is counted for exactly from then on
    count_anew = gpu::shelf_wanted() || gpu::mirror_wanted(); reader_ready = true;
    // Where the reader is, for the game. It must be told before "the flip is done" is: a game that believes the flip looks at the place next, and with the old one it takes the reader for gone, releases two pictures more, and the end of the queue
    // is the very place where the reader stands. It then sleeps for ever. Seen on a busy PC, where Windows took the thread off its processor between the two
    const auto stands = [&] { _ReadWriteBarrier(); reader_at.store((u64)get << 32 | back, std::memory_order_release); st32(g + control + 4, get); };
    for (;;) {
        if (get == rd(control)) { if (ahead) { written_over(get); ahead = 0; } t.doing = "graphics commands"; Waiting w{ ON_COMMANDS }; while (get == rd(control)) w.a_little(control, [&] { return get != rd(control); }); t.doing = nullptr; }
        if (get == pass_by.load(std::memory_order_relaxed)) pass_by = ~0u;      // it reads on from here, whatever PUT becomes now
        if (get != straight) { turns[turn_count++ & 31] = { straight, get, (u32)(__rdtsc() >> 12) }; straight = get; }
        const bool own = kept.has(get); if (!own && kept.i != kept.n) kept.i = kept.n = 0; if (own && count_anew || kept.gate == get) ahead = 0;
        if (own && !kept.told) { kept.told = true; gpu::memory_doubt(); } if (own && (gate_ahead && !ahead || kept.gate == get)) { gate_ahead = false; if (kept.gate == get) kept.gate = ~0u; gpu::chip_gate(chip); }
        u32 taken = 0; if (!capture.on && ahead && !own) if (const u32 a = io_address(get)) {      // most commands only set values: as many of them at once as are released, in one piece, and before anybody waits long to hear how far the reader is
            const u32 put = rd(control); u32 bytes = std::min(0x100000 - (get & 0xFFFFF), 0x2000u), headers; if (put > get) bytes = std::min(bytes, put - get); if (const u32 k = gpu::chip_run(chip, g + a, bytes, ahead, headers, taken)) { if (pass_by.load(std::memory_order_relaxed) - get < k) pass_by = ~0u; get += k; straight = get; ahead -= headers; _ReadWriteBarrier(); reader_at.store((u64)get << 32 | back, std::memory_order_release); st32(g + control + 4, get); if (!taken) continue; }
        }
        if (ahead) ahead--; else if (!own) { const bool gate = gate_ahead || kept.gate == get; kept.gate = ~0u; ahead = released(get, back); if (gate && (ahead || !gate_ahead)) gpu::chip_gate(chip); if (ahead) ahead--; gpu::memory_doubt(); }      // new commands came into sight. The next draw looks
        static u32 before, now_at; before = now_at; now_at = get; u32 a = io_address(get); _mm_prefetch((const char*)g + a + 512, _MM_HINT_T0); _mm_prefetch((const char*)g + a + 576, _MM_HINT_T0); if (!a) lost_way(before, back), stop("the graphics commands go on at offset %X, which is not mapped (put %X)", get, rd(control)); u32 h = own ? kept.list[kept.i++].word : rd(a);
        if ((h & 0xE0000003) == 0x20000000) { u32 to = h & 0x1FFFFFFC; if (to == get) { if (ahead) written_over(get); t.doing = "a gate in the graphics commands"; Waiting w{ ON_COMMANDS }; while (rd(a) == h) w.a_little(a, [&] { return rd(a) != h; }); t.doing = nullptr; ahead = 0; gate_ahead = true; continue; } get = to; stands(); say_flipped(); } else if ((h & 3) == 1) get = h & 0xFFFFFFFC; else if ((h & 3) == 2) { if (back) lost_way(get, back), stop("a second call inside graphics commands at %X", get); back = get + 4; get = h & 0xFFFFFFFC; }
        else if ((h & 0xFFFF0003) == 0x00020000) { if (!back) lost_way(get, 0), stop("a return without a call in graphics commands at %X", get); get = back; back = 0; }
        else if (h & 0xA0030003) lost_way(get, back), stop("graphics command %08X at %X is not one", h, get);
        else {
            u32 at = h & 0xFFFC, n = h >> 18 & 0x7FF, step = h & 0x40000000 ? 0 : 4, i = taken; at += taken * step; const bool is_flip = at == 0xE920 || at == 0xE924 || at == 0xE940; const u32 after = get + 4 + n * 4; const u32* words = nullptr; u32 copy[Kept::kMost]; if (own) { for (u32 k = 0; k < n; k++) copy[k] = kept.list[kept.i++].word; words = copy; bool same = rd(a) == h; for (u32 k = 0; k < n; k++) same &= rd(a + 4 + k * 4) == copy[k]; if (!same) written_over(get), ahead = 0; } behind_at = kept.has(after) ? ~0u : after; behind_back = back;
            for (u32 k = i, m = at; k < n; k++, m += step) if (m == 0x6C || m == 0x1D70 || m == 0x1D74) { kept.take(after); break; }
            u32 onward = 0; if (is_flip && kept.has(after)) { if (const u32 w = kept.list[kept.i].word; (w & 0xE0000003) == 0x20000000 || (w & 3) == 1) { kept.i++; onward = (w & 3) == 1 ? w & 0xFFFFFFFC : w & 0x1FFFFFFC; } } else if (is_flip) onward = jump_behind(after);
            const u32 p = !n || capture.on || words ? 0 : (get & 0xFFFFC) != 0xFFFFC ? a + 4 : io_address(get + 4);
            if (p && (p & 0xFFFFF) + n * 4 <= 0x100000) for (; i < n; i++, at += step) { const u32 k = gpu::chip_values(chip, at, step, g + p + i * 4, n - i); i += k; at += k * step; if (i == n) break; method(t, at & 0xFFFC, rd(p + i * 4)); }
            else if (words) for (; i < n; i++, at += step) method(t, at & 0xFFFC, words[i]);
            else for (; i < n; i++, at += step) { u32 p = io_address(get + 4 + i * 4); if (!p) stop("graphics commands run out of mapped memory at %X", get); method(t, at & 0xFFFC, rd(p)); } get = straight = after; if (anew != ~0u) { ahead = anew; anew = ~0u; } if (onward) { get = onward; if (ahead) ahead--; stands(); say_flipped(); }
        }
        stands();
    }
}
// The "second V" is a signal of its own beside the display's, by default at 59.94 a second (1); 2: with the display's lines, which here is the same; 3: none. Its function gets the number 1 like the other
static void second_v(Thread& t) { if (second_frequency == 3) return; last_second = micros(); if (u32 f = second_handler) guest_call(t.cpu, f, { 1 }); }
u32 signal_step(u32 rate, u32 told) { return !rate_by_signal ? 16683 : told ? 1000000 / told : signal_period(rate, own_rate); }      // microseconds from one signal of the display to the next
// A picture that waits for the signal is shown first, and only then is the game's function called: it may look whether the flip is done (Sony's OpenGL counts its signals from there, and loses one for each picture otherwise: 20 a second instead of 30)
static void signal_comes() {
    const bool due = flip_due; vblanks++; if (due && flips_behind) return behind_shown(), (void)SetEvent(vblank_event); SetEvent(vblank_event); if (due && (vblank_handler || second_handler)) for (const u64 since = micros(); flip_due && micros() - since < 3000;) SwitchToThread();
}
// This thread woke up late. A game that counts many short signals for each picture takes them for time: those that are missing follow at once, or its world goes slower than the clock on a busy PC. After a long stop they are forgotten
bool signal_made_up(u64 late, u32 told) { return rate_by_signal && told && late < 50000; }
// Up to this moment. Windows ends a sleep up to half a millisecond late, and each time by another amount: the end of the wait is rested then, and the thread goes before ordinary ones. Measured with 24 busy threads on 16 processors: with the one and not the other signals come 20 to 90 ms late, with both 2 to 5 microseconds.
// Not with few processors, where the game needs every one, and not for signals that follow each other quickly (four for each of 500 pictures): the rests would be all of the time, a whole processor that goes before the game. Linux sleeps exactly
static void signal_waits(u64 next, u64 now, u64 step) {
#ifdef _WIN32
    static const bool many = processors() > 8; static bool first; const bool exact = many && step >= 2000;
    if (exact != first) { first = exact; SetThreadPriority(GetCurrentThread(), exact ? THREAD_PRIORITY_ABOVE_NORMAL : THREAD_PRIORITY_NORMAL); } if (exact) return sleep_to(next, 600);
#endif
    (void)step; sleep_micros(next - now);
}
static void run_vblank(Thread& t) {
    u64 next = micros(); for (;;) { const u32 told = signals_a_second; const u64 step = signal_step(rate_now(), told); next += step; u64 now = micros(); if (next > now) signal_waits(next, now, step); else if (!signal_made_up(now - next, told)) next = now; signal_comes(); if (u32 f = vblank_handler) guest_call(t.cpu, f, { 1 }); second_v(t); }  // 59.94 a second
}

// ---- writing commands: { begin, end, current, function for a full buffer }
static u32 room(Ppu& c, u32 context, u32 words) { if ((u32)ld32(g + context + 8) + words * 4 > (u32)ld32(g + context + 4)) guest_call(c, (u32)ld32(g + context + 12), { context, words }); u32 at = rd(context + 8); st32(g + context + 8, at + words * 4); return at; }
static u32 buffer, buffer_size, segment;                              // the default queue: a ring of segments
static u64 next_segment(Ppu& c, u8* m) {
    u32 x = A(0), begin = rd(x), current = rd(x + 8), k = (begin - buffer) / segment, n = (k + 1) % (buffer_size / segment), to = buffer + n * segment + (n ? 0 : 0x1000), from, offset; to_offset(to, offset); to_offset(buffer + n * segment, from);
    u32 here; to_offset(current, here); st32(m + control, here); self(c).doing = "room for graphics commands";   // the reader comes up to the jump at most, so it is inside the next segment only if it is a lap behind
    auto inside = [&] { const u64 r = reader_at; const u32 get = (u32)(r >> 32), back = (u32)r; return get - from < segment || back && back - from < segment; };      // the second: it is in a called list and comes back into this segment. Its own place alone says nothing then
    for (u32 i = 0; inside(); i++) wait_a_little(i, control + 4, [&] { return !inside(); }); self(c).doing = nullptr; st32(m + current, 0x20000000 | offset); _ReadWriteBarrier(); st32(m + control, offset);
    st32(m + x, to); st32(m + x + 4, buffer + (n + 1) * segment - 4); st32(m + x + 8, to); return OK;
}
// Windows also counts a page as written when it is read for the first time, or again after it was taken out of the working set. An image would then lose what the chip drew: so all pages are touched and locked.
static void keep_present(u32 at, u32 size) {
    SIZE_T low, high; if (GetProcessWorkingSetSize(GetCurrentProcess(), &low, &high)) SetProcessWorkingSetSize(GetCurrentProcess(), low + size + (16u << 20), std::max(high, low + size + (512u << 20)));
    if (!VirtualLock(g + at, size)) { log("graphics memory cannot be locked (Windows error %lu)", GetLastError()); for (u32 p = 0; p < size; p += 0x1000) *(volatile u8*)(g + at + p) = 0; }
}
LIB(_cellGcmInitBody) {
    u32 size = A(1), io_size = A(2), io = A(3); if (area) return OK; memset(ea_of_io, 0xFF, sizeof ea_of_io); memset(io_of_ea, 0xFF, sizeof io_of_ea); if (!commit(kLocal, kLocalSize)) stop("Windows has no memory left for graphics"); keep_present(kLocal, kLocalSize);
    area = library_memory.take(0x20000, 0x1000); config = area; control = area + 0x1040; labels = area + 0x2000; device = area + 0x3000; reports = area + 0x8000; notices = area + 0x10000; first_context = area + 0x100; vblank_event = CreateEventW(nullptr, TRUE, FALSE, nullptr); if (u64 r = map_io(io, 0, io_size)) return r;
    st32(m + config, kLocal); st32(m + config + 4, io); st32(m + config + 8, kLocalSize); st32(m + config + 12, io_size); st32(m + config + 16, 650000000); st32(m + config + 20, 500000000); for (u32 i = 0; i < 0x1000; i += 4) st32(m + labels + i, 0x1337C0D3); st32(m + labels + 0x10, 0);      // label 1 is the library's own: 0 = no flip is under way, and none is before the first
    for (u32 i = 0; i < 2048 * 16; i += 16) { st64(m + reports + i, ~0ull); st32(m + reports + i + 8, 0); st32(m + reports + i + 12, ~0u); }
    buffer = io; buffer_size = size; segment = 0x8000; static u32 f = native_descriptor(next_segment); st32(m + first_context, io + 0x1000); st32(m + first_context + 4, io + segment - 4); st32(m + first_context + 8, io + 0x1000); st32(m + first_context + 12, f); st32(m + A(0), first_context); st32(m + control, 0x1000); st32(m + control + 4, 0x1000); st32(m + control + 8, 0);
    thread_start(thread_create("graphics", 0, 0, 0, 0x20000, false, run_queue)); thread_start(thread_create("graphics interrupts", 0, 0, 0, 0x20000, false, run_interrupts)); thread_start(thread_create("vertical sync", 0, 0, 0, 0x20000, false, run_vblank));
    // The console's chip reads from the first moment on. Opening a card can take seconds, and a game that runs on meanwhile writes over commands nobody has read: one lost the pictures it had sent before its first frame
    self(c).doing = "the graphics card"; while (!reader_ready) Sleep(1); self(c).doing = nullptr; return OK;
}
LIB(cellGcmGetConfiguration) { memcpy(m + A(0), m + config, 24); return OK; }
LIB(cellGcmGetControlRegister) { return control; }
// Private calls of an older library that Sony's OpenGL (PSGL) starts with; what they return is read in the console's own library, the code is ours.
// 1: the chip's version. 2: the number of the library's context. 12: the answers of the chip (reports). 13: the notices, 16 bytes each, that the chip writes when it is behind a "notify"
// 3: the name that the console's system has for an object which the old library calls BEEF.... or BBBB....; 0: there is none
LIB(_cellGcmFunc1) { return 0x5C; }
LIB(_cellGcmFunc2) { return 0x55555555; }
LIB(_cellGcmFunc12) { return reports; }
LIB(_cellGcmFunc13) { return notices; }
u32 object_name(u32 old) {
    static const u32 names[][2] = { { 0xBBBB0000, 0x31337303 }, { 0xBBBB0001, 0x3137C0DE }, { 0xBBBB1000, 0x31337808 }, { 0xBBBB1001, 0x3137AF00 }, { 0xBBBB2000, 0x313371C3 }, { 0xBBBB2001, 0x31337A73 }, { 0xBEEF2000, 0x66604200 }, { 0xBEEF2002, 0xFEED0000 }, { 0xBEEF2004, 0x66626660 },
        { 0xBEEF2005, 0xFEED0001 }, { 0xBEEF2006, 0x66606660 }, { 0xBEEF2007, 0x66616661 }, { 0xBEEF2008, 0x56616660 }, { 0xBEEF2009, 0x56616661 }, { 0xBEEF4097, 0x31337000 }, { 0xCCCC0001, 0xCAFEBABE } };
    for (auto& n : names) if (n[0] == old) return n[1]; return 0;
}
LIB(_cellGcmFunc3) { return object_name(A(0)); }
LIB(cellGcmGetLabelAddress) { return labels + (A(0) & 0xFF) * 16; }
LIB(cellGcmGetReportDataLocation) { u32 k = A(0); if (A(1) == 1) { u32 a = io_address(0x0E000000 + k * 16); return a ? ld32(m + a + 8) : 0; } return ld32(m + reports + (k & 0x7FF) * 16 + 8); }
LIB(cellGcmGetNotifyDataAddress) { u32 a = io_address(0x0F100000); return a ? a + A(0) * 0x40 : 0; }
// For a game that writes its pictures into two buffers in turn, and each ends with a jump into the other (GameFunctions::reader_leaves knows the place). It has just released picture N and now starts N+1 in the buffer of N-1. After a long picture the reader sleeps at the
// end of N-1, where that jump is. The console's reader is gone within a microsecond; ours takes up to a millisecond to wake, the game had written over the jump by then, and the reader ran on into half of picture N+1:
// the flip of N was never carried out (the game waited for ever), or the reader met something that is no command. So the game waits here until the reader has left.
// "Far from that place" alone can also mean "not there yet": a game that counts its pictures by a label behind the flip can believe picture N before the reader has read the jump behind it. So the reader says when it goes through the place.
static void reader_leaves() {
    static u32 end; const u32 last = end; end = rd(control); if (last == end) return;                       // nothing new was released, so the reader has nothing to read
    auto left = [&] { return pass_by == ~0u && last - rd(control + 4) > 0x100; };
    u32 round = 0; if (last) for (const u64 since = micros(); !left(); round++) { if (micros() - since > 10000000) { log("the reader of the graphics commands does not leave %X (it is at %X): the game goes on", last, rd(control + 4)); break; } wait_a_little(round, control + 4, left); }
    pass_by = end;                                                    // it cannot be through already: this is the end of what is released, until the game goes on
}
LIB(cellGcmGetReportDataAddressLocation) { u32 k = A(0); if (A(1) == 1) { if (k >= 0x100000) return 0; return io_address(0x0E000000 + k * 16); } return k < 0x800 ? reports + k * 16 : 0; }      // (number, 0 = the chip's memory, 1 = main memory at E000000)
LIB(cellGcmAddressToOffset) { u32 o; if (u64 r = to_offset(A(0), o)) return r; if (game.reader_leaves && game.reader_leaves(c)) reader_leaves(); st32(m + A(1), o); return OK; }
LIB(cellGcmIoOffsetToAddress) { u32 a = io_address(A(0)); if (!a) return GCM_FAILURE; st32(m + A(1), a); return OK; }
LIB(cellGcmMapEaIoAddress) { return map_io(A(0), A(1), A(2)); }
LIB(cellGcmMapEaIoAddressWithFlags) { return map_io(A(0), A(1), A(2)); }
LIB(cellGcmUnmapEaIoAddress) { u32 p = A(0) >> 20; AcquireSRWLockExclusive(&map_lock); u16 i = io_of_ea[p]; if (i != 0xFFFF) { io_of_ea[p] = 0xFFFF; if (i < 0x200) ea_of_io[i] = 0xFFFF; } ReleaseSRWLockExclusive(&map_lock); gpu::mirror_moved(); return i == 0xFFFF ? GCM_FAILURE : OK; }   // one megabyte: the game takes a mapping back piece by piece
LIB(cellGcmUnmapIoAddress) { u32 i = A(0) >> 20; if (i >= 0x200) return GCM_FAILURE; AcquireSRWLockExclusive(&map_lock); u16 p = ea_of_io[i]; if (p != 0xFFFF) { ea_of_io[i] = 0xFFFF; if (p < 0x1000) io_of_ea[p] = 0xFFFF; } const bool more = p != 0xFFFF && i + 1 < 0x200 && ea_of_io[i + 1] == p + 1; ReleaseSRWLockExclusive(&map_lock); gpu::mirror_moved();
    static std::atomic<bool> said{ false }; if (more && !said.exchange(true)) log("cellGcmUnmapIoAddress takes back one megabyte at %X, what follows it stays mapped: the console may take back the whole piece (said once)", i << 20); return p == 0xFFFF ? GCM_FAILURE : OK; }   // the same, named by the chip's side, and one megabyte here too, which is a guess
LIB(cellGcmGetTiledPitchSize) { for (u32 e = 0x100; e <= 0x10000; e *= 2) for (u32 k : { 8, 10, 12, 13, 14 }) { u32 p = e * k / 8; if (p >= 0x200 && p != 0x280 && p != 0x340 && p != 0x380 && p != 0x680 && p <= 0x10000 && A(0) <= p) return p; } return 0; }
LIB(cellGcmGetDefaultCommandWordSize) { return 0x400; }
LIB(cellGcmGetDefaultSegmentWordSize) { return 0x100; }
LIB(cellGcmSetDefaultFifoSize) { log("queue size %X, segment %X", A(0), A(1)); return OK; }
LIB(cellGcmInitDefaultFifoMode) { log("queue mode %d", (s32)A(0)); return OK; }      // how the library refills its own queue: ours always does it the same way
LIB(cellGcmSetDisplayBuffer) { if (A(0) > 7) return GCM_FAILURE; screens[A(0)] = { A(1), A(2), A(3), A(4) }; log("screen %u: offset %X, pitch %u, %ux%u", A(0), A(1), A(2), A(3), A(4)); return OK; }
LIB(cellGcmSetFlipMode) { flip_mode = A(0); if (game.display_set) game.display_set(g); return OK; }        // the last thing the game does when it sets up the display
LIB(cellGcmGetFlipStatus) { while (gpu::window_hooks.held && gpu::window_hooks.held()) { gpu::game_held++; Sleep(2); } return flip_status; }   // held here too: the game asks 250000 times (688398) and then believes that the chip hangs
LIB(cellGcmSetFlipStatus) { flip_status = 0; return OK; }
LIB(cellGcmResetFlipStatus) { flip_status = 1; return OK; }
LIB(cellGcmSetVBlankHandler) { vblank_handler = A(0); return OK; }
LIB(cellGcmSetSecondVHandler) { second_handler = A(0); return OK; }
LIB(cellGcmSetSecondVFrequency) { if (A(0) >= 1 && A(0) <= 3) second_frequency = A(0); else log("frequency %u of the second V is not one", A(0)); return OK; }      // returns nothing on the console, so a wrong number only leaves everything as it was
LIB(cellGcmGetLastSecondVTime) { return last_second; }                // microseconds, the clock of cellGcmGetLastFlipTime
LIB(cellGcmSetFlipHandler) { flip_handler = A(0); return OK; }
LIB(cellGcmGetLastFlipTime) { return last_flip; }                     // microseconds, the system's clock
LIB(cellGcmSetGraphicsHandler) { if (A(0)) log("a function for errors of the graphics chip at %X: never called, ours has none", A(0)); return OK; }
LIB(cellGcmSetDebugOutputLevel) { return OK; }
LIB(cellGcmGetReport) { return ld32(m + reports + (A(1) & 0x7FF) * 16 + 8); }      // (kind, number): the answer as the chip wrote it; the kind only says what was asked
LIB(cellGcmGetTimeStamp) { return ld64(m + reports + (A(0) & 0x7FF) * 16); }      // (number): the first half of the same answer, when it was written
LIB(cellGcmMapMainMemory) {  // (address, bytes, offset*): the first free piece of the table that is long enough
    u32 ea = A(0), n = A(1) >> 20; if (ea & 0xFFFFF || A(1) & 0xFFFFF || !n) return GCM_FAILURE;
    for (u32 p = 0, run = 0; p < 0xE0; p++) { run = ea_of_io[p] == 0xFFFF ? run + 1 : 0; if (run == n) { u32 io = (p + 1 - n) << 20; if (u64 r = map_io(ea, io, A(1))) return r; st32(m + A(2), io); return OK; } } return GCM_FAILURE;
}
LIB(cellGcmSetUserHandler) { user_handler = A(0); return OK; }
LIB(cellGcmSetQueueHandler) { queue_handler = A(0); return OK; }      // called when the chip has taken a picture into its row (cellGcmSetQueueCommand), with the number of the screen output, 1
// Tiles of graphics memory only change how fast the console's chip is; in main memory the processors see their order (tiles.h). (number, place 0 or 1, offset, bytes, bytes of a line, kind of packing, first tag, bank)
LIB(cellGcmSetTileInfo) { log("tile %u: %s memory at %X, %X bytes, %u bytes a line, bank %u", A(0), A(1) ? "main" : "graphics", A(2), A(3), A(4), A(7)); tiles.set(A(0), A(1) == 1, A(2), A(3), A(4), A(7) & 3); return OK; }
LIB(cellGcmBindTile) { tiles.bind(A(0), true); return OK; }
LIB(cellGcmUnbindTile) { tiles.bind(A(0), false); return OK; }
LIB(cellGcmBindZcull) { return OK; }
LIB(cellGcmUnbindZcull) { return OK; }
// (number, place 0 or 1, offset, bytes, bytes of a line, kind of packing, first tag, bank): the two above in one. That there are 15 tiles, that offset and size are multiples of 64 KB, and the error numbers are from memory and not checked
LIB(cellGcmSetInvalidateTile) { tiles.bind(A(0), false); return OK; }
LIB(cellGcmSetTile) {
    if (A(0) > 14 || A(6) > 0x7FF || A(7) > 3) return 0xFFFFFFFF80210003ull; if (A(1) > 1) return 0xFFFFFFFF80210002ull; if ((A(2) | A(3)) & 0xFFFF) return 0xFFFFFFFF80210004ull;      // invalid value, enum, alignment
    log("tile %u: %s memory at %X, %X bytes, %u bytes a line", A(0), A(1) ? "main" : "graphics", A(2), A(3), A(4)); tiles.set(A(0), A(1) == 1, A(2), A(3), A(4), A(7)); tiles.bind(A(0), true); return OK;
}
LIB(cellGcmSetZcull) { return OK; }
LIB(_cellGcmSetFlipCommand) { if (game.flip) game.flip(m); rate_turn(); flips_asked++; rate_asked(flips_asked); u32 id = A(1), at = room(c, A(0), 2); st32(m + at, 1 << 18 | 0xE920); st32(m + at + 4, id); return OK; }
// The older calls, with the queue as the first argument. SetFlip: that it writes the same command as the one above is from memory. SetWaitFlip: the chip waits at label 1 until it is 0; that this is the library's own label for flips is
// known from games that write the wait themselves, the exact words that the console's library writes here are from memory and not checked. Our flip is done when the reader is behind it, so nothing ever has to wait there
LIB(cellGcmSetFlip) { if (A(1) > 7) return GCM_FAILURE; return lib__cellGcmSetFlipCommand(c, m); }
// A flip in two halves: the first stands in the queue and answers with a number, the second is made by the game itself, from its function for the screen's beat, once it has seen a mark behind the first. Only the reader may touch the
// card, so the picture goes to the window with the first half, up to a beat early (a game may put the same screen on again at the next beat, when no new picture is ready: that is no mistake); the second one tells the game that it is shown. The number is the screen's, as in RPCS3; that 0xE940 is the console's own command is from memory
static std::atomic<u32> prepared_screens{ 0 };
LIB(cellGcmSetPrepareFlip) { const u32 id = A(1); if (id > 7) return GCM_FAILURE; if (game.flip) game.flip(m); rate_turn(); flips_asked++; rate_asked(flips_asked); u32 at = room(c, A(0), 2); st32(m + at, 1 << 18 | 0xE940); st32(m + at + 4, id); prepared_screens |= 1u << id; return id; }
LIB(cellGcmSetFlipImmediate) {
    const u32 id = A(0) & 0xFF; if (id > 7) return GCM_FAILURE; if (!(prepared_screens & 1u << id)) stop("screen %u is flipped at once, but no flip to it was prepared: this is not done yet", id);
    memset(g + labels + 0x10, 0, 16); flip_status = 0; last_flip = micros(); if (const u32 told = flip_handler) interrupt(told, 1); return OK;
}
LIB(cellGcmSetWaitFlip) { u32 at = room(c, A(0), 6); const u32 w[6] = { 1 << 18 | 0x60, 0x66606660, 1 << 18 | 0x64, 0x10, 1 << 18 | 0x68, 0 }; for (u32 i = 0; i < 6; i++) st32(m + at + i * 4, w[i]); return OK; }
LIB(_cellGcmSetFlipCommandWithWaitLabel) { if (game.flip) game.flip(m); rate_turn(); flips_asked++; rate_asked(flips_asked);
    u32 id = A(1), label = A(2), value = A(3), at = room(c, A(0), 8); u32 w[8] = { 1 << 18 | 0x60, 0x66606660, 1 << 18 | 0x64, label * 16, 1 << 18 | 0x68, value, 1 << 18 | 0xE920, id }; for (u32 i = 0; i < 8; i++) st32(m + at + i * 4, w[i]); return OK;
}
}
