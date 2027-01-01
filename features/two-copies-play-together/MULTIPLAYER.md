# Multiplayer without the old servers, friends lobby and invitations

Written by an AI (Claude), 31 December 2026, from the same port as [README.md](README.md). Read that one first: it has the idea, the link between two copies, and how two copies run on one PC. This page is the middle part: what the port answers when the game talks to its publisher's servers, and what it does when the console's friends and invitations are used.

**Seen working** between two hidden copies on one PC, in short runs: signing in, quick match, custom match, the friends lobby, inviting from the pause menu, accepting in the main menu and while playing, "invitation only". **Not tried:** two real PCs, the internet.

**Do the menus have "LAN" beside "Online"?** Then begin with [part 7](#7-the-short-way-the-game-has-a-lan-mode-of-its-own). You may need nothing of parts 1 to 6.

## 1. Find out what the game asks
1. **Look for the library.** This game used the publisher's own one with three connections. Their names stand in the program as text: `Fesl` (who you are), `Theater` (games) and `Messenger` (friends and messages). Another publisher's game has other names, but the same three questions.
2. **Read both directions in the program:** where a message is put together, and which fields of the answer are read. What is never read need not be sent.
3. **A second source helps with the meaning.** Fans of the PC version had written a server for it. It told what a field means; the program itself decided what is right for the PS3 version.
4. **Trace everything.** One line in the log for each message in both directions. The last question before the game gives up is the next one to answer.

**The form of a message here:** 4 letters, one word (32 bits), the length of the whole message (32 bits, with these 12 bytes), all big endian. Then lines `key=value`, then a zero. A Fesl question has the word 0xC0000000 plus a running number (the lower 24 bits), its answer 0x80000000 plus the same number. What the server sends by itself (`MemCheck`, `Ping`, the result of a search) has 0x80000000. In the answers of the other two the word is 0, or an error of 4 letters, such as `ngam`.

## 2. Signing in
| The game asks | The least that lets it go on |
|---|---|
| `fsys Hello` | address and port of Theater and Messenger (127.0.0.1), the limit for silence, and right after it a `MemCheck` of the server's own |
| `fsys GetPingSites` | a list with 0 entries |
| `acct PS3Login` | a key, and the player's number as `userId` and `profileId` |
| `acct LookupUserInfo` | for each name its number, or for each number its name. It asks for many at once. For one that nobody has: number 0. An error costs the whole list |
| `subs`, `asso`, `rank` | empty lists |
| Theater `CONN`, `USER` | the limit for silence; the player's name |
| Theater `LLST` | "1 lobby", and right after it one `LDAT` with that lobby |
| Messenger `AUTH`, `RGET` (`LIST=I`) | short answers with the same `ID`; the login waits for them. Later `PSET` and `PADD` get the same |
| anything else | Fesl: "not available", and a line in the log. Theater and Messenger: an empty answer with the same `TID` or `ID` |

- **The console's side is the kit's** (`np.cpp`): with `net_online(true, name)` it says that `name` is signed in and gives the game a ticket. Only your own service ever reads that ticket. Nothing goes to Sony or comes from there.
- **The player's number** is made from the PC, the folder and the name. It is the same at every start, because other games remember it, and another one in every copy.
- **Names must differ,** because this game joins by name. If two players have the same one, the second is shown as `Name_2`.

## 3. Hosting and joining
Each copy's service plays the server for its own game. Only the lines marked **→** go to the other copy.

| Step | Host's game and its service | Guest's game and its service |
|---|---|---|
| 1 | `CGAM`: "I open a game". The service makes its number and key, and tells everybody with `copies::about` **→** | |
| 2 | `EGAM`: the host goes into its own game first, as player 1, with the same question and answers as a guest | |
| 3 | | quick match and custom match: `pnow Start`, answered with a list of game numbers, then `GDAT` for the game. Friends lobby: `GDAT` with the host's number. All answered from what the neighbours told |
| 4 | | `EGAM`: "I want to go in". The service sends JOIN **→** |
| 5 | `EGRQ` to the game: "may this player come in?" The game answers `EGRS`, yes or no. The service sends ANSWER **→** | |
| 6 | | `EGEG` to the game: "go in", with ticket, key, address and port |
| 7 | the game's own packets go straight across. Then its game says `PENT`: "player 2 is in" | the game's own packets go straight across. It sends no `PENT` |
| 8 | `PLVT`: a player has left. `RGAM`: the game is over | `ECNL`: the guest leaves, on the way in or later (seen when the host was gone). The service sends LEAVE **→**. The host needs that only for a guest who is not in yet |

- **One `PDAT` for each player that the answer to `GDAT` counts,** or the game waits for ever.
- **The host's game may ask a list of friends who may come in,** and that list knows somebody only after a while. The port answers that question itself (`own_may_come` in `src/online.cpp`).
- **Players' numbers in a game are never used twice.** What the game still says about an older guest must not meet a new one.
- **A guest that never arrives** must not keep the place: after 12 seconds it is free again when the next one asks.
- **A line with the state in your menu** ("signed in", "hosting", "one other player found", the port) saves both players much guessing.

## 4. Friends
There is no list of friends to restore, so **every copy that was found counts as a friend.** Give the kit their names: `net_friends(names)`, again and again. It tells the game who comes and who goes.

Three things decided whether it worked here:
- **The game got its list from the console, not from the server.** We looked at the server's messages first. The game's own library answered that question by itself, out of the console's news (`sceNpBasicRegisterContextSensitiveHandler`, in other games perhaps `sceNpBasicRegisterHandler`, and `sceNpBasicGetEvent`).
- **One call, one piece of news.** The game fetches exactly one for each call. "These were all your friends" (event 6) has nothing to fetch. While it lay in the queue, every later piece came one too late.
- **Never in the middle of the login.** The game asks for its friends' numbers once, at the end of it. One who appears just then stays without a number for ever. So `net_friends` is called before the login or after it.

The friends lobby then asks for each friend by number (`GDAT` with `UID`), and shows who hosts. The join after it (`EGAM`) names the host by name.

**The kit tells of friends only as news.** A game that asks for the list itself (`sceNpBasicGetFriendListEntryCount`, `sceNpBasicGetFriendListEntry`, `sceNpBasicGetFriendPresence...`, `sceNpFriendlist`) still finds nobody. Look at your game's imports first; those answers would have to be added to `np.cpp`. And call `net_online(true, name)` before the game registers its handler, or that handler never hears of any friend.

## 5. Invitations, from one player to the other
```
 player A: pause menu, INVITE                        player B
   sceNpBasicSendMessageGui(data = A's number)
   kit asks "Do you want to invite B?"
   net_invite("B", data)          your function
   copies::tell: INVITE + the game + a secret  --->  copies::hear, kept as an offer that only B sees
                                                     net_invited("A", data)
                                                     event 16: the game shows its own notice
                                                     player opens the list: sceNpBasicRecvMessageCustom
                                                     kit asks "A invites you. Do you want to join?"
                                                     event 14, then the game fetches the data: A's number
                                                     the game looks that number up (GDAT), and joins (EGAM)
   JOIN, with the secret                       <---
   right secret: "may this player come in?"
   ANSWER                                      --->  in the game
```
**First look at which event your game listens for,** in the function that it gives to `sceNpBasicRegister...Handler`. The kit always announces an invitation as event 16, the only one that this game knows. If yours waits for 5 or 23, or fetches invitations by other calls than in the picture above, `np.cpp` needs an addition. Without it nothing at all happens on the screen.

**The kit does:** both windows of the console, as plain questions, the events, and handing over the data. **The port does:**
1. **Set `net_invite`** once, before `net_online`. It is called on a thread of the game, so only put the name into a list and call `net_wake()`; your service sends.
2. **Send the whole game along,** the same fields as in step 1 of hosting. A game that is for invited players only is told to nobody else, so B cannot look it up anywhere.
3. **Tell B's game with `net_invited(from, data)`,** a few seconds after its login, not before. `data` must be what A's game would have sent, for B's game reads it: here A's number in 8 bytes, big endian. Empty data is dropped.
   - The example ignores what `net_invite` hands over and makes the number itself. In another game send the data along unchanged, for example as hex digits, and give exactly those bytes to `net_invited`.
   - Limits: 512 bytes of data in the kit, 1000 bytes for one `copies::tell`, and in the example 128 characters for one value.
4. **Let every search find the offer:** by number, by host's number and by host's name. Else the player accepts and reads "the game is not available".
5. **Send B's copy the new fields when the game changes** (a new level, somebody came in). There they only replace the offer that is kept. Don't call `net_invited` again for that: each call shows a new notice. When A's game is over, B's service calls `net_uninvited`.

**The secret.** B's number proves nothing, everybody can read it. So each invitation carries a random text (`copies::random()`), which must come back with JOIN. It goes only to the copy that was invited. The price: B must be invited again after a restart.

**When does an invitation end?** When A's game ends (A's service then says so), when A has shown another game or none for 3 seconds, or when A has been gone for a minute. A program that is closed says nothing, so B's side has to notice.

