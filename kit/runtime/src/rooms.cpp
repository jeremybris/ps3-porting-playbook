// Games between players over the network: rooms and servers (sceNpMatching2) and the transport between two PCs (cellRudp). The libraries start and stop as on a console. Nobody is signed in, so no context can be made
// for the rooms; the transport can make contexts, but nothing ever reaches another PC. Every call answers at once, and no callback comes.
// The names of the functions are checked against their numbers. The numbers of the errors and the order of the arguments are from memory, not checked
#include "rt.h"
#include <set>
namespace tmx::rt {
static SRWLOCK play_lock = SRWLOCK_INIT; struct PlayLock { PlayLock() { AcquireSRWLockExclusive(&play_lock); } ~PlayLock() { ReleaseSRWLockExclusive(&play_lock); } PlayLock(const PlayLock&) = delete; };

// ---- rooms
enum : u64 { ROOMS_ALREADY_INITIALIZED = 0xFFFFFFFF80022302ull, ROOMS_NOT_INITIALIZED = 0xFFFFFFFF80022303ull, ROOMS_NO_CONTEXT = 0xFFFFFFFF80022306ull, ROOMS_INVALID_ARGUMENT = 0xFFFFFFFF8002230Aull, ROOMS_OFFLINE = 0xFFFFFFFF8002AA0Cull };
static bool rooms_on;
LIB(sceNpMatching2Init2) { PlayLock l; if (rooms_on) return ROOMS_ALREADY_INITIALIZED; rooms_on = true; return OK; }      // (stack, priority, { sizes }* or 0)
LIB(sceNpMatching2Term2) { PlayLock l; if (!rooms_on) return ROOMS_NOT_INITIALIZED; rooms_on = false; return OK; }
LIB(sceNpMatching2CreateContext) { PlayLock l; return !rooms_on ? ROOMS_NOT_INITIALIZED : !A(0) || !A(1) || !A(2) || !A(3) ? ROOMS_INVALID_ARGUMENT : ROOMS_OFFLINE; }      // (own name, communication id, pass phrase, context*, options): the name comes from the sign-in
#define NO_ROOMS(name) LIB(name) { PlayLock l; return rooms_on ? ROOMS_NO_CONTEXT : ROOMS_NOT_INITIALIZED; }      // there is no such context
NO_ROOMS(sceNpMatching2DestroyContext)
NO_ROOMS(sceNpMatching2ContextStartAsync)
NO_ROOMS(sceNpMatching2ContextStop)
NO_ROOMS(sceNpMatching2RegisterContextCallback)
NO_ROOMS(sceNpMatching2RegisterRoomEventCallback)
NO_ROOMS(sceNpMatching2RegisterRoomMessageCallback)
NO_ROOMS(sceNpMatching2SetDefaultRequestOptParam)
NO_ROOMS(sceNpMatching2GetServerIdListLocal)
NO_ROOMS(sceNpMatching2GetServerInfo)
NO_ROOMS(sceNpMatching2GetWorldInfoList)
NO_ROOMS(sceNpMatching2CreateJoinRoom)
NO_ROOMS(sceNpMatching2JoinRoom)
NO_ROOMS(sceNpMatching2LeaveRoom)
NO_ROOMS(sceNpMatching2SearchRoom)
NO_ROOMS(sceNpMatching2KickoutRoomMember)
NO_ROOMS(sceNpMatching2GetUserInfoList)
NO_ROOMS(sceNpMatching2GetRoomDataExternalList)
NO_ROOMS(sceNpMatching2SetRoomDataExternal)
NO_ROOMS(sceNpMatching2SetRoomDataInternal)
NO_ROOMS(sceNpMatching2GetEventData)
NO_ROOMS(sceNpMatching2ClearEventData)

// ---- the transport
enum : u64 { RUDP_NOT_INITIALIZED = 0xFFFFFFFF80770001ull, RUDP_ALREADY_INITIALIZED = 0xFFFFFFFF80770002ull, RUDP_NO_CONTEXT = 0xFFFFFFFF80770003ull, RUDP_INVALID_ARGUMENT = 0xFFFFFFFF80770004ull, RUDP_REFUSED = 0xFFFFFFFF8077000Aull, RUDP_NOT_BOUND = 0xFFFFFFFF80770013ull };
static bool rudp_on; static std::set<u32> ways; static u32 last_way;
LIB(cellRudpInit) { PlayLock l; if (rudp_on) return RUDP_ALREADY_INITIALIZED; rudp_on = true; return OK; }      // ({ its own malloc*, free* }* or 0): never asked, we keep nothing in the game's memory
LIB(cellRudpEnd) { PlayLock l; if (!rudp_on) return RUDP_NOT_INITIALIZED; rudp_on = false; ways.clear(); return OK; }
LIB(cellRudpEnableInternalIOThread) { PlayLock l; return rudp_on ? OK : RUDP_NOT_INITIALIZED; }      // (stack, priority): the thread that reads the sockets; there is nothing to read
LIB(cellRudpSetEventHandler) { PlayLock l; return rudp_on ? OK : RUDP_NOT_INITIALIZED; }            // (function, argument): never called
LIB(cellRudpCreateContext) { PlayLock l; if (!rudp_on) return RUDP_NOT_INITIALIZED; if (!A(2)) return RUDP_INVALID_ARGUMENT; ways.insert(++last_way); st32(m + A(2), last_way); return OK; }      // (function, argument, context*)
LIB(cellRudpTerminate) { PlayLock l; return !rudp_on ? RUDP_NOT_INITIALIZED : ways.erase(A(0)) ? OK : RUDP_NO_CONTEXT; }
#define WAY(name, answer) LIB(name) { PlayLock l; return !rudp_on ? RUDP_NOT_INITIALIZED : !ways.contains(A(0)) ? RUDP_NO_CONTEXT : answer; }
WAY(cellRudpSetOption, OK)
WAY(cellRudpBind, OK)                                                  // (context, socket, port, mode)
WAY(cellRudpInitiate, RUDP_REFUSED)                                    // refused at once: after OK the game would wait for the other side
WAY(cellRudpRead, RUDP_NOT_BOUND)
WAY(cellRudpWrite, RUDP_NOT_BOUND)
WAY(cellRudpGetSizeReadable, RUDP_NOT_BOUND)
WAY(cellRudpGetSizeWritable, RUDP_NOT_BOUND)
WAY(cellRudpGetContextStatus, RUDP_NOT_BOUND)
WAY(cellRudpGetRemoteInfo, RUDP_NOT_BOUND)
}
