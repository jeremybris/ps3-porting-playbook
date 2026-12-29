// The display's signal: first the waiting picture is shown, then the game's function is called. Sony's OpenGL holds 30 a second that way: the chip waits until label 6F is 0, writes 2 and flips; the function
// makes a 1 of the 2 when the flip is done, and a 0 of the 1 at the signal behind it. Called too early it finds the flip undone, and each picture takes three signals
#include "test.h"
#include "game.h"
#include "rate.h"
static u32 label; static u64 at_signal(Ppu& c, u8*) { const u32 x = rd(label); if (x == 1) st32(g + label, 0); else if (x == 2 && !L(cellGcmGetFlipStatus)) { L(cellGcmResetFlipStatus); st32(g + label, 1); } return 0; }
static void signal_order(Ppu& c) {
    { u32 p = mem(16), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); }      // does nothing when another test has started the library before
    const u32 control = (u32)L(cellGcmGetControlRegister), h = mem(16), AT = 0x08000000, io = user_memory.take(0x100000, 0x100000); CHECK(!L(cellGcmMapEaIoAddress, io, AT, 0x100000)); u32 at = io;      // commands of its own: another test may have left the reader anywhere
    auto emit = [&](std::initializer_list<u32> w) { for (u32 v : w) { st32(g + at, v); at += 4; } }; auto go_on = [&] { { u64 t = micros(); while (rd(control + 4) != rd(control) && micros() - t < 2000000) Sleep(1); } CHECK(!L(cellGcmIoOffsetToAddress, rd(control), h)); st32(g + rd(h), 0x20000000 | AT); _ReadWriteBarrier(); st32(g + control, at - io + AT); };
    label = (u32)L(cellGcmGetLabelAddress, 0x6F); st32(g + label, 0); rate_set(own_rate);
    L(cellGcmSetFlipMode, 2); L(cellGcmResetFlipStatus); L(cellGcmSetVBlankHandler, native_descriptor(at_signal)); constexpr u32 PICTURES = 30;
    for (u32 i = 0; i < PICTURES; i++) emit({ 1 << 18 | 0x60, 0x66616661, 1 << 18 | 0x64, 0x6F0, 1 << 18 | 0x68, 0, 1 << 18 | 0x6C, 2, 1 << 18 | 0xE920, 0 });
    emit({ 1 << 18 | 0x50, 560001 }); const u64 since = micros(); go_on(); for (int i = 0; i < 4000 && rd(control + 8) != 560001; i++) Sleep(1); CHECK(rd(control + 8) == 560001); const u64 t = micros() - since; L(cellGcmSetVBlankHandler, 0);
    printf("  %u pictures of two signals each took %llu ms (1001; three signals each: 1501)\n", PICTURES, t / 1000); CHECK(t > 900000 && t < 1200000);
}
static Test t1("signalorder", signal_order);
