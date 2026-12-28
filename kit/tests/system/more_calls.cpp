// Calls that a game of 2012 makes: saved games of a named user, a message that closes by itself, devices that nobody has plugged in, the segments of an SPU program, an account that is not signed in
#include "test.h"
#include "game.h"
#include "rate.h"
static u32 stat_user; static u64 on_stat(Ppu& c, u8* m) { stat_user = (u32)ld32(m + (u32)c.r[3] + 16); st32(m + (u32)c.r[3], (u32)-4); return 0; }      // "no such saved game"
static u32 closed_with; static u64 on_closed(Ppu& c, u8*) { closed_with = (u32)c.r[3] + 100 * (u32)c.r[4]; return 0; }
static void small_calls(Ppu& c) {
    u32 a = mem(0x400); auto fill = [&] { memset(g + a, 0xEE, 0x400); };
    const u32 gcm = mem(16), ring = user_memory.take(0x100000, 0x100000); CHECK(!L(_cellGcmInitBody, gcm, 0x10000, 0x100000, ring));      // the reports have no memory before
    CHECK(!L(cellGcmInitDefaultFifoMode, 1)); { const u32 r = (u32)L(cellGcmGetLabelAddress, 0) + 0x6000 + 7 * 16; st64(g + r, 0x123456789ull); CHECK(L(cellGcmGetTimeStamp, 7) == 0x123456789ull); }
    // sound, mouse, keyboard, the long list of controllers
    CHECK(L(cellAudioOutGetSoundAvailability2, 0, 0, 4, 2, 0) == 2); CHECK(!L(cellAudioOutGetSoundAvailability2, 0, 0, 4, 8, 0)); CHECK(!L(cellAudioOutGetSoundAvailability2, 0, 1, 4, 2, 0)); CHECK(!L(cellAudioOutGetSoundAvailability2, 1, 0, 4, 2, 0));
    CHECK(L(cellMouseGetInfo, a) == 0xFFFFFFFF80121204ull); CHECK(!L(cellMouseInit, 2)); fill(); CHECK(!L(cellMouseGetInfo, a)); for (u32 i = 0; i < 647; i++) CHECK(!g[a + i]); CHECK(g[a + 647] == 0xEE); CHECK(L(cellMouseGetInfo, 0) == 0xFFFFFFFF80121202ull); CHECK(L(cellMouseGetData, 0, a) == 0xFFFFFFFF80121207ull); CHECK(!L(cellMouseEnd)); CHECK(L(cellMouseGetData, 0, a) == 0xFFFFFFFF80121204ull);
    memset(g + a, 0, 128); CHECK(L(cellKey2CharOpen, 0) == 0xFFFFFFFF80121302ull); CHECK(L(cellKey2CharSetMode, a, 1) == 0xFFFFFFFF80121305ull); CHECK(!L(cellKey2CharOpen, a)); CHECK(!L(cellKey2CharSetMode, a, 1)); CHECK(L(cellKey2CharSetMode, a, 3) == 0xFFFFFFFF80121303ull); CHECK(!L(cellKey2CharClose, a)); CHECK(L(cellKey2CharClose, a) == 0xFFFFFFFF80121305ull);
    fill(); const bool pads = !L(cellPadInit, 7); CHECK(!L(cellPadPeriphGetInfo, a)); CHECK(rd(a) <= 7); for (u32 i = 124; i < 180; i++) CHECK(!g[a + i]); CHECK(g[a + 180] == 0xEE); if (pads) CHECK(!L(cellPadEnd));
    // a saved game of a named user: the game's own value comes from the stack, the function for its state is asked
    u32 b = mem(64), space = mem(0x1000); memset(g + b, 0, 64); st32(g + b + 4, 4); st32(g + b, 4); st32(g + b + 32, 0x1000); st32(g + b + 36, space); const u32 at = (u32)c.r[1]; c.r[1] = at - 0x100; st64(g + at - 0x100 + 0x70, 0x4455); stat_user = 0; L(cellSaveDataUserAutoLoad, 0, 1, str("NOBODY-HAS-THIS"), 0, b, native_descriptor(on_stat), native_descriptor(on_stat), 0); CHECK(stat_user == 0x4455); c.r[1] = at; CHECK(!L(cellSaveDataEnableOverlay, 1));
    // a message without buttons that is told to go, half a second later at most, and tells the game
    c.f[1] = 50; CHECK(L(cellMsgDialogClose) == 0xFFFFFFFF8002B302ull); closed_with = 0; CHECK(!L(cellMsgDialogOpen2, 0x81, str("Loading"), native_descriptor(on_closed), 7, 0)); L(cellSysutilCheckCallback); CHECK(!closed_with); c.f[1] = 50; CHECK(!L(cellMsgDialogClose)); u64 t = micros(); while (!closed_with && micros() - t < 3000000) { L(cellSysutilCheckCallback); Sleep(5); } CHECK(closed_with == 703); CHECK(micros() - t > 30000 && micros() - t < 1000000);
    // an SPU program: code with zeros behind it, a note, zeros alone
    u32 e = mem(0x200); memset(g + e, 0, 0x200); st32(g + e, 0x7F454C46); g[e + 4] = 1; st16(g + e + 18, 23); st32(g + e + 24, 0x80); st32(g + e + 28, 52); st16(g + e + 44, 3); const u32 parts[3][6] = { { 1, 0x100, 0x80, 0, 0x40, 0x60 }, { 4, 0x180, 0, 0, 0x20, 0 }, { 1, 0x140, 0x400, 0, 0, 0x10 } }; for (u32 i = 0; i < 3; i++) for (u32 k = 0; k < 6; k++) st32(g + e + 52 + 32 * i + 4 * k, parts[i][k]);
    fill(); CHECK(!L(sys_spu_elf_get_information, e, a, a + 4)); CHECK(rd(a) == 0x80 && rd(a + 4) == 3); CHECK(!L(sys_spu_elf_get_segments, e, a, 3)); const u32 want[3][4] = { { 1, 0x80, 0x40, e + 0x100 }, { 2, 0xC0, 0x20, 0 }, { 2, 0x400, 0x10, 0 } }; for (u32 i = 0; i < 3; i++) for (u32 k = 0; k < 4; k++) CHECK(rd(a + 24 * i + (k < 3 ? 4 * k : 16)) == want[i][k]); CHECK(rd(a + 72) == 0xEEEEEEEE);
    fill(); CHECK(L(sys_spu_elf_get_segments, e, a, 2) == ENOMEM_); CHECK(rd(a + 48) == 0xEEEEEEEE); st16(g + e + 18, 21); CHECK(L(sys_spu_elf_get_information, e, a, a + 4) == 0xFFFFFFFF80010009ull);
    // voices: no microphone
    CHECK(L(cellVoiceStartEx, a) == 0xFFFFFFFF80310801ull); CHECK(!L(cellVoiceInitEx, a)); CHECK(L(cellVoiceInitEx, a) == 0xFFFFFFFF80310802ull); CHECK(L(cellVoiceStartEx, 0) == 0xFFFFFFFF80310805ull); CHECK(!L(cellVoiceStartEx, a)); memset(g + a, 0, 32); CHECK(!L(cellVoiceCreatePort, a + 64, a)); CHECK(L(cellVoiceSetPortAttr, rd(a + 64), 0, a) == 0xFFFFFFFF80310811ull); CHECK(L(cellVoiceGetPortAttr, rd(a + 64) + 1, 0, a) == 0xFFFFFFFF80310807ull); CHECK(!L(cellVoiceEnd));
}
static void offline_calls(Ppu& c) {
    u32 a = mem(64); CHECK(L(sceNpManagerGetOnlineId, a) == 0xFFFFFFFF8002AA01ull); auto was = game.network_started; game.network_started = nullptr; const bool on = !L(sceNpInit, 0x20000, mem(0x20000)); game.network_started = was; const u64 offline = 0xFFFFFFFF8002AA0Cull;
    for (u64 r : { L(sceNpManagerGetOnlineId, a), L(sceNpManagerGetOnlineName, a), L(sceNpManagerGetContentRatingFlag, a, a), L(sceNpManagerGetChatRestrictionFlag, a), L(sceNpManagerGetAccountAge, a) }) CHECK(r == offline); CHECK(L(sceNpManagerGetOnlineId, 0) != offline); CHECK(!L(sceNpCustomMenuActionSetActivation, a, 0)); if (on) CHECK(!L(sceNpTerm));
}
static Test t2("morecalls", small_calls), t3("offlinecalls", offline_calls);
