// cellSysutilAvc2, the console's voice and video chat, and the microphones that are given to it: nobody is signed in and no microphone is plugged in, so it is never loaded. Every call says so at once, and no callback comes.
// The names of the functions are checked against their numbers; the numbers of the errors are from memory, not checked
#include "rt.h"
namespace tmx::rt {
enum : u64 { AVC2_NOT_SUPPORTED = 0xFFFFFFFF8002B702ull, AVC2_NOT_INITIALIZED = 0xFFFFFFFF8002B703ull, AVC2_INVALID_ARGUMENT = 0xFFFFFFFF8002B705ull };
LIB(cellSysutilAvc2InitParam) { return A(1) ? AVC2_NOT_SUPPORTED : AVC2_INVALID_ARGUMENT; }      // (version, parameters*): refused, so that no game goes on with parameters that nobody has filled in
LIB(cellSysutilAvc2LoadAsync) { return AVC2_NOT_SUPPORTED; }          // after OK the game would wait for its callback
#define NOT_LOADED(name) LIB(name) { return AVC2_NOT_INITIALIZED; }
NOT_LOADED(cellSysutilAvc2UnloadAsync)
NOT_LOADED(cellSysutilAvc2JoinChatRequest)
NOT_LOADED(cellSysutilAvc2LeaveChatRequest)
NOT_LOADED(cellSysutilAvc2StartStreaming)
NOT_LOADED(cellSysutilAvc2StopStreaming)
NOT_LOADED(cellSysutilAvc2SetStreamingTarget)
NOT_LOADED(cellSysutilAvc2Unload)
NOT_LOADED(cellSysutilAvc2SetAttribute)
NOT_LOADED(cellSysutilAvc2SetPlayerVoiceMuting)
NOT_LOADED(cellSysutilAvc2GetPlayerVoiceMuting)
// Microphones as the system lists them (cellSysutilAvconfExt): there is none
LIB(cellAudioInGetAvailableDeviceInfo) { return 0; }                  // (room, list*): how many it wrote
LIB(cellAudioInRegisterDevice) { return 0; }                          // (kind, name, options, settings): the number of the entry
LIB(cellAudioInUnregisterDevice) { return OK; }
LIB(cellAudioInSetDeviceMode) { return OK; }
}
