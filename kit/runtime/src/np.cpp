// The PlayStation Network libraries of a console on which nobody is signed in, and never will be: the port does not use the network. The libraries start and
// stop as usual; whatever needs an account or a server answers at once with the error of a signed-out console, so the game never waits for something that cannot come.
// With net_online (net_wire.h) a player is signed in, for games between PCs: with a name, a ticket that only the port's own servers can read, and as friends those that the port names. Nothing of it comes from Sony or goes there.
#include "dialogs.h"
#include "game.h"
#include "net_wire.h"
#include "rt.h"
#include <algorithm>
#include <deque>

namespace tmx::rt {
enum NpError : u64 {
#define E_(name, n) name = 0xFFFFFFFF00000000ull | n
    E_(NP_NOT_INITIALIZED, 0x8002AA01), E_(NP_ALREADY_INITIALIZED, 0x8002AA02), E_(NP_INVALID_ARGUMENT, 0x8002AA03), E_(NP_ID_NOT_FOUND, 0x8002AA06), E_(NP_INVALID_STATE, 0x8002AA0A), E_(NP_OFFLINE, 0x8002AA0C), E_(NP_INSUFFICIENT_BUFFER, 0x8002AA0F),
    E_(BASIC_NOT_INITIALIZED, 0x8002A662), E_(BASIC_INVALID_ARGUMENT, 0x8002A665), E_(BASIC_NO_EVENT, 0x8002A66A), E_(BASIC_EXCEEDS_MAX, 0x8002A66B), E_(BASIC_NOT_REGISTERED, 0x8002A66D), E_(BASIC_DATA_LOST, 0x8002A66E), E_(BASIC_BUSY, 0x8002A66F), E_(BASIC_CANCEL, 0x8002A671), E_(BASIC_INVALID_DATA_ID, 0x8002A673), E_(BASIC_NOT_CONNECTED, 0x8002A678),
    E_(COMMUNITY_ALREADY_INITIALIZED, 0x8002A101), E_(COMMUNITY_NOT_INITIALIZED, 0x8002A102), E_(COMMUNITY_TOO_MANY_OBJECTS, 0x8002A107), E_(COMMUNITY_INSUFFICIENT_ARGUMENT, 0x8002A1A1), E_(COMMUNITY_INVALID_ID, 0x8002A1A3), E_(COMMUNITY_INVALID_ONLINE_ID, 0x8002A1A4),
    E_(UTIL_INVALID_ARGUMENT, 0x8002AB01), E_(UTIL_NOT_MATCH, 0x8002AB0F),
    E_(FRIENDLIST_NOT_INITIALIZED, 0x8002AB21), E_(FRIENDLIST_INVALID_ARGUMENT, 0x8002AB28),
    E_(COMMERCE_NOT_INITIALIZED, 0x80023001), E_(COMMERCE_ALREADY_INITIALIZED, 0x80023002), E_(COMMERCE_INVALID_ARGUMENT, 0x80023003), E_(COMMERCE_UNSUPPORTED_VERSION, 0x80023004), E_(COMMERCE_CTX_NOT_FOUND, 0x8002300C),
    E_(DRM_INVALID_PARAM, 0x80029502), E_(DRM_UNKNOWN_VERSION, 0x8002951A), E_(DRM_LICENSE_NOT_FOUND, 0x80029521), E_(DRM_FORMAT, 0x80029530),
    E_(EULA_INVALID_ARGUMENT, 0x8002E501), E_(EULA_NOT_INITIALIZED, 0x8002E502),
#undef E_
};
static SRWLOCK np_lock = SRWLOCK_INIT; struct NpLock { NpLock() { AcquireSRWLockExclusive(&np_lock); } ~NpLock() { ReleaseSRWLockExclusive(&np_lock); } NpLock(const NpLock&) = delete; };
static void basic_ends(); static bool np_on, basic_on;                                          // the library, the handler for messages and friends

// Two libraries, the older sceNp and sceNp2: a game may start one or both, and end each for itself. The older one is refused when the newer one has started already, the newer one is not when the older one has (after RPCS3's sceNp.cpp and sceNp2.cpp)
static bool np_old, np_new;
static u64 np_start(u8* m, u32 size, u32 pool, bool& mine) {            // (pool size, pool): the least there is, 128 KB
    if (!size || !pool) return NP_INVALID_ARGUMENT; if (size < 0x20000) return NP_INSUFFICIENT_BUFFER; mine = true; if (np_on) return OK;
    np_on = true; log(net_player().empty() ? "PlayStation Network: signed out, the port never connects" : "PlayStation Network: the game is told that a player is signed in, for play between PCs"); if (game.network_started) game.network_started(m); return OK;
}
static u64 np_end(bool& mine) { if (!mine) return NP_NOT_INITIALIZED; mine = false; if (!np_old && !np_new) { np_on = false; basic_ends(); } return OK; }
LIB(sceNp2Init) { NpLock l; return np_new ? (u64)NP_ALREADY_INITIALIZED : np_start(m, A(0), A(1), np_new); }
LIB(sceNp2Term) { NpLock l; return np_end(np_new); }
LIB(sceNpInit) { NpLock l; return np_on ? (u64)NP_ALREADY_INITIALIZED : np_start(m, A(0), A(1), np_old); }
LIB(sceNpTerm) { NpLock l; return np_end(np_old); }

// ---- manager: who is signed in. The callback is only called when that changes, which it never does.
#define MANAGER(name, bad_argument, answer) LIB(name) { NpLock l; if (!np_on) return NP_NOT_INITIALIZED; if (bad_argument) return NP_INVALID_ARGUMENT; answer; }
static u32 told, told_with; static std::string ticket;                // the game's function for news and what it wants to be told with; the ticket that came
static bool signed_in() { return !net_player().empty(); }
static void put_np_id(u8* p) { memset(p, 0, 36); const std::string n = net_player(); memcpy(p, n.data(), n.size()); }      // SceNpId: name[16], 0, -[3], then region and platform, here none
MANAGER(sceNpManagerRegisterCallback, !A(0), told = A(0); told_with = A(1); return OK)
MANAGER(sceNpManagerUnregisterCallback, false, told = 0; return OK)
LIB(sceNpManagerGetStatus) { NpLock l; if (!np_on && !signed_in()) return NP_NOT_INITIALIZED; if (!A(0)) return NP_INVALID_ARGUMENT; st32(m + A(0), signed_in() ? 3 : ~0u); return OK; }  // SCE_NP_MANAGER_STATUS_ONLINE, _OFFLINE. Signed in it answers before the library starts too: a game asks between two starts
MANAGER(sceNpManagerGetCachedInfo, !A(1), return ENOENT_)             // (user, info*): what was kept from the last sign-in. This user has no PSN account; the game says so and leaves its online menu.
MANAGER(sceNpManagerGetAvatarUrl, !A(0), return NP_OFFLINE)
MANAGER(sceNpManagerGetNpId, !A(0), if (signed_in()) { put_np_id(m + A(0)); return OK; } return NP_OFFLINE)
MANAGER(sceNpManagerGetSigninId, !A(0), return NP_OFFLINE)
MANAGER(sceNpManagerGetPsHandle, !A(0), if (signed_in()) { memset(m + A(0), 0, 20); memcpy(m + A(0), net_player().data(), net_player().size()); return OK; } return NP_OFFLINE)
MANAGER(sceNpManagerGetMyLanguages, !A(0), return NP_OFFLINE)
LIB(sceNpFriendlist) { NpLock l; return !np_on ? FRIENDLIST_NOT_INITIALIZED : !A(0) ? FRIENDLIST_INVALID_ARGUMENT : NP_OFFLINE; }      // (callback, the game's own, memory container): the console's window with the friends does not open, and its callback is not called
MANAGER(sceNpManagerGetNetworkTime, !A(0), return NP_OFFLINE)
MANAGER(sceNpManagerGetAccountRegion, !A(0) || !A(1), return NP_OFFLINE)
MANAGER(sceNpManagerGetContentRatingFlag, !A(0) || !A(1), if (signed_in()) { st32(m + A(0), 0); st32(m + A(1), 21); return OK; } return NP_OFFLINE)      // (is there a limit*, age*); this and the next two as in RPCS3, from memory
MANAGER(sceNpManagerGetChatRestrictionFlag, !A(0), if (signed_in()) { st32(m + A(0), 0); return OK; } return NP_OFFLINE)
MANAGER(sceNpManagerGetAccountAge, !A(0), if (signed_in()) { st32(m + A(0), 21); return OK; } return NP_OFFLINE)
MANAGER(sceNpManagerRequestTicket2, !A(0) || !A(2), return NP_OFFLINE)
// The answer comes later as news: event FF with the ticket's size
static u64 ask_ticket() { if (!signed_in()) return NP_OFFLINE; ticket = "PLAYER " + net_player(); net_later(50000, [n = (u32)ticket.size()](Ppu& c) { u32 f, with; { NpLock l; f = told; with = told_with; } if (f) guest_call(c, f, { 0xFF, n, with }); }); return OK; }
MANAGER(sceNpManagerRequestTicket, !A(0) || !A(1), return ask_ticket())       // (player, service, cookie, its size, entitlement, how many): without the version that the 2 has in front
MANAGER(sceNpManagerGetTicket, !A(1), if (ticket.empty() || !signed_in()) return NP_INVALID_STATE; const u32 room = (u32)ld32(m + A(1)); st32(m + A(1), (u32)ticket.size()); if (A(0)) { if (room < ticket.size()) return NP_INSUFFICIENT_BUFFER; memcpy(m + A(0), ticket.data(), ticket.size()); } return OK)        // (to* or 0, size*). Signed out: no ticket has come
MANAGER(sceNpManagerGetTicketParam, !A(1), return NP_INVALID_STATE)
MANAGER(sceNpManagerSubSignin, !A(1), return NP_OFFLINE)              // (user, callback, argument, flags) for a second player: refused at once, because after OK the game waits for the callback
MANAGER(sceNpManagerSubSignout, !A(0), return NP_ID_NOT_FOUND)
MANAGER(sceNpManagerGetOnlineId, !A(0), if (signed_in()) { memset(m + A(0), 0, 20); memcpy(m + A(0), net_player().data(), net_player().size()); return OK; } return NP_OFFLINE)
MANAGER(sceNpManagerGetOnlineName, !A(0), return NP_OFFLINE)
MANAGER(sceNpManagerGetEntitlementIdList, !A(0), return NP_INVALID_STATE)      // read out of a ticket: none has come
MANAGER(sceNpManagerGetEntitlementById, !A(0), return NP_INVALID_STATE)

// ---- basic: presence, friends, messages
#define BASIC(name, bad_argument, answer) LIB(name) { NpLock l; if (!np_on) return BASIC_NOT_INITIALIZED; if (!basic_on) return BASIC_NOT_REGISTERED; if (bad_argument) return BASIC_INVALID_ARGUMENT; return answer; }
// News for the game: its function is called once for each, and it then fetches what belongs to it with sceNpBasicGetEvent, once for each call. So a piece of news is in the queue before the call, and nothing else ever is.
// Only "these were all the friends" (6) is told and has nothing to fetch: a game that counts the calls would get every later piece one too late. Numbers as in RPCS3's list
enum : s32 { FRIEND_AWAY = 0, FRIEND_THERE = 1, FRIENDS_WERE_ALL = 6, INVITATION_SENT = 13, INVITATION_ANSWERED = 14, INVITATION_CAME = 16 };      // 16 and not 5: that is what a game listens for that shows its invitations by sceNpBasicRecvMessageCustom
struct News { s32 event; std::string from, data; }; static std::deque<News> fetch;
static u32 basic_tell, basic_with, basic_round;                       // the game's function, what it wants to be told with, and how often one was registered: news for an older one are lost
static std::vector<std::string> friends, friends_told; static bool friends_known;      // who is there; who of them the game believes to be there; whether it has heard that these were all
static void tell(Ppu& c, u32 round, News n, u64 result = 0) {         // on a thread of the game, without the lock
    u32 f, with; { NpLock l; if (!basic_on || basic_round != round) return; f = basic_tell; with = basic_with; if (n.event != FRIENDS_WERE_ALL) { fetch.push_back(n); if (fetch.size() > 256) { auto i = std::find_if(fetch.begin(), fetch.end(), [](auto& x) { return x.event == FRIEND_AWAY || x.event == FRIEND_THERE; }); fetch.erase(i == fetch.end() ? fetch.begin() : i); } } } guest_call(c, f, { (u64)(s64)n.event, result, 0, with });
}
static void tell_friends(Ppu& c, u32 round, bool first) {             // what has changed since the last time
    std::vector<News> v; { NpLock l; if (!basic_on || basic_round != round || (!first && !friends_known)) return; const auto in = [](auto& list, const std::string& n) { return std::find(list.begin(), list.end(), n) != list.end(); };
        for (auto& n : friends_told) if (!in(friends, n)) v.push_back({ FRIEND_AWAY, n, {} }); for (auto& n : friends) if (!in(friends_told, n)) v.push_back({ FRIEND_THERE, n, {} }); friends_told = friends; friends_known = true; }
    for (auto& n : v) tell(c, round, n); if (first) tell(c, round, { FRIENDS_WERE_ALL, {}, {} });
}
void net_friends(const std::vector<std::string>& names) { u32 round; { NpLock l; if (names == friends) return; friends = names; if (!friends_known) return; round = basic_round; } net_later(0, [round](Ppu& c) { tell_friends(c, round, false); }); }
static void basic_ends() { basic_on = friends_known = false; fetch.clear(); friends_told.clear(); }
LIB(sceNpBasicRegisterContextSensitiveHandler) {
    NpLock l; if (!np_on) return BASIC_NOT_INITIALIZED; if (basic_on) return BASIC_EXCEEDS_MAX; if (!A(0) || !A(1)) return BASIC_INVALID_ARGUMENT; basic_ends(); basic_on = true; basic_tell = A(1); basic_with = A(2); const u32 round = ++basic_round;
    if (signed_in()) net_later(50000, [round](Ppu& c) { tell_friends(c, round, true); }); return OK;
}
LIB(sceNpBasicRegisterHandler) { return lib_sceNpBasicRegisterContextSensitiveHandler(c, m); }                    // the same arguments; its handler is told a little less
LIB(sceNpBasicUnregisterHandler) { NpLock l; if (!np_on) return BASIC_NOT_INITIALIZED; if (!basic_on) return BASIC_NOT_REGISTERED; basic_ends(); return OK; }
static u64 next_news(u8* m, u32 event, u32 from, u32 data, u32 size) {
    if (fetch.empty()) return BASIC_NO_EVENT; const News n = std::move(fetch.front()); fetch.pop_front(); st32(m + event, (u32)n.event); u8* p = m + from; memset(p, 0, 0xD8); for (u32 at : { 0u, 36u }) memcpy(p + at, n.from.data(), std::min<size_t>(n.from.size(), 16));      // SceNpId, then the name again[52] and the address of a picture[128]
    const u32 room = (u32)ld32(m + size), k = std::min(room, (u32)n.data.size()); memcpy(m + data, n.data.data(), k); st32(m + size, k); return k < n.data.size() ? (u64)BASIC_DATA_LOST : (u64)OK;
}
BASIC(sceNpBasicGetEvent, !A(0) || !A(1) || !A(2) || !A(3), next_news(m, A(0), A(1), A(2), A(3)))      // (event*, from*, data*, size*)

// Invitations. The console has a window to choose whom to invite and one with those that came; here a question for each friend and each invitation, like the lists of saved games
void (*net_invite)(const std::string& to, const std::string& data) = nullptr;
struct Invitation { std::string from, data; u64 id; }; static std::vector<Invitation> invitations; static u64 invitation_ids; static bool invitation_window; static std::string invitation_chosen;
void net_invited(const std::string& from, const std::string& data) {
    if (data.empty() || data.size() > 512) return; u32 round; { NpLock l; std::erase_if(invitations, [&](auto& x) { return x.from == from; }); if (invitations.size() >= 32) invitations.erase(invitations.begin()); invitations.push_back({ from, data, ++invitation_ids }); round = basic_round; }
    log("PlayStation Network: %s sends an invitation", from.c_str()); net_later(0, [round, from](Ppu& c) { tell(c, round, { INVITATION_CAME, from, {} }); });
}
void net_uninvited(const std::string& from) { NpLock l; std::erase_if(invitations, [&](auto& x) { return x.from == from; }); }
static void window_over(Ppu& c, const News& n, u64 result) { u32 round; { NpLock l; invitation_window = false; round = basic_round; } tell(c, round, n, result); }      // a game waits for this one, however the window ended
static void window_says(const std::string& text, News n) { Dialog d; d.text = text; d.buttons = Buttons::OK; d.can_cancel = d.repeats_ok = true; dialog_open(d, [n](Ppu& c, Answer, const std::u16string&) { window_over(c, n, BASIC_CANCEL); }); }
static void ask_whom(std::vector<std::string> left, std::string data) {
    const News over{ INVITATION_SENT, {}, {} }; if (left.empty()) return window_says("There is nobody who could be invited now.", over); Dialog d; d.text = "Do you want to invite " + left[0] + "?"; d.buttons = Buttons::YES_NO; d.can_cancel = d.repeats_ok = true;
    dialog_open(d, [=](Ppu& c, Answer a, const std::u16string&) { if (a == Answer::NO && left.size() > 1) return ask_whom({ left.begin() + 1, left.end() }, data);
        if (a == Answer::YES) { bool there; { NpLock l; there = std::find(friends.begin(), friends.end(), left[0]) != friends.end(); } if (!there) return window_says(left[0] + " is not there any more.", over); } if (a == Answer::YES && net_invite) { net_invite(left[0], data); notice("Invitation sent to " + left[0]); } window_over(c, over, a == Answer::YES ? (u64)OK : (u64)BASIC_CANCEL); });
}
static void ask_which(std::vector<Invitation> left) {
    const News closed{ INVITATION_ANSWERED, {}, {} }; if (left.empty()) return window_says("There are no invitations.", closed); Dialog d; d.text = left[0].from + " invites you to a game. Do you want to join?"; d.buttons = Buttons::YES_NO; d.can_cancel = d.repeats_ok = true;
    dialog_open(d, [=](Ppu& c, Answer a, const std::u16string&) {
        const Invitation& x = left[0]; const auto same = [&](auto& y) { return y.from == x.from && y.data == x.data; }; bool there; { NpLock l; there = std::any_of(invitations.begin(), invitations.end(), same); if (a == Answer::NO) std::erase_if(invitations, same); if (a == Answer::YES && there) invitation_chosen = x.data; }      // one that was accepted stays: the game may still ask whether to leave what is being played
        if (a == Answer::YES && !there) return window_says("This invitation does not count any more.", closed); if (a == Answer::NO && left.size() > 1) return ask_which({ left.begin() + 1, left.end() }); if (a == Answer::CANCEL) return window_over(c, closed, BASIC_CANCEL);
        u8 p[32]{}; st32(p + 12, (u32)x.id); st32(p + 16, 1); st32(p + 20, (u32)x.data.size()); st32(p + 24, a == Answer::YES ? 2 : 3); p[28] = 1;      // { flags[8], number[8], what to load: 1 the invitation, its size, 2 accepted or 3 declined, used up, -[3] }
        window_over(c, { INVITATION_ANSWERED, x.from, std::string((const char*)p, 32) }, OK); });
}
static u64 window_opens(std::function<void()> show) { { NpLock l; if (!np_on) return BASIC_NOT_INITIALIZED; if (!basic_on) return BASIC_NOT_REGISTERED; if (invitation_window) return BASIC_BUSY; invitation_window = true; } show(); return OK; }      // also when the player has just gone offline: the game waits for the end of the window
LIB(sceNpBasicSendMessageGui) {  // ({ -[8], kind[2], sub kind[2], features, to whom*, how many, subject*, text*, data*, size }*, container)
    { NpLock l; if (!np_on) return BASIC_NOT_INITIALIZED; if (!basic_on) return BASIC_NOT_REGISTERED; } if (!A(0)) return BASIC_INVALID_ARGUMENT; const u8* p = m + A(0); if (ld16(p + 8) != 3 || !net_invite) return BASIC_NOT_CONNECTED;      // 3: an invitation. The other kinds have nowhere to go
    const u32 at = (u32)ld32(p + 32), size = (u32)ld32(p + 36); if (!at || !size) return BASIC_INVALID_ARGUMENT; if (size > 512) return BASIC_EXCEEDS_MAX; const std::string data((const char*)m + at, size); std::vector<std::string> v; { NpLock l; v = friends; } return window_opens([&] { ask_whom(v, data); });
}
LIB(sceNpBasicRecvMessageCustom) {  // (kind[2], options, container)
    { NpLock l; if (!np_on) return BASIC_NOT_INITIALIZED; if (!basic_on) return BASIC_NOT_REGISTERED; } if ((A(0) & 0xFFFF) != 3 || !net_invite) return BASIC_NOT_CONNECTED; std::vector<Invitation> v; { NpLock l; v = invitations; } std::reverse(v.begin(), v.end()); return window_opens([&] { ask_which(v); });      // the newest first
}
static u64 load_invitation(u8* m, u32 which, u32 to, u32 size) { if (which != 1 || invitation_chosen.empty()) return BASIC_INVALID_DATA_ID; const u32 room = (u32)ld32(m + size), k = std::min(room, (u32)invitation_chosen.size()); memcpy(m + to, invitation_chosen.data(), k); st32(m + size, k); return k < invitation_chosen.size() ? (u64)BASIC_DATA_LOST : (u64)OK; }
BASIC(sceNpBasicSetPresence, A(1) && !A(0), A(1) > 128 ? BASIC_EXCEEDS_MAX : (u64)OK)   // would be shown to friends after signing in
BASIC(sceNpBasicSendMessage, !A(0) || !A(1), BASIC_NOT_CONNECTED)      // (to whom, data, its size)
BASIC(sceNpBasicAddBlockListEntry, !A(0), BASIC_NOT_CONNECTED)
BASIC(sceNpBasicAddPlayersHistoryAsync, !A(0), BASIC_NOT_CONNECTED)
BASIC(sceNpBasicRecvMessageAttachmentLoad, !A(1) || !A(2), load_invitation(m, A(0), A(1), A(2)))      // (which, buffer, size*): what the inviting game sent along, for the invitation answered last
BASIC(sceNpBasicGetFriendListEntryCount, !A(0), signed_in() ? (st32(m + A(0), 0), (u64)OK) : NP_ID_NOT_FOUND)     // the lists belong to an account
BASIC(sceNpBasicGetFriendPresenceByIndex, !A(1) || !A(2), NP_ID_NOT_FOUND)      // (which, who*, state*, options)
BASIC(sceNpBasicAddFriend, !A(0), BASIC_NOT_CONNECTED)
BASIC(sceNpBasicAbortGui, false, BASIC_NOT_CONNECTED)                // no window for messages is open
BASIC(sceNpBasicGetCustomInvitationEntryCount, !A(0), NP_ID_NOT_FOUND)
BASIC(sceNpBasicGetFriendPresenceByIndex2, !A(1) || !A(2), NP_ID_NOT_FOUND)
BASIC(sceNpBasicGetFriendPresenceByNpId2, !A(0) || !A(1), NP_ID_NOT_FOUND)
BASIC(sceNpBasicGetBlockListEntryCount, !A(0), signed_in() ? (st32(m + A(0), 0), (u64)OK) : NP_ID_NOT_FOUND)
BASIC(sceNpBasicGetBlockListEntry, !A(1), NP_ID_NOT_FOUND)
BASIC(sceNpBasicGetPlayersHistoryEntryCount, !A(1), NP_ID_NOT_FOUND)
BASIC(sceNpBasicGetPlayersHistoryEntry, !A(2), NP_ID_NOT_FOUND)
BASIC(sceNpBasicSetPresenceDetails, !A(0), OK)                        // like sceNpBasicSetPresence
BASIC(sceNpBasicSetPresenceDetails2, !A(0), OK)
BASIC(sceNpBasicAddPlayersHistory, !A(0), signed_in() ? (u64)OK : BASIC_NOT_CONNECTED)
BASIC(sceNpBasicGetFriendListEntry, !A(1), NP_ID_NOT_FOUND)
BASIC(sceNpBasicGetFriendPresenceByNpId, !A(0) || !A(1), NP_ID_NOT_FOUND)
BASIC(sceNpBasicGetMessageEntryCount, !A(1), NP_ID_NOT_FOUND)
BASIC(sceNpBasicMarkMessageAsUsed, false, BASIC_INVALID_DATA_ID)

LIB(sceNpCustomMenuRegisterActions) { NpLock l; return np_on ? (u64)OK : NP_NOT_INITIALIZED; }      // entries for the menu of a friend, which nobody opens here
LIB(sceNpCustomMenuActionSetActivation) { NpLock l; return np_on ? (u64)OK : NP_NOT_INITIALIZED; }

// ---- signaling: ways to the PCs of other players. Without a sign-in there is no name to make a context with; the game gets the same answer as for the name
LIB(sceNpSignalingCreateCtx) { NpLock l; return np_on ? NP_OFFLINE : NP_NOT_INITIALIZED; }      // (own name, callback, its argument, context*)
#define NO_SIGNALING(name) LIB(name) { NpLock l; return np_on ? NP_ID_NOT_FOUND : NP_NOT_INITIALIZED; }      // there is no such context
NO_SIGNALING(sceNpSignalingDestroyCtx)
NO_SIGNALING(sceNpSignalingActivateConnection)
NO_SIGNALING(sceNpSignalingDeactivateConnection)
NO_SIGNALING(sceNpSignalingTerminateConnection)
NO_SIGNALING(sceNpSignalingGetConnectionStatus)
NO_SIGNALING(sceNpSignalingGetConnectionInfo)

// ---- clans: the library starts and gives out requests, and each one is refused: nobody is signed in. The numbers of its errors are from memory
static bool clans_on; static u32 clan_requests;                       // a bit for each request that is open, numbers from 1 on
constexpr u64 CLANS_ALREADY = 0xFFFFFFFF80022701ull, CLANS_NOT_INITIALIZED = 0xFFFFFFFF80022702ull, CLANS_EXCEEDS_MAX = 0xFFFFFFFF80022705ull, CLANS_INVALID_ARGUMENT = 0xFFFFFFFF80022707ull;
LIB(sceNpClansInit) { NpLock l; if (!np_on) return NP_NOT_INITIALIZED; if (clans_on) return CLANS_ALREADY; clans_on = true; clan_requests = 0; return OK; }
LIB(sceNpClansTerm) { NpLock l; if (!clans_on) return CLANS_NOT_INITIALIZED; clans_on = false; return OK; }
LIB(sceNpClansCreateRequest) { NpLock l; if (!clans_on) return CLANS_NOT_INITIALIZED; if (!A(0)) return CLANS_INVALID_ARGUMENT; for (u32 i = 0; i < 32; i++) if (!(clan_requests >> i & 1)) { clan_requests |= 1u << i; st32(m + A(0), i + 1); return OK; } return CLANS_EXCEEDS_MAX; }
static bool clan_request(u32 n) { return n && n <= 32 && clan_requests >> (n - 1) & 1; }
LIB(sceNpClansDestroyRequest) { NpLock l; if (!clans_on) return CLANS_NOT_INITIALIZED; if (!clan_request(A(0))) return CLANS_INVALID_ARGUMENT; clan_requests &= ~(1u << (A(0) - 1)); return OK; }
static u64 clan_ask(u32 n) { NpLock l; return !clans_on ? CLANS_NOT_INITIALIZED : !clan_request(n) ? CLANS_INVALID_ARGUMENT : NP_OFFLINE; }
LIB(sceNpClansUpdateClanInfo) { return clan_ask(A(0)); }
LIB(sceNpClansSearchByProfile) { return clan_ask(A(0)); }
LIB(sceNpClansSearchByName) { return clan_ask(A(0)); }
LIB(sceNpClansSendInvitation) { return clan_ask(A(0)); }
LIB(sceNpClansSendInvitationResponse) { return clan_ask(A(0)); }
LIB(sceNpClansCancelInvitation) { return clan_ask(A(0)); }
LIB(sceNpClansSendMembershipRequest) { return clan_ask(A(0)); }
LIB(sceNpClansSendMembershipResponse) { return clan_ask(A(0)); }
LIB(sceNpClansCancelMembershipRequest) { return clan_ask(A(0)); }
LIB(sceNpClansDisbandClan) { return clan_ask(A(0)); }
LIB(sceNpClansLeaveClan) { return clan_ask(A(0)); }
LIB(sceNpClansKickMember) { return clan_ask(A(0)); }
LIB(sceNpClansChangeMemberRole) { return clan_ask(A(0)); }
LIB(sceNpClansCreateClan) { return clan_ask(A(0)); }
LIB(sceNpClansGetClanInfo) { return clan_ask(A(0)); }
LIB(sceNpClansGetClanList) { return clan_ask(A(0)); }
LIB(sceNpClansGetMemberList) { return clan_ask(A(0)); }
LIB(sceNpClansUpdateMemberInfo) { return clan_ask(A(0)); }
LIB(sceNpClansUpdateAutoAcceptStatus) { return clan_ask(A(0)); }

// ---- score, lookup and title user storage: three libraries of one pattern. A title context holds transactions; a transaction runs one request, which is polled.
// The contexts are real, a request is refused when it starts. So no transaction ever has something to wait for: a poll says "finished" with that error.
struct Community {
    static const u32 TITLE = 1, TRANSACTION = 0x101; bool on = false; u32 titles = 0, transactions = 0;   // numbers from these on, one bit for each that is open
    static u64 open(u32& set, u32 base) { for (u32 i = 0; i < 32; i++) if (!(set >> i & 1)) { set |= 1u << i; return base + i; } return COMMUNITY_TOO_MANY_OBJECTS; }
    static bool has(u32 set, u32 base, u32 id) { return id >= base && id - base < 32 && set >> (id - base) & 1; }
    u64 init() { NpLock l; if (on) return COMMUNITY_ALREADY_INITIALIZED; if (!np_on) return NP_NOT_INITIALIZED; on = true; return OK; }
    u64 term() { NpLock l; if (!on) return COMMUNITY_NOT_INITIALIZED; on = false; titles = transactions = 0; return OK; }
    u64 open_title(u32 id, u32 key, u32 player) { NpLock l; if (!on) return COMMUNITY_NOT_INITIALIZED; if (!id || !key || !player) return COMMUNITY_INSUFFICIENT_ARGUMENT; return open(titles, TITLE); }
    u64 close_title(u32 id) { NpLock l; if (!on) return COMMUNITY_NOT_INITIALIZED; if (!has(titles, TITLE, id)) return COMMUNITY_INVALID_ID; titles &= ~(1u << (id - TITLE)); return OK; }
    u64 open_transaction(u32 title) { NpLock l; if (!on) return COMMUNITY_NOT_INITIALIZED; if (!has(titles, TITLE, title)) return COMMUNITY_INVALID_ID; return open(transactions, TRANSACTION); }
    u64 close_transaction(u32 id) { NpLock l; if (!on) return COMMUNITY_NOT_INITIALIZED; if (!has(transactions, TRANSACTION, id)) return COMMUNITY_INVALID_ID; transactions &= ~(1u << (id - TRANSACTION)); return OK; }
    u64 poll(u32 id, u32 result) { NpLock l; if (!on) return COMMUNITY_NOT_INITIALIZED; if (!has(transactions, TRANSACTION, id)) return COMMUNITY_INVALID_ID; if (result) st32(g + result, (u32)COMMUNITY_INVALID_ONLINE_ID); return OK; }
    u64 abort(u32 id) { NpLock l; return !on ? COMMUNITY_NOT_INITIALIZED : has(transactions, TRANSACTION, id) ? (u64)OK : COMMUNITY_INVALID_ID; }
    u64 request() { NpLock l; return on ? COMMUNITY_INVALID_ONLINE_ID : COMMUNITY_NOT_INITIALIZED; }
};
static Community score, lookup, storage;
#define COMMUNITY(library, x) \
    LIB(library##Init) { return x.init(); } LIB(library##Term) { return x.term(); } LIB(library##CreateTitleCtx) { return x.open_title(A(0), A(1), A(2)); } LIB(library##DestroyTitleCtx) { return x.close_title(A(0)); } \
    LIB(library##CreateTransactionCtx) { return x.open_transaction(A(0)); } LIB(library##DestroyTransactionCtx) { return x.close_transaction(A(0)); } LIB(library##PollAsync) { return x.poll(A(0), A(1)); }
COMMUNITY(sceNpScore, score)
COMMUNITY(sceNpTus, storage)
LIB(sceNpLookupInit) { return lookup.init(); }
LIB(sceNpLookupTerm) { return lookup.term(); }
LIB(sceNpLookupCreateTitleCtx) { return lookup.open_title(A(0), A(0), A(1)); }   // no signing key here: (communication id, player)
LIB(sceNpLookupDestroyTitleCtx) { return lookup.close_title(A(0)); }
LIB(sceNpLookupCreateTransactionCtx) { return lookup.open_transaction(A(0)); }
LIB(sceNpLookupDestroyTransactionCtx) { return lookup.close_transaction(A(0)); }
LIB(sceNpLookupAbortTransaction) { return lookup.abort(A(0)); }
LIB(sceNpLookupUserProfileAsync) { return lookup.request(); }
LIB(sceNpLookupPollAsync) { return lookup.poll(A(0), A(1)); }
LIB(sceNpScoreAbortTransaction) { return score.abort(A(0)); }
#define REQUEST(name, x) LIB(name) { return x.request(); }
REQUEST(sceNpScoreRecordScoreAsync, score) REQUEST(sceNpScoreGetRankingByNpIdAsync, score) REQUEST(sceNpScoreGetRankingByRangeAsync, score)
REQUEST(sceNpLookupNpId, lookup) REQUEST(sceNpLookupNpIdAsync, lookup) REQUEST(sceNpLookupUserProfile, lookup) REQUEST(sceNpLookupTitleSmallStorageAsync, lookup)
REQUEST(sceNpTusSetMultiSlotVariableAsync, storage) REQUEST(sceNpTusSetMultiSlotVariableVUserAsync, storage) REQUEST(sceNpTusGetMultiSlotVariableAsync, storage) REQUEST(sceNpTusGetMultiSlotVariableVUserAsync, storage)
REQUEST(sceNpTusDeleteMultiSlotVariableAsync, storage) REQUEST(sceNpTusDeleteMultiSlotVariableVUserAsync, storage) REQUEST(sceNpTusSetDataAsync, storage) REQUEST(sceNpTusSetDataVUserAsync, storage)
REQUEST(sceNpTusGetDataAsync, storage) REQUEST(sceNpTusGetDataVUserAsync, storage) REQUEST(sceNpTusDeleteMultiSlotDataAsync, storage) REQUEST(sceNpTusDeleteMultiSlotDataVUserAsync, storage)
REQUEST(sceNpTusGetMultiSlotDataStatusAsync, storage) REQUEST(sceNpTusGetMultiSlotDataStatusVUserAsync, storage) REQUEST(sceNpLookupAvatarImageAsync, lookup)

// ---- the shop: a context needs an account, so none exists and nothing can be bought or browsed
static bool commerce_on;
LIB(sceNpCommerce2Init) { NpLock l; if (commerce_on) return COMMERCE_ALREADY_INITIALIZED; if (!np_on) return NP_NOT_INITIALIZED; commerce_on = true; return OK; }
LIB(sceNpCommerce2Term) { NpLock l; commerce_on = false; return OK; }
#define COMMERCE(name, bad_argument, answer) LIB(name) { NpLock l; if (!commerce_on) return COMMERCE_NOT_INITIALIZED; if (bad_argument) return COMMERCE_INVALID_ARGUMENT; return answer; }
COMMERCE(sceNpCommerce2CreateCtx, !A(1) || !A(4), A(0) > 2 ? COMMERCE_UNSUPPORTED_VERSION : NP_OFFLINE)   // (version, player, callback, argument, context*)
COMMERCE(sceNpCommerce2DestroyCtx, false, COMMERCE_CTX_NOT_FOUND)
COMMERCE(sceNpCommerce2DoProductBrowseStartAsync, !A(1), COMMERCE_CTX_NOT_FOUND)
COMMERCE(sceNpCommerce2DoProductBrowseFinishAsync, false, COMMERCE_CTX_NOT_FOUND)
COMMERCE(sceNpCommerce2DoProductCodeStartAsync, !A(2), COMMERCE_CTX_NOT_FOUND)
COMMERCE(sceNpCommerce2DoProductCodeFinishAsync, false, COMMERCE_CTX_NOT_FOUND)
COMMERCE(sceNpCommerce2ExecuteStoreBrowse, false, NP_OFFLINE)
COMMERCE(sceNpCommerce2SetBGDLAvailability, false, OK)                // downloads in the background may run: there are none
// The shop of the first firmwares: no context, so nothing of it can be asked for
LIB(sceNpCommerceCreateCtx) { return COMMERCE_NOT_INITIALIZED; }        // (version, player, callback, argument, context*): the context stays as it was
LIB(sceNpCommerceDestroyCtx) { return OK; }
LIB(sceNpCommerceSetDataFlagStart) { return COMMERCE_NOT_INITIALIZED; }
LIB(sceNpCommerceSetDataFlagFinish) { return OK; }

// ---- tools
// Two players are the same if name, region and platform are; an empty platform means the PS3. SceNpId: name[16], 0, -[3], region[4], platform[4], -[8]
static bool same_player(const u8* a, const u8* b) {
    static const u8 ps3[4] = { 'p', 's', '3', 0 }; const u8 *pa = a[24] ? a + 24 : ps3, *pb = b[24] ? b + 24 : ps3; return !strncmp((const char*)a, (const char*)b, 16) && !memcmp(a + 20, b + 20, 4) && !memcmp(pa, pb, 4);
}
LIB(sceNpUtilCmpNpId) { return !A(0) || !A(1) ? UTIL_INVALID_ARGUMENT : same_player(m + A(0), m + A(1)) ? (u64)OK : UTIL_NOT_MATCH; }
static bool bandwidth_on;                                             // the test of the line is over as soon as it starts, without a line
LIB(sceNpUtilBandwidthTestInitStart) { NpLock l; if (bandwidth_on) return NP_ALREADY_INITIALIZED; bandwidth_on = true; return OK; }
LIB(sceNpUtilBandwidthTestGetStatus) { NpLock l; return bandwidth_on ? 2 : NP_NOT_INITIALIZED; }   // finished
LIB(sceNpUtilBandwidthTestShutdown) { NpLock l; if (!bandwidth_on) return NP_NOT_INITIALIZED; bandwidth_on = false; if (u32 r = A(0)) { memset(m + r, 0, 24); st32(m + r + 16, (u32)NP_OFFLINE); } return OK; }   // { up, down (f64, bits per second), result, - }
LIB(sceNpEulaShowCurrentEula) { return !A(0) || !A(3) ? EULA_INVALID_ARGUMENT : NP_OFFLINE; }      // the same arguments, taken from the one below, not checked: the text is on the server too
LIB(sceNpEulaAbort) { return EULA_NOT_INITIALIZED; }                    // nothing of the two is ever under way
LIB(sceNpEulaCheckEulaStatus) { return !A(0) || !A(3) ? EULA_INVALID_ARGUMENT : NP_OFFLINE; }   // (communication id, version, options, callback, argument): an account's agreements are on the server

// ---- protected files. The licence is written in the open part of the file: free ones (the update's drmcheck.edat is one) need nothing else, bought ones need a licence file of
// the account that bought them (.rap). The port has no keys: what the player's RPCS3 has unlocked with it (brought.cpp) is available, the rest is not. Whether the caller's key fits is not checked: that takes a secret of the console.
struct HostFile { FILE* f; ~HostFile() { if (f) fclose(f); } bool read(u64 at, void* to, size_t n) { return !_fseeki64(f, (s64)at, SEEK_SET) && fread(to, 1, n, f) == n; } };
static bool find_licence(HostFile& f, u8* npd) {                      // the "NPD" block: at the start of data files, among the control blocks of programs
    if (!f.read(0, npd, 0x80)) return false; if (!memcmp(npd, "NPD", 4)) return true; if (memcmp(npd, "SCE", 4)) return false;
    u64 at = ld64(npd + 0x58), end = at + ld64(npd + 0x60); while (at < end) { u8 h[16]; if (!f.read(at, h, 16)) return false; u32 size = (u32)ld32(h + 4); if (ld32(h) == 3) return f.read(at + 16, npd, 0x80) && !memcmp(npd, "NPD", 4); if (size < 16) return false; at += size; } return false;
}
static u64 drm_available(u32 path) {
    if (!path) return DRM_INVALID_PARAM; std::string name = string_at(path); std::wstring w; if (u64 r = host_path(name, false, w)) return r; DWORD a = GetFileAttributesW(w.c_str()); if (a == INVALID_FILE_ATTRIBUTES) return ENOENT_; if (a & FILE_ATTRIBUTE_DIRECTORY) return EISDIR_;
    HostFile f{ _wfopen(w.c_str(), L"rb") }; if (!f.f) return EACCES_; u8 npd[0x80]; if (!find_licence(f, npd)) { log("licence of %s: not a protected file", name.c_str()); return DRM_FORMAT; }
    u32 version = (u32)ld32(npd + 4), licence = (u32)ld32(npd + 8); if (version > 4) return DRM_UNKNOWN_VERSION; if (licence < 1 || licence > 3) return DRM_FORMAT;   // 1 = asks the server, 2 = bought once, 3 = free
    if (ld64(npd + 0x70) || ld64(npd + 0x78)) stop("%s: its licence is limited in time, which is not written yet", name.c_str());
    log("licence of %s: %s", name.c_str(), licence == 3 ? "free" : unlocked(name, w) ? "bought, and unlocked" : "has to be bought, there is none here"); return licence == 3 || unlocked(name, w) ? (u64)OK : DRM_LICENSE_NOT_FOUND;
}
LIB(sceNpDrmIsAvailable) { return drm_available(A(1)); }              // (key*, path); the second one returns sooner on the console
LIB(sceNpDrmIsAvailable2) { return drm_available(A(1)); }

// ---- modules that the game loads itself. There is one, PsnEula.ppu.sprx: it asks whether the player has accepted the terms of use. It is so small that it is written here again.
LIB(cellSysmoduleLoadModuleEx) { static Native* f = find_library("cellSysmoduleLoadModule"); return f(c, m); }   // the further arguments say where the module may put itself
LIB(cellSysmoduleUnloadModuleEx) { static Native* f = find_library("cellSysmoduleUnloadModule"); return f(c, m); }
static const u32 PRX_ID = 0x23000100; static const u64 PRX_UNKNOWN = 0xFFFFFFFF8001112Eull, PRX_ALREADY_STARTED = 0xFFFFFFFF80011133ull, PRX_NOT_STARTED = 0xFFFFFFFF80011134ull, PRX_ALREADY_STOPPED = 0xFFFFFFFF80011135ull, PRX_NOT_REMOVABLE = 0xFFFFFFFF80011138ull, PRX_IS_REGISTERED = 0xFFFFFFFF80011910ull;
static struct { enum { NONE, LOADED, STARTED, STOPPED } state; std::string path; s32 check; } eula;   // `check`: the module's own state, 0 = nothing asked, -1 = failed
static u64 prx_load(u32 path) {
    if (!path) return EFAULT_; std::string name = string_at(path); std::wstring w; if (u64 r = host_path(name, false, w)) return r; if (GetFileAttributesW(w.c_str()) == INVALID_FILE_ATTRIBUTES) return ENOENT_;
    const char* last = strrchr(name.c_str(), '/'); if (_stricmp(last ? last + 1 : name.c_str(), "PsnEula.ppu.sprx")) stop("the game wants to load the module %s, which is not translated", name.c_str());
    NpLock l; if (eula.state) return PRX_IS_REGISTERED; eula = { eula.LOADED, name, 0 }; log("module %s loaded", name.c_str()); return PRX_ID;
}
LIB(sys_prx_load_module) { return prx_load(A(0)); }
LIB(sys_prx_load_module_on_memcontainer) { return prx_load(A(0)); }
LIB(sys_prx_load_module_by_fd) { stop("the game loads a module from an open file (%u), which is not written: the only module it has is loaded by its path", A(0)); }
LIB(sys_prx_load_module_on_memcontainer_by_fd) { stop("the game loads a module from an open file (%u), which is not written: the only module it has is loaded by its path", A(0)); }
LIB(sys_prx_start_module) { if (!A(3)) return EINVAL_; NpLock l; if (A(0) != PRX_ID || !eula.state) return PRX_UNKNOWN; if (eula.state != eula.LOADED) return PRX_ALREADY_STARTED; eula.state = eula.STARTED; st32(m + A(3), 0); return OK; }   // (module, arguments, data, result*, flags, options)
LIB(sys_prx_stop_module) { if (!A(3)) return EINVAL_; NpLock l; if (A(0) != PRX_ID || !eula.state) return PRX_UNKNOWN; if (eula.state != eula.STARTED) return eula.state == eula.LOADED ? PRX_NOT_STARTED : PRX_ALREADY_STOPPED; eula.state = eula.STOPPED; st32(m + A(3), 0); return OK; }
LIB(sys_prx_unload_module) { NpLock l; if (A(0) != PRX_ID || !eula.state) return PRX_UNKNOWN; if (eula.state == eula.STARTED) return PRX_NOT_REMOVABLE; eula.state = eula.NONE; return OK; }
LIB(sys_prx_get_module_list) {                                        // (flags, { size, room, count, numbers* }): the modules that the game has loaded
    u32 p = A(1); if (!p || !ld32(m + p + 16)) return EINVAL_; NpLock l; u32 n = eula.state && ld32(m + p + 8) ? 1 : 0; if (n) st32(m + ld32(m + p + 16), PRX_ID); st32(m + p + 12, n); return OK;
}
LIB(sys_prx_get_module_info) {                                        // (module, flags, { size, name[30], version[2], attributes, start, stop, segments, path*, its size, segment list*, its size })
    u32 p = A(2); if (!p || ld64(m + p) < 0x48) return EINVAL_; NpLock l; if (A(0) != PRX_ID || !eula.state) return PRX_UNKNOWN;
    memset(m + p + 8, 0, 48); strcpy(text(m, p + 8), "PsnEula"); st32(m + p + 0x44, 0);   // no entry points and no segments: the code is not in the game's memory
    if (u32 to = (u32)ld32(m + p + 0x38), room = (u32)ld32(m + p + 0x3C); to && room) snprintf(text(m, to), room, "%s", eula.path.c_str()); return OK;
}
LIB(sys_prx_exitspawn_with_level) { return OK; }                      // stops the modules before the program hands over to another; the next call ends this process
// The module's two functions. On the console it loads the agreement library, calls sceNpEulaCheckEulaStatus and is in state 1 until that has called back; an error there is state -1 at once.
static void need_eula() { if (eula.state != eula.STARTED) stop("the game calls PsnEula.ppu.sprx, which is not running"); }
LIB(nid_6A98182E) { NpLock l; need_eula(); log("the terms of use of the online game cannot be checked without a sign-in"); eula.check = -1; return ~0ull; }   // (version*, title id): starts the check
LIB(nid_E26BB117) { NpLock l; need_eula(); return (u64)(s64)eula.check; }   // (version*): how far it is
}
