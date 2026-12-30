// flips_behind (game.h): what stands behind a flip is done before the flip is, and cellGcmSetWaitFlip waits until it is
#include "test.h"
#include "game.h"
#include "rate.h"
static void flips_behind_test(Ppu& c) {
    { u32 p = mem(16), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); }
    const u32 control = (u32)L(cellGcmGetControlRegister), h = mem(16), AT = 0x06000000, io = user_memory.take(0x100000, 0x100000); CHECK(!L(cellGcmMapEaIoAddress, io, AT, 0x100000)); u32 at = io;      // commands of its own: another test may have left the reader anywhere
    auto emit = [&](std::initializer_list<u32> w) { for (u32 v : w) { st32(g + at, v); at += 4; } }; auto put = [&](u32 to) { _ReadWriteBarrier(); st32(g + control, to); };
    auto reached = [&](u32 n) { for (const u64 t = micros(); rd(control + 8) != n && micros() - t < 2000000;) SwitchToThread(); return rd(control + 8) == n; };
    { u64 t = micros(); while (rd(control + 4) != rd(control) && micros() - t < 2000000) Sleep(1); } CHECK(!L(cellGcmIoOffsetToAddress, rd(control), h)); st32(g + rd(h), 0x20000000 | AT);
    const u32 mode = 2; rate_set(own_rate); L(cellGcmSetFlipMode, mode); flips_behind = true; constexpr u32 PICTURES = 20; u32 early = 0, undone = 0; u64 since = 0;
    for (u32 i = 0; i < PICTURES; i++) {
        L(cellGcmResetFlipStatus); emit({ 1 << 18 | 0xE920, 0, 1 << 18 | 0x50, 570000 + 2 * i, 1 << 18 | 0x60, 0x66606660, 1 << 18 | 0x64, 0x10, 1 << 18 | 0x68, 0, 1 << 18 | 0x50, 570001 + 2 * i }); if (i == 1) since = micros(); put(at - io + AT);
        CHECK(reached(570000 + 2 * i)); early += L(cellGcmGetFlipStatus) != 0; CHECK(reached(570001 + 2 * i)); undone += L(cellGcmGetFlipStatus) != 0;
    }
    const u64 t = micros() - since; flips_behind = false; printf("  behind the flip before it was done %u of %u times, behind the wait %u; %u pictures took %llu ms (317)\n", early, PICTURES, undone, PICTURES - 1, t / 1000);
    CHECK(early >= PICTURES * 3 / 4); CHECK(!undone); CHECK(t > 280000 && t < 420000);      // a flip a signal, not more
    emit({ 1 << 18 | 0xE920, 0, 1 << 18 | 0xE920, 1, 1 << 18 | 0x50, 570100 }); flips_behind = true; since = micros(); put(at - io + AT); CHECK(reached(570100)); const u64 two = micros() - since; Sleep(40); flips_behind = false; CHECK(two < 40000); CHECK(!rd((u32)L(cellGcmGetLabelAddress, 1)));      // two at once: the second waits for the first
}
static Test t1("flipsbehind", flips_behind_test);