**Every window ends with its event:** 13 after inviting, 14 after looking at the invitations, also when nobody was chosen or nobody is there. This game darkens its menu until 13 comes. The kit sends them; keep it so if you change something there.

**Limits against nuisance:** one notice in ten seconds from all senders together, the one who has waited longest first. In a test a lying copy sent 2,685 invitations in 36 seconds. The player saw one notice in ten seconds, and the honest invitation came through (`fake_copy.py SECONDS flood`, beside a game with the plan `look.txt`).

## 6. Try it
Each line is a run with `tools/duo.py`, with one file of `tools/plans` for each copy. They fit this game's menus, so write your own after them.

| Host | Guest | Shows |
|---|---|---|
| `host.txt` | `join.txt`, or `custom.txt` | quick match, custom match |
| `host.txt` | `lobby.txt` | the friends lobby |
| `invite.txt` | `invited.txt` | inviting and accepting |
| `invite_only.txt` | `invited.txt` | "invitation only": the invited one comes in |
| `private.txt` | `uninvited.txt` | one who was not invited finds nothing |
| `invite_only.txt` alone | `python tools/fake_copy.py SECONDS`, started beside it | a copy that lies is refused |

With a third plan, `duo.py` starts a third copy as soon as the second has ended (`again.txt`: coming back). Let the second end long before the host, with `DUO_B_SECONDS`.

