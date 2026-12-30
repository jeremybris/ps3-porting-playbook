// "The flip is done" may only be said when the place of the reader already stands behind the jump to the next picture. A game with two buffers looks at that place next; with the old one it writes over the jump
// or releases so much that the end of the queue is the very place where the reader stands, and the reader sleeps for ever. The time between the two is a millionth of a second, unless Windows takes the thread off its processor there
#include "test.h"
#include "game.h"
static u64 nothing(Ppu&, u8*) { return 0; }
static void flip_place(Ppu& c) {
    { u32 p = mem(16), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); }      // does nothing when another test has started the library before
    const u32 control = (u32)L(cellGcmGetControlRegister), h = mem(16), AT = 0x0E000000 - 0x500000, io = user_memory.take(0x100000, 0x100000), PICTURES = 400, SIZE = 0x200; CHECK(!L(cellGcmMapEaIoAddress, io, AT, 0x100000));
    for (u32 i = 0; i < PICTURES; i++) {                              // picture i: a flip, in every second one another command behind it, then the jump to the next
        u32 at = io + i * SIZE; auto word = [&](u32 v) { st32(g + at, v); at += 4; }; word(1 << 18 | 0xE920); word(0); if (i & 1) { word(1 << 18 | 0x50); word(570000 + i); } word(0x20000000 | (AT + (i + 1) * SIZE));
    }
    { u64 t = micros(); while (rd(control + 4) != rd(control) && micros() - t < 2000000) Sleep(1); } CHECK(!L(cellGcmIoOffsetToAddress, rd(control), h)); st32(g + rd(h), 0x20000000 | AT);
    L(cellGcmSetFlipMode, 1); L(cellGcmSetFlipHandler, native_descriptor(nothing)); u32 early[2] = {}, late = 0; _ReadWriteBarrier(); st32(g + control, AT); { u64 t = micros(); while (rd(control + 4) != AT && micros() - t < 2000000) Sleep(1); } CHECK(rd(control + 4) == AT);
    for (u32 i = 0; i < PICTURES; i++) {
        const u32 next = AT + (i + 1) * SIZE; L(cellGcmResetFlipStatus); _ReadWriteBarrier(); st32(g + control, next); const u64 t = micros(); while (L(cellGcmGetFlipStatus) && micros() - t < 1000000); const u32 place = rd(control + 4);
        if (L(cellGcmGetFlipStatus)) late++; else if (place != next) early[i & 1]++; while (rd(control + 4) != next && micros() - t < 1000000) Sleep(0);
    }
    printf("  %u flips, told before the place: %u with the jump right behind, %u with a command between; %u never told\n", PICTURES, early[0], early[1], late); CHECK(!early[0] && !early[1] && !late); L(cellGcmSetFlipHandler, 0); L(cellGcmSetFlipMode, 2);
}
// Two buffers in turn, each ends with a jump into the other, and the game asks with GameFunctions::reader_leaves before it releases the next one. The reader is held in the tail of one, far from the place it must leave: "far away" is not "gone through"
static void reader_through(Ppu& c) {
    { u32 p = mem(16), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); }
    const u32 control = (u32)L(cellGcmGetControlRegister), h = mem(16), io = user_memory.take(0x100000, 0x100000), AT = 0x0E000000 - 0x700000, X = 0x1000, Y = 0x3000, TAIL = X + 0x800; CHECK(!L(cellGcmMapEaIoAddress, io, AT, 0x100000));
    { u64 t = micros(); while (rd(control + 4) != rd(control) && micros() - t < 2000000) Sleep(1); } CHECK(!L(cellGcmIoOffsetToAddress, rd(control), h)); const u32 stands = rd(h);
    auto fill = [&](u32 from, u32 to) { for (u32 a = from; a < to; a += 8) st32(g + io + a, 1 << 18 | 0x50), st32(g + io + a + 4, 580000); };      // commands without any effect on the picture
    fill(X, TAIL); st32(g + io + TAIL, 0x20000000 | (AT + TAIL)); fill(TAIL + 8, TAIL + 0x18); st32(g + io + TAIL + 4, 0x20000000 | (AT + TAIL + 8)); st32(g + io + TAIL + 0x18, 0x20000000 | (AT + Y)); fill(Y, Y + 0x800); st32(g + io + Y + 0x800, 0x20000000 | (AT + X));
    auto put = [&](u32 to) { _ReadWriteBarrier(); st32(g + control, AT + to); }; auto until = [&](u32 to) { u64 t = micros(); while (rd(control + 4) != AT + to && micros() - t < 2000000) Sleep(1); CHECK(rd(control + 4) == AT + to); }; auto asks = [&](Ppu& w) { static Native* f = find_library("cellGcmAddressToOffset"); return run(w, f, { io, mem(4) }); };
    game.reader_leaves = nullptr; st32(g + stands, 0x20000000 | (AT + X)); put(X); until(X); game.reader_leaves = [](const Ppu&) { return true; }; CHECK(!asks(c));      // from here on it is known where the queue ends
    put(Y); until(TAIL); CHECK(!asks(c)); put(X);                      // the first picture is held by a gate in its tail; the second one is released
    std::atomic<bool> through{ false }; Thread* w = thread_create("writer", 0, 0, 1000, 0x4000, true, [&](Thread& t) { asks(t.cpu); through = true; }); if (!w) stop("no thread"); const u32 id = w->id; thread_start(w); Sleep(200);
    CHECK(!through); st32(g + io + TAIL, 0); const u64 t = micros(); CHECK(!S(44, id, 0)); CHECK(through); const u64 took = micros() - t; CHECK(took < 1000000); until(X); game.reader_leaves = nullptr; printf("  held back until the reader was through, then %llu us\n", took);
}
static Test t1("flipplace", flip_place), t2("readerthrough", reader_through);
