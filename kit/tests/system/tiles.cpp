// Tiled areas of main memory: what the chip writes there stands in the console's order, what it reads there comes back in rows, and the same memory at another place of the chip stays plain. The order is computed here once more, in its long form
#include "test.h"
static std::atomic<u32> told; static u64 told_it(Ppu& c, u8*) { told++; return 0; }
static u32 stands(u32 from, u32 pitch, u32 bank, u32 x, u32 y) {     // offset of the byte x, y
    static const u32 order[16] = { 0, 1, 2, 3, 2, 3, 0, 1, 1, 2, 3, 0, 3, 0, 1, 2 }; const u32 across = pitch / 256, ty = y / 64, number = ty * across + x / 256 + (from >> 14), line = y % 64, in = x % 256;
    u32 k = across % 4 == 0 ? order[(number & 3) * 4 + (ty & 3)] : across % 2 == 0 ? order[((number + (ty & 1) * 2) & 3) * 4 + (ty & 3)] : number & 3; k = (k + bank) & 3;
    const u32 column = (line >> 3 & 7) << 7 | (in >> 5 & 7) << 4 | (line & 3) << 2, half = (line >> 2 ^ in >> 6) & 1; u32 a = (number >> 2) << 16 | k << 14 | (column >> 4) << 8 | half << 7 | (column >> 2 & 3) << 5 | (in & 31);
    if ((a >> 12 ^ a >> 14 ^ k ^ number) & 1) a ^= 0x200; if (a & 0x800) a ^= 0x400; return a;
}
static void tiles(Ppu& c) {
    u32 p = mem(16), h = mem(4), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); const u32 control = (u32)L(cellGcmGetControlRegister), io = user_memory.take(0x600000, 0x100000), AT = 0x12000000; CHECK(!L(cellGcmMapEaIoAddress, io, AT, 0x600000));
    { u64 t = micros(); while (rd(control + 4) != rd(control) && micros() - t < 2000000) Sleep(1); } CHECK(!L(cellGcmIoOffsetToAddress, rd(control), h)); L(cellGcmSetUserHandler, native_descriptor(told_it)); told = 0; st32(g + rd(h), 0x20000000 | AT);
    u32 at = io, events = 0; auto word = [&](u32 v) { st32(g + at, v); at += 4; };
    auto copy = [&](u32 a, u32 b, u32 pitch, u32 row, u32 rows) {
        word(2 << 18 | 0x2184); word(0xFEED0001); word(0xFEED0001); word(8 << 18 | 0x230C); for (u32 v : { a, b, pitch, pitch, row, rows, 0x101u, 0u }) word(v); word(1 << 18 | 0xEB00); word(1); events++;
        _ReadWriteBarrier(); st32(g + control, at - io + AT); u64 t = micros(); while (told != events && micros() - t < 5000000) Sleep(1); CHECK(told == events); };
    const u32 kPlain = 0x100000, kTiled = 0x240000, kBack = 0x3A0000;
    struct { u32 pitch, rows, bank, skip; } areas[] = { { 5120, 256, 0, 0 }, { 5120, 256, 3, 0x10000 }, { 512, 256, 2, 0x20000 }, { 768, 256, 1, 0 } }; u32 number = 3;
    for (auto& a : areas) {
        const u32 size = a.pitch * a.rows, from = AT + kTiled + a.skip; CHECK(!L(cellGcmSetTileInfo, number, 1, from, size, a.pitch, 0, 0, a.bank)); CHECK(!L(cellGcmBindTile, number));
        for (u32 i = 0; i < size; i++) g[io + kPlain + i] = (u8)(i * 7 + (i >> 8) * 13 + (i >> 16) * 31 + 1); memset(g + io + kBack, 0xEE, size); memset(g + io + kTiled, 0xDD, 0x140000);
        copy(AT + kPlain, from, a.pitch, a.pitch, a.rows); u32 wrong = 0, plain = 0; for (u32 y = 0; y < a.rows; y++) for (u32 x = 0; x < a.pitch; x++) { const u8 v = g[io + kPlain + y * a.pitch + x]; wrong += g[io + stands(from, a.pitch, a.bank, x, y) - AT] != v; plain += g[io + kTiled + a.skip + y * a.pitch + x] == v; }
        CHECK(!wrong); CHECK(plain < size / 2); copy(from + 5 * a.pitch + 40, AT + kBack, a.pitch, 200, a.rows - 9); u32 back = 0; for (u32 y = 0; y < a.rows; y++) for (u32 x = 0; x < a.pitch; x++) back += g[io + kBack + y * a.pitch + x] != (y < a.rows - 9 && x < 200 ? g[io + kPlain + (y + 5) * a.pitch + x + 40] : 0xEE);
        CHECK(!back); printf("  %u bytes a line, bank %u: %u wrong there, %u wrong back\n", a.pitch, a.bank, wrong, back);
        CHECK(!L(cellGcmUnbindTile, number)); copy(AT + kPlain, from, a.pitch, a.pitch, 4); CHECK(!memcmp(g + io + kPlain, g + io + kTiled + a.skip, a.pitch * 4)); number++;       // not bound any more: rows
    }
    // the same area over two pieces of memory that do not follow each other: the chip's second megabyte is the game's first
    { const u32 two = user_memory.take(0x200000, 0x100000), PLACE = 0x12800000, size = 5120 * 256; CHECK(!L(cellGcmMapEaIoAddress, two + 0x100000, PLACE, 0x100000)); CHECK(!L(cellGcmMapEaIoAddress, two, PLACE + 0x100000, 0x100000)); CHECK(!L(cellGcmSetTileInfo, number, 1, PLACE, size, 5120, 0, 0, 1)); CHECK(!L(cellGcmBindTile, number));
      memset(g + io + kBack, 0xEE, size); copy(AT + kPlain, PLACE, 5120, 5120, 256); copy(PLACE, AT + kBack, 5120, 5120, 256); u32 wrong = 0; for (u32 y = 0; y < 256; y++) for (u32 x = 0; x < 5120; x++) { const u32 a = stands(PLACE, 5120, 1, x, y) - PLACE; const u8 v = g[io + kPlain + y * 5120 + x]; wrong += g[two + (a ^ 0x100000)] != v || g[io + kBack + y * 5120 + x] != v; } CHECK(!wrong); printf("  in two pieces: %u wrong\n", wrong); CHECK(!L(cellGcmUnbindTile, number)); }
    L(cellGcmSetUserHandler, 0);
}
static Test t1("tiles", tiles);