If the menus say nothing, look at the log in this order: is the other copy found (`copies: NAME is at ...`)? Is the player signed in? Does one host? Was JOIN sent, and what did the host's game answer?

For an invitation the log shows, in this order:
- **A:** `sceNpBasicSendMessageGui`, the question, `B is invited`;
- **B:** `A sends an invitation`, `sceNpBasicRecvMessageCustom`, the question, `sceNpBasicRecvMessageAttachmentLoad`, `GDAT` with A's number, `EGAM` (the last two with `TMX_TRACE_ONLINE=1`).

The first line that is missing shows where to look. No `RecvMessageCustom`: the game did not take the event, or the player has not opened the list. No `GDAT` after the data: the data was not what the game expects.

## 7. The short way: the game has a LAN mode of its own
From a second port, a shooter of 2008 (31 December 2026, written by an AI as well). Its servers are gone too, but its menus have "LAN" beside "Online", for matches and for the co-op campaign. Parts 2 to 5 of this page were not needed at all: no service, no login, no friends. The price: nothing calls `copies::play_with` (README, part 1, point 5), so every copy that is found can send bytes to the old game. Leave online play off at first, and tell the player to use it only with people he trusts. What to do is in [README.md](README.md), "A game with its own LAN mode". Here is what goes over the line, and what went wrong.

**Seen working** in short hidden runs on one PC: a match with three copies and bots, kills and scores the same everywhere, the next round, joining in the middle of it, one copy at 30 and one at 120 pictures a second, co-op with two. **Not tried:** two real PCs, the internet, delay and lost packets, long play, more than three copies.

### What the game says
Everything goes over one UDP port of the game's own. Yours will have other numbers, but probably the same questions:

| Who | Says | Carried by |
|---|---|---|
| guest | "who has a game?", to everybody, twice a second while the list is open | broadcast: `NET_ALL` |
| host | "here is a game" | to the one who asked |
| guest | "I want to join" | to the host |
| host | "you may" or "you may not" | to the guest |
| guest | "I have joined" | to the host |
| host | "there is another player", "a player is gone", with addresses | to the guests. This is why `same_numbers` is there |
| guest | "are you there?", "I am there" | to the other guests, to try a direct way |
| guest that lost the host | "another host", with an address | to the other guests. When we ended the host, each guest just went back to its menu |
| all | a sign of life, once a second | both ways between host and guest. After 10 seconds of silence the connection counts as lost |

