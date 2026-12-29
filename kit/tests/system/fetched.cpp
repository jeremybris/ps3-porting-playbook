// A game's own label "this picture is done" stands before the flip. As soon as it can be seen, the game writes the next commands over the flip and the jump behind it. The chip has fetched them by then. Here two copies of a megabyte lie between the label and the rest, so that whoever writes over them is always the faster one
#include "test.h"
static std::atomic<u32> told, wrong; static u64 told_it(Ppu& c, u8*) { if ((u32)c.r[3] != 0x1234 + told) wrong++; told++; return 0; }
static void fetched(Ppu& c) {
    u32 p = mem(16), h = mem(4), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); const u32 control = (u32)L(cellGcmGetControlRegister), io = user_memory.take(0x400000, 0x100000), AT = 0x14000000, label = (u32)L(cellGcmGetLabelAddress, 210); CHECK(!L(cellGcmMapEaIoAddress, io, AT, 0x400000));
    { u64 t = micros(); while (rd(control + 4) != rd(control) && micros() - t < 2000000) Sleep(1); } CHECK(!L(cellGcmIoOffsetToAddress, rd(control), h)); L(cellGcmSetUserHandler, native_descriptor(told_it)); told = wrong = 0; st32(g + label, 0);
    u32 at = io + 0x1000; auto word = [&](u32 v) { st32(g + at, v); at += 4; }; auto offset = [&](u32 ea) { return ea - io + AT; };
    for (u32 round = 0; round < 4; round++) {
        const u32 begin = io + 0x1000 + round * 0x2000, next = begin + 0x1000, target = begin + 0x1800; if (!round) st32(g + rd(h), 0x20000000 | offset(begin)); at = begin; const u32 number = round + 1;
        word(1 << 18 | 0x1D6C); word(210 * 16); word(1 << 18 | (round & 1 ? 0x1D74 : 0x1D70)); word(round & 1 ? number : number << 16); const u32 from = at;
        for (u32 k = 0; k < 2; k++) { word(2 << 18 | 0x2184); word(0xFEED0001); word(0xFEED0001); word(8 << 18 | 0x230C); for (u32 v : { AT + 0x100000, AT + 0x200000, 0u, 0u, 0x100000u, 1u, 0x101u, 0u }) word(v); }
        word(1 << 18 | 0xEB00); word(0x1234 + round); word(0x20000000 | offset(target)); const u32 behind = at; at = next; word(1 << 18 | 0xEB00); word(0xBAD); word(0x20000000 | offset(target)); at = target; word(0); if (round < 3) word(0x20000000 | offset(begin + 0x2000)); const u32 end = round < 3 ? begin + 0x2000 : at;
        _ReadWriteBarrier(); st32(g + control, offset(end)); u64 t = micros(); while (rd(label) != number && micros() - t < 2000000) _mm_pause(); CHECK(rd(label) == number); for (u32 x = from; x < behind; x += 4) st32(g + x, 0); st32(g + behind - 12, 1 << 18 | 0xEB00); st32(g + behind - 8, 0xBAD); st32(g + behind - 4, 0x20000000 | offset(next));      // other commands, all of them good ones
        t = micros(); while (told != round + 1 && micros() - t < 2000000) Sleep(1); CHECK(told == round + 1); CHECK(!wrong);
        t = micros(); while (rd(control + 4) != offset(end) && micros() - t < 2000000) Sleep(1); CHECK(rd(control + 4) == offset(end));
    }
    printf("  4 rounds, %u wrong\n", (u32)wrong); L(cellGcmSetUserHandler, 0);
}
namespace tmx::rt { extern std::atomic<bool> count_anew; }
static void fetched_on(Ppu& c) { const bool before = count_anew.exchange(false); fetched(c); CHECK(count_anew); count_anew = before; }      // without the shelf and the mirror, where the count of what lies ahead goes on behind a label
static Test t1("fetched", fetched), t2("fetchedon", fetched_on);
