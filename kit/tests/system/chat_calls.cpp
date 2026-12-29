// Voice chat, signaling and microphones on a console where nobody is signed in: every call answers at once, and none says that something has begun
#include "test.h"
static void chat_calls(Ppu& c) {
    CHECK(L(cellSysutilAvc2InitParam, 100, 0) == 0xFFFFFFFF8002B705ull); CHECK(L(cellSysutilAvc2InitParam, 100, 0x1000000) == 0xFFFFFFFF8002B702ull); CHECK(L(cellSysutilAvc2LoadAsync, 0, ~0u, 0, 0) == 0xFFFFFFFF8002B702ull);
    CHECK(L(cellSysutilAvc2UnloadAsync) == 0xFFFFFFFF8002B703ull); CHECK(L(cellSysutilAvc2JoinChatRequest, 0) == 0xFFFFFFFF8002B703ull); CHECK(L(cellSysutilAvc2StartStreaming) == 0xFFFFFFFF8002B703ull);
    CHECK(!L(cellAudioInGetAvailableDeviceInfo, 4, 0));
    CHECK(L(cellMicOpenEx, 0) == 0xFFFFFFFF80140103ull); CHECK(!L(cellMicInit)); CHECK(L(cellMicOpenEx, 0) == 0xFFFFFFFF8014010Eull); CHECK(!L(cellMicEnd));
    CHECK(L(sceNpSignalingCreateCtx, 1, 1, 0, 1) == 0xFFFFFFFF8002AA01ull); CHECK(L(sceNpSignalingGetConnectionStatus, 1) == 0xFFFFFFFF8002AA01ull); CHECK(!L(sceNpInit, 0x20000, 1));
    CHECK(L(sceNpSignalingCreateCtx, 1, 1, 0, 1) == 0xFFFFFFFF8002AA0Cull); CHECK(L(sceNpSignalingGetConnectionStatus, 1) == 0xFFFFFFFF8002AA06ull);
    CHECK(L(sceNpBasicSendMessage, 1, 1, 4) == 0xFFFFFFFF8002A66Dull); CHECK(!L(sceNpBasicRegisterHandler, 1, 1, 0)); CHECK(L(sceNpBasicSendMessage, 0, 1, 4) == 0xFFFFFFFF8002A665ull); CHECK(L(sceNpBasicSendMessage, 1, 1, 4) == 0xFFFFFFFF8002A678ull);
    CHECK(!L(sceNpBasicUnregisterHandler)); CHECK(!L(sceNpTerm));
}
static Test t1("chatcalls", chat_calls);
