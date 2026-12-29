// What Sony's OpenGL (PSGL) asks the graphics library when it starts, and the notice it waits for: the chip writes { time, 0 } into the first 16 bytes when it is behind the "notify"
#include "test.h"
static void opengl_calls(Ppu& c) {
    { u32 p = mem(16), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); }      // does nothing when another test has started the library before
    const u32 control = (u32)L(cellGcmGetControlRegister), x = control - 0x1040 + 0x100, notice = (u32)L(_cellGcmFunc13), reports = (u32)L(_cellGcmFunc12);
    CHECK(L(_cellGcmFunc1) != 8 && L(_cellGcmFunc1)); CHECK(L(_cellGcmFunc2)); CHECK(reports == (u32)L(cellGcmGetReportDataAddressLocation, 0, 0)); CHECK(notice && (notice < reports || notice >= reports + 0x8000));
    CHECK((u32)L(_cellGcmFunc3, 0xBEEF2000) == 0x66604200); CHECK((u32)L(_cellGcmFunc3, 0xBEEF2002) == 0xFEED0000); CHECK((u32)L(_cellGcmFunc3, 0xBEEF2005) == 0xFEED0001); CHECK((u32)L(_cellGcmFunc3, 0xBEEF4097) == 0x31337000); CHECK(!L(_cellGcmFunc3, 0xBEEF2003)); CHECK(!L(_cellGcmFunc3, 0));
    auto emit = [&](std::initializer_list<u32> w) { u32 at = rd(x + 8); if (at + (u32)w.size() * 4 > rd(x + 4)) { guest_call(c, rd(x + 12), { x, (u32)w.size() }); at = rd(x + 8); } for (u32 v : w) { st32(g + at, v); at += 4; } st32(g + x + 8, at); u32 h = user_memory.take(16, 16); L(cellGcmAddressToOffset, at, h); st32(g + control, rd(h)); user_memory.give(h); };
    st64(g + notice, 0); st64(g + notice + 8, ~0ull); emit({ 1 << 18 | 0x180, 0x66604200, 1 << 18 | 0x104, 0, 1 << 18 | 0x50, 550001 }); for (int i = 0; i < 1000 && rd(control + 8) != 550001; i++) Sleep(1); CHECK(rd(control + 8) == 550001); CHECK(ld64(g + notice)); CHECK(!ld64(g + notice + 8));
}
static Test t1("openglcalls", opengl_calls);