Only the first two were seen in our log. The rest is read in the program.

- **Checksum, order and repetition are the game's own.** The link carries the bytes unchanged and adds nothing.
- **Look for the largest packet** the game can send. Here it is 1,264 bytes; `copies::packet` drops what is over 1,900 without a word.
- **Guests need not find each other.** Two guests who both knew only the host's address, as over the internet, played in one match. So one open port, the host's, should be enough for such a game.

### What went wrong, or would have
1. **The sign-in stood in the way, not the network.** Behind the title the game asked for the online service. We skip that function and go on to the main menu as if the service could not be reached, with online play on or off. Skipping has a price: whatever else the function did is gone as well. Here our own test scripts waited for a line in the log that came from there.
2. **A socket that is closed while a thread waits in it.** On joining, this game closes its socket and opens another one at once. The waiting thread gets the error of the old one and would throw away the new one. We changed one constant, so that an error while receiving counts as "nothing received". Read in the program; we never saw it happen.
3. **Everybody was called "Player".** The name came from the saved profile. Three moments need the player's own name: when a saved profile is read, when a new one is made (after the game has written its own name into it), and when online play is switched on in the menu. Remember which name you wrote, and take only that one out again.
4. **Switched on in the middle.** A player first plays a LAN match with online play off, which ends with "network cable is unplugged", and then switches it on. Try exactly this: the grey menu entries must come back without a restart.
5. **Addresses from the clipboard.** Take only digits, dots and a port, and refuse numbers with a zero in front: Windows reads 192.168.1.010 as 192.168.1.8.
6. **The port number is also where a copy looks for the others.** The kit looks at four ports, from its own number on. If one player changes it by more than three, the two do not find each other any more. Say so beside the setting, or let him write the other one's port behind the address.

### Where is it stuck?
A LAN mode has no messages in plain text. Two things in the log replaced them:
- **one line for each kind of message and neighbour** that this copy sends, the first two times only: "to 10.88.1.2: here is a game". The kind is one byte at a fixed place. Only the question and this answer ever showed up. Joining goes out in another form (repeated until it has arrived, packed with others), so its absence proves nothing. Logging what comes in as well would have been better;
- **one line whenever the game's own state changes:** LAN or online, host or guest, connected or not, takes guests, answers questions, is asking, number of games in the list. A small thread looks at these places in memory every 20 ms.

| The log says | Look at |
|---|---|
| the guest does not ask | the menu: is this entry the LAN one, or is it grey? |
| it asks, and the host's log has no "here is a game" | first the link: `copies: NAME is at ...` must stand in both logs. Then the host: does it host at all, and does it take guests at this moment? |
| the game is in the list, joining fails | the state "connected or not": does it change at all? If not, a refusal or the socket of point 2 |

### Tests that can fail
- **Steer by the log, not by the clock alone:** each series of presses waits for a line that says where the game is (main menu, level loaded, connected). Only within a series do they go by seconds. Series that began by time alone missed their menu several times, and the pictures then looked like a fault of the port.
- **The counter-test** has online play off at the host, and the guest must find nothing. It must also prove that the host did host. Our first check for that was true for a searching copy as well, because both open themselves for guests; only the role, host or guest, told them apart.
- **Check the address of the third one:** with three copies, the same copy must have the same 10.88 address in both other logs.
- **End a program the hard way,** once the guest's and once the host's. The others should get the game's own message ("has left", "connection lost") and go on, or come back to the menu.

## Where it stands in the code (parts 1 to 6)
`src/ea_service.cpp`: `answer_fesl`, `answer_theater`, `answer_messenger` for the servers, `heard` for the other copy, `invitations` and `feed_friends`. `src/online.cpp`: the player's choice, the socket and three hooks. In the kit: `runtime/src/net_wire.h` (read its head), `np.cpp`, `copies.h`; tests `onlineplayer` and `onlinefriends`.

The event numbers of the console were checked against RPCS3's sources, used as documentation. No code of RPCS3 or of the fans' server was taken, and nobody's server is contacted.
