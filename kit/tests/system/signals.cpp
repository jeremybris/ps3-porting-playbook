// How far apart the display's signals come: as on the console, faster with a higher rate, or as many a second as the game says while it runs (rate_by_signal, signals_a_second)
#include "test.h"
#include "game.h"
#include "rate.h"
namespace tmx::rt { u32 signal_step(u32 rate, u32 told); bool signal_made_up(u64 late, u32 told); }
static void signals(Ppu&) {
    const bool was = rate_by_signal; const u32 console = own_rate; own_rate = 30; rate_by_signal = false; for (u32 rate : { 30, 60, 144 }) CHECK(signal_step(rate, 0) == 16683 && signal_step(rate, 240) == 16683);      // a game that did not ask for it
    rate_by_signal = true; CHECK(signal_step(30, 0) == 16683); CHECK(signal_step(60, 0) == 16683); CHECK(signal_step(45, 0) == 22222); CHECK(signal_step(120, 0) == 8333); CHECK(signal_step(144, 0) == 6944);
    CHECK(signal_step(60, 240) == 4166); CHECK(signal_step(45, 180) == 5555); CHECK(signal_step(144, 50) == 20000);
    CHECK(signal_made_up(3000, 240) && !signal_made_up(3000, 0) && !signal_made_up(60000, 240)); rate_by_signal = false; CHECK(!signal_made_up(3000, 240)); rate_by_signal = true;      // short signals that are missing follow at once, but not after a long stop
    own_rate = 60; CHECK(signal_step(30, 0) == 33333); CHECK(signal_step(60, 0) == 16683); rate_by_signal = was; own_rate = console;      // whatever the game of this folder has
}
// The display itself, while it runs: the setting counts from the next signal on, and 0 gives the console's 60 back
static std::atomic<u32> seen; static u64 on_signal(Ppu&, u8*) { seen++; return 0; }
static bool comes(double least, double most) { for (u32 i = 0; i < 10; i++) { const u32 from = seen; const u64 t = micros(); Sleep(500); const double a_second = (seen - from) * 1e6 / (double)(micros() - t); if (a_second > least && a_second < most) return true; } return false; }      // several tries: on a busy PC a thread waits for a processor now and then
static void signals_live(Ppu& c) {
    u32 p = mem(16), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); const bool was = rate_by_signal; const u32 told = signals_a_second; rate_by_signal = true; signals_a_second = 0; rate_set(own_rate);      // the start of the program does this
    L(cellGcmSetVBlankHandler, native_descriptor(on_signal)); CHECK(comes(48, 72)); signals_a_second = 240; CHECK(comes(190, 290)); signals_a_second = 0; CHECK(comes(48, 72)); L(cellGcmSetVBlankHandler, 0); rate_by_signal = was; signals_a_second = told;
}
static Test t1("signals", signals), t2("signals_live", signals_live);
