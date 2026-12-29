// Games between players on a console where nobody is signed in (rooms.cpp), and the small calls that came with them: the libraries start and stop, everything else answers at once, and nothing says that it has begun
#include "test.h"
constexpr u64 E(u32 x) { return 0xFFFFFFFF00000000ull | x; }
static void room_calls(Ppu& c) {
    const u32 a = mem(64); const u64 off = E(0x80022303), none = E(0x80022306);
    auto all = [&](u64 want) { for (u64 r : { L(sceNpMatching2DestroyContext, 1), L(sceNpMatching2ContextStartAsync, 1, 0), L(sceNpMatching2ContextStop, 1), L(sceNpMatching2RegisterContextCallback, 1, 1, 0), L(sceNpMatching2RegisterRoomEventCallback, 1, 1, 0), L(sceNpMatching2RegisterRoomMessageCallback, 1, 1, 0), L(sceNpMatching2SetDefaultRequestOptParam, 1, a),
        L(sceNpMatching2GetServerIdListLocal, 1, a, 4), L(sceNpMatching2GetServerInfo, 1, a, 0, a), L(sceNpMatching2GetWorldInfoList, 1, a, 0, a), L(sceNpMatching2CreateJoinRoom, 1, a, 0, a), L(sceNpMatching2JoinRoom, 1, a, 0, a), L(sceNpMatching2LeaveRoom, 1, a, 0, a), L(sceNpMatching2SearchRoom, 1, a, 0, a), L(sceNpMatching2KickoutRoomMember, 1, a, 0, a),
        L(sceNpMatching2GetUserInfoList, 1, a, 0, a), L(sceNpMatching2GetRoomDataExternalList, 1, a, 0, a), L(sceNpMatching2SetRoomDataExternal, 1, a, 0, a), L(sceNpMatching2SetRoomDataInternal, 1, a, 0, a), L(sceNpMatching2GetEventData, 1, 1, a, 64), L(sceNpMatching2ClearEventData, 1, 1) }) CHECK(r == want); };
    all(off); CHECK(L(sceNpMatching2Term2) == off); CHECK(L(sceNpMatching2CreateContext, a, a, a, a, 0) == off); CHECK(!L(sceNpMatching2Init2, 0, 0, 0)); CHECK(L(sceNpMatching2Init2, 0, 0, 0) == E(0x80022302)); all(none);
    CHECK(L(sceNpMatching2CreateContext, 0, a, a, a, 0) == E(0x8002230A)); CHECK(L(sceNpMatching2CreateContext, a, a, a, a, 0) == E(0x8002AA0C)); CHECK(!L(sceNpMatching2Term2)); all(off);
}
static void rudp_calls(Ppu& c) {
    const u32 a = mem(64); const u64 off = E(0x80770001), none = E(0x80770003), idle = E(0x80770013);
    CHECK(L(cellRudpEnd) == off); CHECK(L(cellRudpCreateContext, 1, 0, a) == off); CHECK(L(cellRudpEnableInternalIOThread, 0x4000, 1001) == off); CHECK(L(cellRudpSetEventHandler, 1, 0) == off); CHECK(L(cellRudpBind, 1, 1, 1, 1) == off); CHECK(L(cellRudpTerminate, 1) == off);
    CHECK(!L(cellRudpInit, a)); CHECK(L(cellRudpInit, a) == E(0x80770002)); CHECK(!L(cellRudpEnableInternalIOThread, 0x4000, 1001)); CHECK(!L(cellRudpSetEventHandler, 1, 0)); CHECK(L(cellRudpCreateContext, 1, 0, 0) == E(0x80770004));
    CHECK(!L(cellRudpCreateContext, 1, 0, a)); CHECK(!L(cellRudpCreateContext, 1, 0, a + 4)); const u32 x = rd(a), y = rd(a + 4); CHECK(x && y && x != y);
    CHECK(!L(cellRudpSetOption, x, 1, a, 4)); CHECK(!L(cellRudpBind, x, 1, 1, 1)); CHECK(L(cellRudpInitiate, x, a, 16, 1) == E(0x8077000A)); CHECK(L(cellRudpInitiate, x + 100, a, 16, 1) == none);
    for (u64 r : { L(cellRudpRead, x, a, 4, 0, 0), L(cellRudpWrite, x, a, 4, 0), L(cellRudpGetSizeReadable, x), L(cellRudpGetSizeWritable, x), L(cellRudpGetContextStatus, x, a, 64), L(cellRudpGetRemoteInfo, x, a, a, a) }) CHECK(r == idle);
    CHECK(!L(cellRudpTerminate, x)); CHECK(L(cellRudpTerminate, x) == none); CHECK(L(cellRudpWrite, x, a, 4, 0) == none); CHECK(L(cellRudpWrite, y, a, 4, 0) == idle); CHECK(!L(cellRudpEnd)); CHECK(!L(cellRudpInit, 0)); CHECK(L(cellRudpWrite, y, a, 4, 0) == none); CHECK(!L(cellRudpEnd));      // the end takes the contexts with it
}
static void beside_rooms(Ppu& c) {
    const u32 to = mem(64), need = mem(16); auto escape = [&](const char* s, u32 room) { memset(g + to, 'x', 64); st32(g + need, 0); const u64 r = L(cellHttpUtilEscapeUri, to, room, str(s), strlen(s), need); return std::pair(r, std::string(text(g, to), strnlen(text(g, to), 64))); };
    CHECK(escape("aZ09-_.~", 64) == std::pair(0ull, std::string("aZ09-_.~"))); CHECK(escape("a b/\xE4%", 14).first == E(0x80710006) && rd(need) == 15); CHECK(escape("a b/\xE4%", 15) == std::pair(0ull, std::string("a%20b%2F%E4%25"))); CHECK(escape("a b", 5).first == E(0x80710006) && rd(need) == 6 && g[to] == 'x'); CHECK(!L(cellHttpUtilEscapeUri, 0, 0, str("a b"), 3, need) && rd(need) == 6); CHECK(L(cellHttpUtilEscapeUri, to, 9, 0, 3, need) == E(0x80710005));
    CHECK(L(cellSslCertGetSubjectName, 1, to) == E(0x80740001)); CHECK(!L(cellSslInit, to, 64)); for (u64 r : { L(cellSslCertGetSerialNumber, 1, to), L(cellSslCertGetPublicKey, 1, to), L(cellSslCertGetRsaPublicKeyModulus, 1, to), L(cellSslCertGetRsaPublicKeyExponent, 1, to), L(cellSslCertGetSubjectName, 1, to), L(cellSslCertGetIssuerName, 1, to), L(cellSslCertGetNameEntryCount, 1, to), L(cellSslCertGetNameEntryInfo, 1, 0, to) }) CHECK(r == E(0x80740005)); CHECK(!L(cellSslEnd));
    for (u64 r : { L(cellSysutilAvc2Unload), L(cellSysutilAvc2SetAttribute, 1, to), L(cellSysutilAvc2SetPlayerVoiceMuting, 1, 1), L(cellSysutilAvc2GetPlayerVoiceMuting, 1, to) }) CHECK(r == E(0x8002B703));
    CHECK(L(sceNpEulaAbort) == E(0x8002E502)); CHECK(L(sceNpEulaShowCurrentEula, 0, 1, 0, 1, 0) == E(0x8002E501)); CHECK(L(sceNpEulaShowCurrentEula, to, 1, 0, 1, 0) == E(0x8002AA0C)); CHECK(!L(cellUserInfoEnableOverlay, 1));
    CHECK(L(sceNpSignalingTerminateConnection, 1, 1) == E(0x8002AA01)); CHECK(!L(sceNpInit, 0x20000, 1)); CHECK(L(sceNpSignalingTerminateConnection, 1, 1) == E(0x8002AA06)); CHECK(!L(sceNpTerm));
    CHECK(L(cellFsGetBlockSize, str("/dev_hdd0/not/there"), to, to + 8)); st64(g + to, 0); L(cellFsMkdir, str("/dev_hdd0/blocks"), 0777); CHECK(!L(cellFsGetBlockSize, str("/dev_hdd0/blocks"), to, to + 8) && ld64(g + to) == 512 && ld64(g + to + 8) == 4096);
}
static Test t1("roomcalls", room_calls), t2("rudpcalls", rudp_calls), t3("besiderooms", beside_rooms);
