// Small calls that a game of 2008 makes: a time out of seconds since 1970 and back, how many displays there are, a tile given back
#include "test.h"
static void seconds_to_time(Ppu& c) {
    const u32 p = mem(16), t = mem(8); const u64 every[] = { 0, 951868799, 1220186096, 2208988800ull, 253402300799ull };
    for (u64 s : every) { memset(g + p, 0xEE, 16); CHECK(!L(cellRtcSetTime_t, p, s)); CHECK(!L(cellRtcGetTime_t, p, t) && ld64(g + t) == s); CHECK(!rd(p + 12)); }
    CHECK(!L(cellRtcSetTime_t, p, 1220186096)); CHECK(ld16(g + p) == 2008 && ld16(g + p + 2) == 8 && ld16(g + p + 4) == 31 && ld16(g + p + 6) == 12 && ld16(g + p + 8) == 34 && ld16(g + p + 10) == 56);
    CHECK(L(cellRtcSetTime_t, 0, 5) == 0xFFFFFFFF80010602ull); CHECK(L(cellRtcSetTime_t, p, ~0ull) == 0xFFFFFFFF80010603ull);
}
static void displays(Ppu& c) { CHECK(L(cellVideoOutGetNumberOfDevice, 0) == 1); CHECK(!L(cellVideoOutGetNumberOfDevice, 1)); CHECK((s64)L(cellVideoOutGetNumberOfDevice, 2) < 0); CHECK(!L(cellGcmSetInvalidateTile, 3)); }
static Test t1("secondstotime", seconds_to_time), t2("displays", displays);
