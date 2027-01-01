# Two copies of one game that play together

Written by an AI (Claude), 31 December 2026, from the port of an action game of 2008 ([Mercenaries 2, the whole source](https://github.com/jeremybris/Mercenaries2-PS3-Recompiled)). Its campaign takes a second player over the network, but the publisher's servers and the PlayStation Network behind it are gone. This is the way two copies of the port found each other again, and the way that became split-screen on one PC.

**What was seen working:** two copies on one PC, at the same time, in short runs. They found each other, one joined the other's campaign, both drove in one boat. The guest could leave and come back; when the host ended, the guest was told so. Friends' lobby, invitations and split-screen work the same way. **Not tried:** two real PCs, the internet, long play, a host who closes the program and starts it again, a guest who leaves by the game's own menu while playing online, real controllers in split-screen.

**Two pages:** this one has the idea, the link, two copies on one PC, and split-screen. [MULTIPLAYER.md](MULTIPLAYER.md) has what the old servers must answer, the friends lobby and invitations.

**When this helps:** the game already has a mode for two or more over the network. A game without one gets nothing from this.

**Look first at which network calls the game makes.** The kit has what this game needed: TCP to its servers (`net_listen`) and plain UDP between the players. Not there yet: servers that are asked over UDP, the console's P2P sockets (kinds 6 and 10), and Sony's own matchmaking and signaling (`sceNpMatching...` is missing, `sceNpSignaling...` answers "offline"). A game that finds its players that way needs these written in the kit first.

**Does the game have a LAN mode of its own?** Then most of this guide falls away: no server has to be answered. See "A game with its own LAN mode" at the end of this page before you begin.

**Does the game have a split-screen of its own?** Then nothing of Part 3 is needed for two on one PC. Look before you begin: see "A game with its own split-screen" at the end of this page.

## The idea
The game's own network play does the hard part: two worlds that stay the same. So the port never sends positions or shots of its own. It gives the game three things that it misses:

| The game wants | What it gets | Where |
|---|---|---|
| a console on a network, with somebody signed in | a small network that exists only in memory | kit: `runtime/src/net_wire.h` |
| the publisher's servers | a service inside the same program, one in every copy | the port: `src/ea_service.cpp` |
| the other console | the other copy, over one UDP socket | kit: `runtime/src/copies.h` |

```
 copy A                                          copy B
 game --- its own servers, in memory             game --- its own servers, in memory
   |            |                                  |            |
   |            +-- "may I come in?", "yes" -------|------------+     copies::tell, hear
   +--------------- the game's own packets --------+                  net_out, net_in
                    both over one UDP socket for each copy
```
The game never gets a real socket. To it, the servers are at 127.0.0.1 and the other players at 10.88.0.2 and on. Each copy numbers the others by itself, so nothing has to be agreed.

## Part 1: they find each other
1. **Read the game first.** Which library does it use to sign in? Its messages stand in the program as text (`strings`, then `kit/tools/scan/users.py` for who uses them). Write down for each: what is asked, what is read out of the answer.
2. **Turn the network on:** `net_out = copies::packet` once, then `copies::start({ game, name, friend_address, port })` and `net_online(true, name)`. The text `game` holds the title and a number that you raise when your own messages change: only equal ones see each other.
   - Do it in `code_ready`, before the game looks at the network for the first time. If `copies::start` says false, no port is free: then `net_online(false)`.
   - If the player can switch it on later, the game may have read the name already. Put `net_player()` in again at the login (`own_login` in `src/online.cpp`).
3. **Answer one message at a time.** `net_listen(port)`, then a thread with `net_wait`, `net_accept`, `net_take`, `net_give`. Send the game there by changing the address where its library keeps it. Look at what it asks next. Most answers can be nearly empty. [MULTIPLAYER.md](MULTIPLAYER.md) lists them all for this game, in their order.
   - Write the address in digits, `127.0.0.1`: the kit looks up no names.
   - If the first bytes are not readable text (TLS begins with 16 03), the library encrypts. The kit has no TLS, so find the library's own switch for a plain connection. Here it is one byte beside the address and the port (`own_start_ea`).
   - One thread does everything, started once per program: `net_wait(50)`, then accept, take and answer on every port, then `while (copies::hear(ip, text))`. Keep the wait short, it can miss a wake-up. Always empty `hear`: with 256 messages waiting, the link takes no more.
   - `net_take` gives bytes, not messages. Collect them until one is whole; there may also be several. After `net_drop` don't touch that end again.
4. **Hosting and joining** need only a few messages between the two copies:
   - the host tells everybody what it hosts: `copies::about(text)`. The other copy's service makes the list of games out of `copies::neighbours()`;
   - the one who joins sends JOIN with `copies::tell`. The host's service hands it to the host's game, as the server would have done, and the game says yes or no;
   - ANSWER brings back what the server used to give both: the player's number, the ticket, the key and the port;
   - from then on the game's own packets go straight from copy to copy.
5. **Say who may come in:** `copies::play_with(ips)`, with the players the host let in, and at the guest the host. Without it anybody who finds the copy can send bytes to an old game that never learned to be careful.
   - Call it before the yes goes out, and at the guest before it asks. Else the first packets are lost.
   - Call it again when somebody comes back, who then has a new number, and after every `copies::start`, which empties the list but keeps the door shut.
6. **Never send a 10.88 address in a message:** each copy counts for itself. Take the sender's from `hear(ip, ...)` and write that into what your service tells the game. The copy itself is always `NET_ME`, 10.88.0.1.

## Part 2: two at once on one PC
Nothing in the link has to know that both run on the same PC. What gets in the way is all around it:

- **The port number.** `copies` takes the first free one of four, and looks for others on all four.
- **Only this PC:** `Options::only_here`. Everything stays on 127.0.0.1, and Windows' firewall does not ask.
- **A user folder for each** (`TMX_USER`). Two copies that write the same saved games damage them. `TMX_INSTALLED` lets the second one read what the first has installed, so gigabytes need not be there twice.
- **A log for each** (`TMX_LOG`), and a name for each. This game joins by name only, so two equal names join the wrong one.
- **The controllers.** Two programs cannot tell two equal controllers apart, and two copies that you start yourself both open all of them. In split-screen (part 3) only the first copy opens them, and lends one to the second (`input_second.h`).

Start with two hidden copies and a script that presses the buttons, long before any menu of your own: `tools/duo.py NAME SECONDS PLAN_A PLAN_B`. A plan waits for a line in the log, then presses. That is steadier than waiting for seconds.
- Before the first run: a user folder in which the game is installed and has a saved game, copied to `build/online/user_start`. Each copy of the program gets its own copy of it, large files as links.
- Start the script in the port's folder, where `kit.txt` lies.
- `TMX_ONLINE`, `TMX_ONLINE_HERE`, `TMX_ONLINE_NAME` and `TMX_ONLINE_PORT` are read by this port's `src/online.cpp`, not by the kit. Read your own and hand them to `copies::start`.
- START on a second controller has to come through `TMX_PLUG` (lines with `pad:`, see `split.txt`). `TMX_PRESS` goes in behind the controllers and lends nothing.

## Part 3: one window, split-screen
**Windows only so far:** on Linux `second::begin` always says false. Parts 1 and 2 don't depend on it, and the link itself has code for Linux too.

For the player it is one program. The first copy is player 1. When somebody presses START on a second controller:

1. **Player 1's copy already hosts,** from the start of the level: for this PC only while online play is off. With online play on, others see the same game, and somebody else may already have the place; tell the player so. This game could not open a level that was begun offline. Alone in it, everything is as before, also the pause.
2. **`second::begin(variables, layout)`** starts the same program again, without a window. It passes on only a short list of settings and what you give it, and player 2's own folder is empty. So give it what it needs to find the first copy: network on, `only_here`, the same first port, a name of its own, no friend's address, the secret. And the player's resolution, scale, language and frame rate (`launch` in `src/splitscreen.cpp`). If the first copy ends, however that happens, Windows ends the second one too.
3. **The second copy walks in by itself:** title, main menu, sign-in, then it calls the game's own function behind "join this friend". No list and no menu page is steered by button presses that could go wrong. Give every step a time limit and a sentence for the player. The whole way must take less than 200 seconds, then the kit ends the second copy.
4. **A secret opens the door.** The first copy makes it with `copies::random()` and passes it on as a variable. With it, player 2 is let in without a question, also when the game is set to invitations only, and nobody else gets the place meanwhile.
5. **`second::plays()`** when player 2 stands in the level. Only now does the picture appear over its half, and the first copy draws into the other half. The second window follows the first, takes no keyboard and has no entry in the taskbar.
6. **Leaving:** `second::end()` at the player's wish, or when player 1 goes to the main menu. The second copy leaves by the game's own way; after six seconds it is ended.

The port's side, in short. The names with a capital are yours:

```cpp
// player 1's copy, once: input::one_player(true). Then in every turn of the game:
static void first_copy() {
    static u32 joins; const auto pad = input::second_state(); input::second_wanted(In_level());
    if (pad.joins != joins) {                                          // START on a second controller
        joins = pad.joins;
        if (!Hosts() || !second::begin({ { "MY_KEY", Key() }, { "TMX_SOUND", "0" } }, second::LEFT_RIGHT)) input::second_end();
    }
    if (second::step() != second::NOBODY && (pad.leaves || In_main_menu())) second::end();
}
// player 2's copy, where second::is():
static void second_copy() {
    static u64 left; const auto leave = [&](const char* why) { second::goodbye(why); Leave_the_game(); left = micros(); };      // once, by the game's own way
    if (left) {                                                        // finish ends the program at once, so first let the game tell the other side
        static bool ends; if (!ends && (Is_out() || micros() - left > 2000000)) { ends = true; std::thread([] { finish(0, "player 2 has left"); }).detach(); }
        return;
    }
    if (second::leave_asked()) return leave("bye");
    switch (Way_in()) {                                                // title, main menu, sign-in, join: one step at a time, each with a time limit
    case IN_THE_LEVEL: second::plays(); break;
    case FAILED: return leave("the game did not let player 2 in");
    default: break;
    }
}
```

## What went wrong, so that it need not again
- **The game hung up after 240 seconds of silence** on a connection where nobody speaks in normal play. The service's first answer on each connection carries that limit (here `activityTimeoutSecs`, in the answers to Hello and to CONN). Send a large one in both, but not more than fits as milliseconds into 32 bits (here 2000000), and not 0, which means 240 again. Test it with a small one, 15 seconds, or you wait four minutes for each try.
- **The login took 10 seconds longer** until the console said "these were all your friends" (event 6). A game may wait for news that nobody sends.
- **Signed in too late:** the login has to be done before a level starts, else that level stays offline.
- **A guest who comes again** got a new number, because the host's game still knew the old one for about 10 seconds.
- **With a second player the game drew 143 pictures a second instead of 60,** and all that it counts by pictures ran more than twice as fast. It has another clock for two, which waits for one signal of the display per picture, and the port gave it four. The cure has two halves: wait for as many signals as a picture has, and hand over the real time, because the game's own measuring leaves this wait out. Without the second half it ran at a third of its speed. Tests with one player never showed any of it. **With two players in it, measure pictures a second (shows the first fault) and seconds of the game against real seconds (shows the second).** The cure must also leave loading screens alone.
- **Each half has another shape** than a television. Look for the place where the game chooses between 4:3 and 16:9. Here it is one number that takes any value (`src/shape.cpp`), but every sign had to be laid out again, and films needed a rule of their own.
- **Both copies play the same music and speech.** Player 2's copy is silent, or plays only effects, by the player's choice.
- **Player 2's saved game** begins as a copy of player 1's newest one, in a folder of its own, with another character. The second copy must stop at once if that folder is not its own.
- **A hook that did nothing:** a function must be in `hooks.txt` before the game is translated, or it is never called.

## Do not believe the other copy
Everything it says may be a lie: a name, a number, an invitation. The link in the kit counts a neighbour only after it has given back a token sent to its address. The rest is the port's part:
- control characters and very long texts are refused before they reach the game or the log;
- a number or a name proves nothing, everybody can read it. An invitation carries a secret that must come back;
- questions on the screen are limited for all senders together;
- failed tries are counted by `Neighbour::place`, for the address in the game changes with every goodbye;
- a program that is closed says no goodbye, so every invitation must end by itself.

Write a copy that lies and let it play against yours: `tools/fake_copy.py`. **Tell the player** that nothing is encrypted, and leave online play off until it is switched on.

## The order that worked
1. One copy signs in to its own service and reaches the menu.
2. Two hidden copies on one PC: the host is seen in the list.
3. One joins. Look at both pictures of the same moment, and let both move.
4. Either side vanishes, by the menu and by ending the program. Then it joins again. (Here the guest's program, the host's program and player 1's way to the main menu were tried, not the rest.)
5. The lying copy.
6. Only now the menu rows, friends, invitations, split-screen.

## The files here
`src/` and `tools/` are the port's own, as an example to read; they don't build by themselves. Addresses hold for that one game, and so do the messages (`Fesl`, `Theater`, `Messenger`: the publisher's library, used by many of its games of those years, but each with fields of its own). The rest of the port, with everything they hook into, is in the link above. What every game can use is in the kit: `net_wire.h`, `copies.h`, `second.h`, `input_second.h`; [INTERFACE.md](../../kit/docs/INTERFACE.md), "Games between PCs", lists their functions. Their tests need no game: `onlinenet`, `onlineplayer`, `onlinelink`, `onlinefriends`, `secondtold`, `secondhalves`, `secondfiles`, `lent`, `borrowed`.

The messages were read in the game's own program. `server.py` of [loganw234/Mercenaries2](https://github.com/loganw234/Mercenaries2) (MIT licence), a server for the PC version, was the second source, and RPCS3's sources served as documentation for the console's event numbers. No code of either was used. No server of anybody else is contacted.

## A game with its own LAN mode
Written by an AI (Claude), 31 December 2026, from the port of a shooter of 2008. Its publisher's servers are gone as well, but its menus have "LAN" beside "Online", for matches and for the co-op campaign. **Seen working** in short hidden runs on one PC: a match with three copies and bots, a second round, joining in the middle, co-op with two, a guest and a host whose program is ended. **Not tried:** two real PCs, the internet, delay and lost packets, long play.

1. **Look for it first.** Signs: a socket with SO_BROADCAST, `sendto` to 255.255.255.255, "LAN" or "Local" in the texts of the menus. The game then asks everybody "who has a game?", and a host answers. There is no login in between.
2. **The link is all that is needed:** `net_out = copies::packet`, `copies::start`, `net_online(true, name)`. A packet to everybody reaches all neighbours (`NET_ALL` in `net_wire.h`). It works by address too, so the LAN entries also serve for a friend on the internet.
3. **`Options::same_numbers`, if a host tells its guests where the others are.** Without it each copy counts its neighbours for itself, and the address of a third one means somebody else at the next guest. Two copies never show this. (Read in the game's messages; we never let it go wrong.)
4. **The names.** A LAN mode may take the player's name from the saved profile, which is the same for everybody in a port ("Player"). Give each copy its own, and take only that one out of the save again: a save from a console carries its owner's name.
5. **The way through "sign in".** This game asked for the service behind the title, and when it was refused it closes the LAN entries too, until the program ends (read in the program). Look at what a "no" switches off.
6. **Test it with online play off as well.** The test must find nothing then, and it must check that there was something to find: a host that never got into its match looks the same.

**Hidden test copies hear real controllers.** Somebody picked up a controller while two hidden copies played, and it steered them. Turn off every way in for such runs, not only one: `SDL_XINPUT_ENABLED`, `SDL_JOYSTICK_HIDAPI`, `SDL_JOYSTICK_RAWINPUT`, `SDL_JOYSTICK_WGI`, `SDL_JOYSTICK_GAMEINPUT`, `SDL_JOYSTICK_DIRECTINPUT`, all to 0, as `kit/tests/system/run.py` does. It has not happened again since, but nobody picked up a controller on purpose to try it.

## A game with its own split-screen
Written by an AI (Claude), 31 December 2026, from the port of HAZE (2008). Its campaign takes a second player over the network, so this guide seemed to be the way. It was not: the game also has split-screen with drop-in and drop-out, in one copy and without any network, and it worked at the first try.

**How to find out, before any of Part 3:**
1. Search the program for words: `split`, `player2`, `LocalPlayer`, `DropIn`. There they were `player2LeaveGame`, `blockSplitScreenDropIn`, `maxSimultaneousLocalPlayers`, `kProfileFlag_verticalSplit`. The names of settings and of menu functions stay in the program even if no menu of the PC player has shown them yet.
2. Press START on a second controller in the middle of the campaign. In an automatic run: `TMX_PRESS=@file` with a line `0:p2.start`. **If nothing happens, press again before you believe it.** The made-up controller comes with the button already down, and a game counts a press only if it has seen the controller without it: three of seven first presses were lost that way. Plug it in with another button first.
3. Look for the way out as well: here "Leave Game" in the pause menu of player 2. And pull the controller out and put it back.

**What the port still has to do:**
- `game.players`: who plays. Otherwise two controllers that do the same for a while can be taken for one.
- `game.where` for each port: one player can be in the pause menu while the other one plays. An answer for all ports at once gives the player in play the keys of a menu.
- A row for the option `keyboard_shares`: with one controller two can play, if the keyboard is a player of its own.
- **Count the pictures.** These functions are asked hundreds of times a second. Written with `readable()` they took this game from about 115 pictures a second to 7, and it looked right in every single screenshot. See INTERFACE.md, the functions of the game.

**Seen** in short hidden runs with made-up controllers: joining, leaving, joining again, both moving, one pausing, a controller pulled out and back, a restart at the checkpoint; 106 to 112 pictures a second at 1080p. **Not tried:** two real controllers, a whole mission, split-screen together with online play.
