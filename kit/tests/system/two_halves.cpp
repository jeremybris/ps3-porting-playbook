// Calls that later games make: a flip in two halves, saved games of a named user without a question, and an account that is not signed in
#include "test.h"
#include "game.h"
#include "rate.h"
static u32 flips_told; static u64 on_flip(Ppu& c, u8*) { flips_told += (u32)c.r[3]; return 0; } static u32 seen_mark; static u64 on_mark(Ppu& c, u8*) { seen_mark = (u32)c.r[3]; return 0; }
static u64 no_room(Ppu&, u8*) { return 1; }
template <class F> static bool soon(u64 us, F there) { const u64 t = micros(); while (!there() && micros() - t < us) Sleep(1); return there(); }
static void half_flips(Ppu& c) {
    const u32 p = mem(16), h = mem(4), ring = user_memory.take(0x100000, 0x100000), io = user_memory.take(0x100000, 0x100000), AT = 0x0E800000; CHECK(!L(_cellGcmInitBody, p, 0x10000, 0x100000, ring)); CHECK(!L(cellGcmMapEaIoAddress, io, AT, 0x100000)); const u32 control = (u32)L(cellGcmGetControlRegister), label = (u32)L(cellGcmGetLabelAddress, 1);
    const u32 x = mem(16); st32(g + x, io); st32(g + x + 4, io + 0x1000); st32(g + x + 8, io); st32(g + x + 12, native_descriptor(no_room)); L(cellGcmSetFlipMode, 1); L(cellGcmSetFlipHandler, native_descriptor(on_flip)); L(cellGcmSetUserHandler, native_descriptor(on_mark)); flips_told = seen_mark = 0; soon(2000000, [&] { return rd(control + 4) == rd(control); });
    CHECK(L(cellGcmSetPrepareFlip, x, 8) == 0xFFFFFFFF802100FFull); CHECK(rd(x + 8) == io); CHECK(L(cellGcmSetPrepareFlip, x, 2) == 2); CHECK(rd(x + 8) == io + 8 && rd(io) == 0x4E940 && rd(io + 4) == 2);
    st32(g + io + 8, 0x4EB00); st32(g + io + 12, 0x1234); st32(g + io + 16, 0x40050); st32(g + io + 20, 660001); CHECK(!L(cellGcmIoOffsetToAddress, rd(control), h)); L(cellGcmResetFlipStatus); st32(g + label, 0x55); const u32 shown = flips_shown; st32(g + rd(h), 0x20000000 | AT); _ReadWriteBarrier(); st32(g + control, AT + 24);
    CHECK(soon(2000000, [&] { return rd(control + 8) == 660001; })); CHECK(soon(1000000, [] { return seen_mark == 0x1234; })); Sleep(50); CHECK(L(cellGcmGetFlipStatus) == 1); CHECK(!flips_told); CHECK(rd(label) == 0x55); CHECK(flips_shown == shown + 1);      // the first half: the picture is in the window, but the game is not told yet
    const u64 before = L(cellGcmGetLastFlipTime); CHECK(L(cellGcmSetFlipImmediate, 9) == 0xFFFFFFFF802100FFull); CHECK(!L(cellGcmSetFlipImmediate, 2)); CHECK(!L(cellGcmGetFlipStatus)); CHECK(!rd(label)); CHECK(L(cellGcmGetLastFlipTime) > before); CHECK(soon(1000000, [] { return flips_told == 1; }));
    CHECK(!L(cellGcmSetFlipImmediate, 2)); CHECK(soon(1000000, [] { return flips_told == 2; }));      // the same screen once more, without a new first half
    L(cellGcmSetFlipHandler, 0); L(cellGcmSetUserHandler, 0); L(cellGcmSetFlipMode, 2);
}
static u32 stat_user, file_asked; static u64 on_file(Ppu&, u8*) { file_asked++; return 0; } static u64 on_stat(Ppu& c, u8* m) { stat_user = (u32)ld32(m + (u32)c.r[3] + 16); st32(m + (u32)c.r[3], (u32)-4); return 0; }      // "no such saved game"
static void of_a_user(Ppu& c) {  // the game's own value is the ninth and comes from the stack; the function for the saved game's state is asked and gets it
    const u32 b = mem(64), space = mem(0x1000); memset(g + b, 0, 64); st32(g + b + 4, 4); st32(g + b, 4); st32(g + b + 32, 0x1000); st32(g + b + 36, space); const u32 at = (u32)c.r[1]; c.r[1] = at - 0x100; const u32 f = native_descriptor(on_stat), file = native_descriptor(on_file), name = str("NOBODY-HAS-THIS");
    st64(g + at - 0x100 + 0x70, 0x4455); stat_user = 0; L(cellSaveDataUserAutoLoad, 0, 1, name, 0, b, f, file, 0); CHECK(stat_user == 0x4455); st64(g + at - 0x100 + 0x70, 0x6677); L(cellSaveDataUserAutoSave, 0, 1, name, 0, b, f, file, 0); CHECK(stat_user == 0x6677); CHECK(!file_asked); c.r[1] = at;
}
static void account(Ppu& c) {
    const u32 a = mem(64); memset(g + a, 0xEE, 64); CHECK(L(sceNpManagerGetAccountAge, a) == 0xFFFFFFFF8002AA01ull); auto was = game.network_started; game.network_started = nullptr; const bool on = !L(sceNpInit, 0x20000, mem(0x20000)); game.network_started = was; const u64 offline = 0xFFFFFFFF8002AA0Cull, wrong = 0xFFFFFFFF8002AA03ull;
    CHECK(L(sceNpManagerGetContentRatingFlag, a, a + 4) == offline); CHECK(L(sceNpManagerGetChatRestrictionFlag, a) == offline); CHECK(L(sceNpManagerGetAccountAge, a) == offline); CHECK(L(sceNpManagerGetContentRatingFlag, a, 0) == wrong); CHECK(L(sceNpManagerGetContentRatingFlag, 0, a) == wrong); CHECK(L(sceNpManagerGetChatRestrictionFlag, 0) == wrong); CHECK(L(sceNpManagerGetAccountAge, 0) == wrong); for (u32 i = 0; i < 64; i++) CHECK(g[a + i] == 0xEE); if (on) CHECK(!L(sceNpTerm));
}
static Test t1("halfflips", half_flips), t2("saveofuser", of_a_user), t3("accountflags", account);
