# What a game gives to the kit

The kit never names a game. A game is a folder of its own beside the kit. It hands over words and numbers (`game.txt`), lists (text files) and functions (`src/game.cpp`).
Only `game.txt` is needed. Everything else may be missing, and the first line of the log says what is there.

This page is checked: `tests/game_file/game_file_test.py` compares the names below with the readers of `game.txt` and with `runtime/src/game.h`.
"Concluded" means: seen in the text of the kit, not in a running program.
State, 23 December 2026: the first game uses all of this and runs with it, menus, matches, saves, setup and release. A second game has been started with it and runs.
At the top of the repository, `PLAYBOOK.md` says how a port is made from the disc to the release, `LESSONS.md` what went wrong, `CLAUDE.md` how an AI assistant begins. Here, `STILL_OF_TM.md` what is not general yet.

## The folder of a game

| Path | What | Needed |
|---|---|---|
| `game.txt` | words and numbers, see below | yes |
| `exe/game`, `exe/system`, `exe/sdat` | the player's decrypted programs, libraries and data files, at the places that `game.txt` names | yes, never given away |
| `game/disc`, `game/update` | the player's copy. `TMX_DISC` and `TMX_UPDATE` name other places. A large file that lies there in pieces (`NAME.66600`, `NAME.66601` ...) is one file `NAME` for the game that runs; the setup and the search for shaders do not know that yet | to start it, never given away |
| `updates or DLC` | made by `make_exe.py` and at the start: packages (.pkg) and folders that the player puts there are added to the game (`TMX_CONTENT`, `runtime/src/brought.cpp`). Licences of bought DLC (`CONTENTID.rap`) go there too: the player's RPCS3 unlocks the DLC with them, into `user/unlocked`. An update that changes the program has to be in `[update]`, or it is refused | no, never given away |
| `dev_hdd0` of the player's RPCS3 | not ours and only read: what is installed there for this game comes to the game in the same way (`TMX_RPCS3_HDD`, `runtime/src/rpcs3_drive.h`). The setup finds it (`launcher/src/sources.cpp`), or `--prepare ... --hdd PATH` says it, `-` for none; `hdd` in `user/setup.ini` | no |
| `Saved Games\PROGRAM` of the Windows user | not in this folder: saved games and trophies, if PROGRAM.exe starts the game (`TMX_SAVES`) and RecompLauncher has never set up or started this installation | made at the start |
| `src/*.cpp`, `src/*.h` | sources of the game. A file here hides one of the same name in the kit | no |
| `hooks.txt`, `patches.txt`, `states.inc`, `sizes.json`, `natives.txt`, `repairs.txt`, `images.txt` | the lists, see below. `game.txt` gives them their names | no |
| `launcher/icon`, `launcher/src/art.cpp` | the icon, and the look of the setup in place of the kit's | the icon for `launcher/build.py` |
| `launcher/packaging/README.txt`, `LICENCES.txt` | texts that go along with a release. Without `LICENCES.txt` the kit's is taken | the first one for a release |
| `tests`, `tests/kit_words.txt` | the game's own tests; the words that must never stand in the kit (`tests/clean.py` of the kit) | no |
| `kit.txt` | the way to the kit, for the game's own tests | with tests |
| `generated`, `build` | made. `build/made` is made out of `game.txt` by every script | made, never given away |

The way from the game to the kit must not contain a blank. Every script is started in the folder of the game, or `PORT_GAME` names it.

## game.txt

`name = value` below `[section]`. What stands behind ` ;` is explanation. The file is UTF-8.
`python ../kit/tools/game_file.py` checks it and prints what was understood.
There are two readers, `tools/game_file.py` for the scripts and `runtime/src/game_file.cpp` for the program. Both refuse the same mistakes with the same words and the line: a name that is not known, one that is missing, one that stands there twice, a value of the wrong form.
A list that is named has to be there, else every script stops.

"How often": 1 = exactly once, 0..1 = may be missing, any = any number of lines.

| Form | What it looks like |
|---|---|
| path | below the folder of the game (or of what is named), `/` between the folders, no `..` |
| list | a path without a blank. Two lists may not have the same file name, not even in two folders: in a release they lie in one folder |
| below `exe/` | a path that begins with `exe/`, without a blank |
| from | `disc PATH`, `update PATH` or `system PATH`: where the encrypted file lies. `disc` begins above `PS3_GAME`, `update` in the folder with `PARAM.SFO`, `system` in the console's `dev_flash` |
| version | as the console writes it: `01.23` |

#### [game], once

| Name | How often | What it is for |
|---|---|---|
| `title` | 1 | the title in windows and texts |
| `title_id` | 1 | four capital letters and five digits. The setup knows the disc by it, and `/dev_hdd0/game/TITLE_ID` is the folder of the update. Its third letter is the area of the console that the game sees (setting 122: E Europe, U America, J Japan ...; the numbers are from memory) |
| `program` | 1 | the name of the program without `.exe` |
| `short_name` | 1 | the same where no blank may stand: window class, task bar, name of the release |
| `version` | 1 | of the port |
| `icon` | 1 | the `.ico`, below `launcher` |
| `edition` | 1 | "the edition for ...", for the texts of the setup |
| `edition_short` | 1 | the same in two words |
| `what_to_bring` | 1 | what the player needs, one line |
| `other_edition` | any | a disc with another title id whose title holds these words is called another edition, not another game |
| `sounds_like` | 0..1 | words of small letters and digits. A file that cannot be looked into (an archive) is noticed if its name holds one of them; blanks, `_`, `-` and dots are left out before that |
| `profile` | 0..1 | list: how often each part of the translated program runs, from `llvm-profdata merge --function=NAMES` of runs with a build that counts (`TMX_FLAGS_MORE`, `TMX_PROFILE`). The compiler on the player's PC uses it. Names of functions and numbers, no code |
| `careful_waits` | 0..1 | `yes`: a loop that waits through a small function (is it done yet?, a short delay) is protected from the compiler, which else takes it out. For every new game. The first game was translated without it and keeps its code; `ppu.exe` says how many such loops there are |
| `scratch` | 0..1 | `yes`: a look at the whole program finds what nobody reads any more of r0, r11, r12, f0, v0, v1, CTR, CA and the fields 0, 1, 5, 6, 7 of the condition register, and keeps it out of memory. Without it every comparison is stored. The choice is the translator's (`ppu.exe --scratch`), so the program is translated and compiled anew when it changes. Play with a build of `ppu.exe --scratch --poison` first: there everything that the look calls dead is filled with nonsense, and a mistake in it shows at once. That build is slow and for tests only |
| `lost_by_leaving` | 0..1 | one sentence for the question when a player leaves in the middle of something (`in_match`) |
| `copy_size` | 0..1 | what is saved when the disc's copy is used where it lies, like `13 GB` |
| `storage` | 0..1 | the free space that the game needs, in the same words as the README, for recomplauncher.json. Without it that is worked out from `copy_size` |
| `repo` | 0..1 | `OWNER/NAME` on GitHub, where the releases are: recomplauncher.json then says whose file it is |

#### [program NAME], at least once

The first one starts. `TMX_PROGRAM=NAME` starts another one. NAME: small letters, digits, `_`.
Going from one program to the other while the game runs is not written yet.

| Name | How often | What it is for |
|---|---|---|
| `start` | 1 | the path of the program on the console. The program itself is told it, and its folder is `/app_home` |
| `file` | 1 | the decrypted program, below `exe/` |
| `sha1` | 1 | of the decrypted file |
| `bytes` | 1 | its length |
| `from` | 1 | where the encrypted one lies |
| `code` | 1 | `generated/` and one name: where the translated code goes. Not `generated/spu` and not the name of a library |
| `spu` | 1 | a folder below `exe/` for the images of its SPU programs |
| `hooks` | 0..1 | list |
| `patches` | 0..1 | list |

#### [system], once

| Name | How often | What it is for |
|---|---|---|
| `version` | 1 | of the console's system software from which the libraries come |

#### [library NAME], any number

A library of the system that is translated like the game. All others are the kit's own functions.

| Name | How often | What it is for |
|---|---|---|
| `file` | 1 | the decrypted library, below `exe/`, ends in `.prx`. All libraries lie in one folder |
| `sha1` | 1 | of the decrypted file |
| `bytes` | 1 | its length |
| `from` | 1 | where the encrypted one lies |
| `place` | 1 | its address in the console's memory, hexadecimal, a multiple of 10000. It must be free |
| `imports_from` | 1 | the number of its first import, 1000 to 2047. The numbers of two libraries must not overlap and none may lie above 2047: `translate_game.py` does not know how many a library has, the program stops at its start and says so |

#### [data NAME], any number

An encrypted data file of the game. Or a file of the system software that the game opens by itself: with `from = system PATH` the game finds it as `/dev_flash/PATH` (nothing else of `/dev_flash` is there). If it is a program for SPUs (the MP3 and ATRAC decoders of the console are), it is translated with the others; where the game puts it is found out while it runs.

| Name | How often | What it is for |
|---|---|---|
| `file` | 1 | where the decrypted one lies. The setup looks for what RPCS3 makes under the last part of this name, and RPCS3 appends `.unedat` to the whole name: `sails.sdat` becomes `sails.sdat.unedat`, not `sails.unedat` |
| `sha1` | 1 | of the decrypted file |
| `bytes` | 1 | its length |
| `from` | 1 | where the encrypted one lies. A file of the system software that is not encrypted (its fonts) is only copied |

#### [update], if the game has one

Without this section the runtime reads the disc's `PARAM.SFO` and tells the game that there is no update, and the setup does not ask for one.

| Name | How often | What it is for |
|---|---|---|
| `version` | 1 | the one that the port needs |
| `must_have` | any | length and path of a file that the installed update has |
| `package` | any | version, length and SHA-1 of a package of the update, oldest first |

**A game that has no disc.** One from the PlayStation Store is installed in `dev_hdd0/game/TITLE_ID` as a whole (its `PARAM.SFO` has the category `HG`, a disc's has `DG`, and updates and DLC of a disc game have `GD`). Nothing but two lines says it: `start = /dev_hdd0/game/TITLE_ID/USRDIR/EBOOT.BIN` and, for the first program, `from = disc USRDIR/EBOOT.BIN`. "disc" then means that folder everywhere (`sample`, `[disc]`, `TMX_DISC`), there is no `/dev_bdvd`, and the game is told that it was started from the hard disk. Its bought program needs the player's licence (`CONTENTID.rap`): the setup takes it from the same `dev_hdd0` or from `updates or DLC`, and gives it to the player's RPCS3 for the one run that decrypts. No port of such a game has been made yet: finding it, its files and the system's answers are tested with made-up files, the step with the licence was tried with a real program, but not through a setup.

**An update that the game can do without: `game_update.txt`.** With `[update]` in `game.txt` every player needs the update. If the game also runs without it, `game.txt` stays the version of the disc, and `game_update.txt` beside it says what is different with the update: `[update]`, and whole sections that take the place of those with the same head (`[program ...]`, `[spu]`). Files, `code` and `spu` of its programs need names of their own (`exe/update/...`, `generated/ppu_update`), and so do its lists (`hooks_101.txt`): a player can change from one to the other. The package for players holds one program and two recipes (`prepare.txt`, `prepare_update.txt`). The setup makes the version that fits the player's files, asks at a later start when the update was put into `updates or DLC`, and can leave it out again.

- In C++: `plays_update()` says which version runs, `can_update()` whether there are two (`runtime/src/game_file.h`). Addresses in the game's program belong into a table with a column for each; choose it in `code_ready`, the first moment when the version is certain.
- `parts.inc`, `spu_natives.inc`, `pictures.inc` and `launcher_names.h` are compiled into the one program and have to be the same for both; `game_file.py made` stops if they are not.
- `PORT_UPDATE=1` lets the scripts and the program built with it work with the version with the update. `TMX_GAME_VERSION=disc` or `update` says it to a program that has both.
- While you work on the port both programs can lie beside each other: `PORT_UPDATE=1` with `TMX_GEN=generated/spu_update`, `TMX_GAME_OUT=build/game_update`, `TMX_SPU_OUT=build/spu_update` and `TMX_OUT=build/runtime_update` (for `build_spu.py`: `TMX_OUT=build/spu_update`). The start program of `tools/make_exe.py` takes `build/runtime_update/tmx.exe` if it is there and the update lies in `game/update` or `updates or DLC`, known by the files and lengths of `must_have`; else `build/runtime/tmx.exe`. Not both builds at once: they share `build/made`.
- Without `package` lines one package of the right version is taken that needs no other one before it.
- Tests: `tests/game_file/two_versions_test.py [--mutate]`.

#### [disc], once

| Name | How often | What it is for |
|---|---|---|
| `longest_name` | 1 | letters of the longest path on the disc: the setup refuses a folder that is too deep |
| `installs` | 0..1 | megabytes (1024 x 1024 bytes) that the game copies to the console's hard disk by itself at its first start: the setup asks for that much more room, and recomplauncher.json says it. Measure `user/dev_hdd0/game/TITLE_ID` after a first start |
| `sample` | any | length and path of a file that every good copy has |
| `needed` | any | path of a file without which the game comes to a stop, of any size. The setup refuses a copy without it, and the program looks at each start. Good for what the game itself wants to see before its menu: read the log of a first start. Better is a stand-in, if the game can be played with one: the next two |
| `borrowed` | any | `OTHER > PATH`: if the player's copy lacks PATH, the game reads OTHER instead, another file of the disc. The first line whose OTHER is there counts. Good for files of one language: some discs hold the same file under two names |
| `blank` | any | length and path. If the player's copy lacks the file, and nothing can be borrowed, the game gets one of this length that is full of zeros. Give the length that the disc has. Zeros are right for some files only (sound, icons): try it, the game has to get into a level with it. Nothing is written to the player's disk. With a stand-in the setup does not refuse the copy, it says what is missing. An empty file counts as missing, for `needed` too. A list of a folder (`cellFsReaddir`, `cellFsGetDirectoryEntries`) still shows what really lies there |

#### [pictures]

| Name | How often | What it is for |
|---|---|---|
| `states` | 0..1 | list of pipelines, made by `tools/shader_states.py` |
| `places` | 0..1 | where card programs lie that have no head (`CGB`) in the game's archives, made by `tools/program_places.py`. File names and numbers only. With it the setup finds them in seconds; without it only the decrypted programs of the game are searched, and the rest is met in play. A game with archives of its own that opens its programs with Cg's head can show each one before it is drawn: `gpu::program_opened(head)` (`pipes.h`), called from `code_hook` at the function that opens it (`patches.txt`, `first`). A game that keeps its programs without that head, or in pieces, in a file of its own: fill `gpu::own_programs` (`programs.h`) with a function that reads that file, and all are ready before the first picture |
| `packed` | 0..1 | endings of files, like `.ff .pack`, that are one stream of zlib behind a head of the game's own, or many of them one behind the other with anything in between (the first begins among the first 256 KB) and hold card programs with Cg's head, old or new. The setup unpacks them piece by piece and finds all programs before the first start |

#### [spu]

| Name | How often | What it is for |
|---|---|---|
| `sizes` | 0..1 | list, made by `tools/spu/sizes.py`: how large the numbers are. For speed only |
| `natives` | 0..1 | list of SPU loops that the game does natively |
| `repairs` | 0..1 | list of mistakes of the game in its SPU programs |
| `images` | 0..1 | list of raw SPU images without a header in the first program: where they belong in local store |
| `not_in_picture` | 0..1 | numbers (two digits) of SPU programs that run beside the pictures, for `tools/scan/frame.py` |

#### [threads]

| Name | How often | What it is for |
|---|---|---|
| `second_cache` | 0..1 | names of threads of the game that get the second cache of a processor with two |
| `sound` | 0..1 | names of threads of the game that deliver sound (its sound engine, the mixer and the display of films): they go before other programs |

#### [folders]

| Name | How often | What it is for |
|---|---|---|
| `renamed` | any | `OLD > NEW`: a folder of the player's data that had another name in an older version of the port |

#### [start]

| Name | How often | What it is for |
|---|---|---|
| `set` | any | a variable and its value, `TMX_RING ram`: what this game is told at every start of the packed program and of the `PROGRAM.exe` of `make_exe.py` (measured choices for speed, for example). What stands in the environment already wins, so tests can ask for something else |

## The functions

`struct GameFunctions` in `runtime/src/game.h`. The game fills its one `game` before `main` begins (`src/game.cpp`, see `template/src/game.cpp`). Every entry may stay empty.
`c` holds the registers of the calling thread of the game, `m` is address 0 of the console's memory.
A function that is called on "a thread of the game" may be called on several at once.

At the start, in this order (all on the thread that runs `main`; the settings are loaded, no thread of the game runs yet):

| Name | When | Notes |
|---|---|---|
| `unheld` | for every picture above `own_rate`, on the drawing thread | true: this one is not held back, whatever the setting says. For a loading screen, where the game loads a piece per picture |
| `rate_changed` | once at the start, **before** the memory and the program are there: it may not touch `m` | `fps`: pictures a second, 0 = as many as possible. Between two pictures if something should ever change the rate while the game runs; nothing in the kit does today, the setting counts from the next start |
| `before_settings` | the very first, the settings are not read yet | the place for `input::own_keys` (keys by what they do in this game), `input::own_keys_at` (what they press in a car or a film instead), `input::own_look` and `input::standard`. **`own_look(begins, fastest)`** is for the mouse on the right stick: how far (0..1) the stick is pushed when this game's camera begins to turn, and from where on it turns no faster. Without it 0.289 and 1, the first game's. To measure it: `TMX_PRESS="20:rx+=30/2,23:rx+=32/2,..."`, and read the camera's direction out of the memory |
| `code_ready` | the program is loaded and the table of its functions (`g_code`) is filled, but not yet handed to the translated code | here the game puts functions of its own into the table |
| `start` | right after that | the table may still be changed. The line "the game brings" follows |
| `window_start` | the window's hooks are set, just before the first thread of the game starts | `window` is false in a run without a window |

Files, the system, the network:

| Name | When, on which thread | Notes |
|---|---|---|
| `file` | every time a path of the console is looked up for reading (open, state of a file, `PARAM.SFO` of a data folder ...), on the thread that asks | `host` may be changed to another file. Not called for writing. It is called often, so it has to be quick |
| `damage` | a table, not a function; `damage_count` says how long it is. Read when a file is opened for reading | 16 bytes at a place that are damaged in some copies, and the right ones. Mended only if the damaged ones stand there exactly |
| `pieces` | a file is opened for reading, on that thread | places of it that the game reads otherwise, in memory only: a menu page that gets a line of the port, say. The list has to stay as it is from then on, without overlaps. A piece may lie behind the end of the file: a read gets there, but the size that the game is told stays the same. **A game that copies its disc to the hard disk at the first start reads through this too:** answer only for the path it plays from, or the pieces stand in the copy for good |
| `network_started` | `sceNp2Init` has just done its work, on the thread of the game that called it | the lock of the network library is held: call nothing of it |
| `language` | the first time the game asks for a setting of the system, on that thread. Once: the answer is kept | the console's number, 1 = English. Without it: 1 |

Code and waiting:

| Name | When, on which thread | Notes |
|---|---|---|
| `code_hook` | at each place of `patches.txt` with `first` or `instead`, if its group is on, on the thread of the game that comes there | `at` is the address. Return true if the place is known, else the program stops and names it |
| `spu_place` | when the first SPU thread or raw SPU is made, and by the native versions | where a translated SPU program lies in the version of the game that runs, if that is not `p.guest`. For ports that know several versions of a game |
| `waits_for_job` | a thread of the game begins to wait at a queue without a limit of time. The lock of the queue is held: do not wait, call nothing of the kernel | true: this is a wait for a job that may have been forgotten; then `job_left_behind` is asked every 2 ms. Only asked if both are filled |
| `job_left_behind` | every 2 ms in such a wait, the same thread, the same lock | true: a job lay there. The wait ends with an empty event |

Pictures:

| Name | When, on which thread | Notes |
|---|---|---|
| `display_set` | `cellGcmSetFlipMode`, on the thread of the game that calls it | usually the last call when a game sets up its display |
| `marked` | the thread of the graphics commands: it came to a report of the kind 0x70 + number | only for a game that waits for the answers of the last picture before it begins the next one, together with the next two (see CHANGES.md) |
| `asked` | the same thread: a question for the number of pixels seen | the place of the answer |
| `reported` | the same thread: such an answer was written | in the order of the questions |
| `flip` | the game asks for the next picture, on the thread of the game that asks | before the flip is written into the queue |
| `reader_leaves` | every `cellGcmAddressToOffset`, on the calling thread | true: this call comes when the game is about to overwrite the jump at which the reader of the queue waits; the reader goes on first |
| `card_start` | the renderer has started, on the thread "graphics" | not in a run without drawing |
| `card_stop` | the card is idle and is about to be given back, on the thread that ends the renderer: "graphics" | |
| `scaled_copy` | before every scaled copy of the graphics chip, on "graphics" | true: the game has done the copy itself |
| `flat` | every draw, on "graphics" | the part of the width it takes and where it begins (0 to 1), for signs in a picture wider than 16:9; `alone`: it is a film or the like, what is beside it becomes black. Without it, or with 1 and 0, nothing changes |
| `standard` | at every start, for every setting of the kit's table: it counts where `user/settings.ini` says nothing that can be used, goes into the first file, and is the menu's default | the value that this game wants there; nullptr, or one that the setting does not take: the kit's |
| `option` | a setting of `[picture]` that the kit does not know was changed while the game runs. On any thread: a menu, "graphics" in tests | false: there is no such option or value |

Places that the game names for the renderer, so that the drawing does not wait for the card (`runtime/src/gpu.h`, where each is described in full; filled before `main` begins; empty: every older game is as it was). How to find them: `PLAYBOOK.md`, step 9.

| Name | What it is for | Name it only if | Off, to compare |
|---|---|---|---|
| `gpu::scratch_memory` | two offsets in graphics memory, first byte and first byte behind it. In between the game makes small pictures (glow, halves and quarters, a shadow map), one over the other in other shapes. An old one is not saved when a new one is drawn over it | nothing in there is still needed once something of another shape lies over it | `TMX_SCRATCH=0` |
| `gpu::late_pixels` | up to 4 offsets in main memory with a picture of one pixel to 4x4, such as the mean brightness. The processor gets it a picture or so later | only the card writes there, and no label guards it for somebody who needs this picture's number. See what the game does with a zero: some divide by it | `TMX_LATE_PIXELS=0` |
| `gpu::fence_pixels` | up to 4 offsets of a pixel with a counter that the processor looks at again and again until the card has come that far. It is copied at once and written by a thread of its own, and the drawing goes on | the processor does wait for it in such a loop | `TMX_FENCE_PIXELS=0` |
| `gpu::chip_alone` | targets in main memory that only the card reads, each drawn out of the last one, or left bound while the depth is drawn in parts (find them with `TMX_GIVEN_BACK`) | neither the processor nor an SPU holds their address | `TMX_CHIP_ALONE=0` |

Players. A port is a controller of the console, 0 to 6:

| Name | When, on which thread | Notes |
|---|---|---|
| `first_port` | often: when the game reads controllers, and from the kit's own threads for keys and pictures of buttons | -1: nobody plays |
| `where` | the same | what this player does now: a number of the table in `input.h`. The table still is the first game's, see `STILL_OF_TM.md` |
| `keys_go` | the same, once for every look of the game at its controller, not in menus | the player has moved the buttons in the game's menu: `to[i]` is the button that has the job of button `i` now (16 of them, filled with `i` before). For `input::own_keys` |
| `scheme` | the same | which button layout is chosen: a number of the same tables |
| `in_match` | at every picture on "graphics" until it was true once, and on the window's thread when the player closes the window | true: something is lost by leaving. Then the player is asked |
| `players` | from the thread of the devices, before every look at the controllers | the ports that have a player of this PC in the game now, a bit for each; 0: not known. Two controllers that both have a player are never taken for one |
| `triggers` | from the thread of the devices, about a hundred times a second while the option `adaptive_triggers` is on | what lies in the triggers of this player now (`input::Feels`), for a DualSense |
| `happens` | from the thread of the devices, about a hundred times a second while the option `haptics` is on full | what is happening to this player now (`input::Happens`, haptics.h): engine, ground, turbo from 0 to 1, and counters of shots and blows that only grow. Without it "Full" is as "Vibration" |
| `in_play` | from a thread of `pause_self.cpp`, every 10 ms while the window is behind or the controller is gone | only together. `in_play`: one player of this PC is in the middle of the game and its clock runs; `paused`: the game's own pause is on. Then the game stands still while a reason lasts. Without them START is pressed once, if `where` says that somebody plays |
| `paused` | the same | see `in_play` |

`first_port`, `where`, `scheme`, `in_match`, `players` read the game's memory while the game changes it. They must stand any value they find. **And they must be quick: no `readable()` in them.** It asks Windows about a whole stretch of memory each time (VirtualQuery); at every look at the controllers that took one game from about 115 pictures a second to 7. `ReadProcessMemory(GetCurrentProcess(), g + at, ...)` says no to a bad address as well and costs next to nothing.

**In tests:** a test of the game that starts the renderer or the runtime without `src/game.cpp` has to fill the entries that it needs by itself, above all `scaled_copy` and `card_stop` beside `card_start`. An entry that is forgotten is no error: the effects then simply never begin.

## The lists

Lines in the `.txt` lists: what stands behind `;` is explanation, empty lines count for nothing.

| List | Line | Who reads it | What a mistake does |
|---|---|---|---|
| hooks | `ADDRESS`, hexadecimal: a function of the program that asks the table first, so that `code_ready` and `start` can take it over even from direct calls | `ppu.exe --hooks` | an address at which no function starts is refused with its line |
| patches | `ADDRESS OLD NEW GROUP`, hexadecimal. NEW is an instruction, `first`, `instead`, or a rule for time (`tick`, `turn`, `hit`, `step`, `*f1`, `^f1`, `~f1`, `/r6`, `#r3`; see the head of `tools/ppu/main.cpp`), or `device`: this `lwz` or `stw` reaches a register of a raw SPU (`tools/scan/raw_spu.py PROGRAM.elf` finds them and writes the lines). `hit` asks `code_hook` with the address + 80000000: the game puts 1 into `c.pad0` if the call is to be made. `=NAME` behind the group and lines `ADDRESS hook =NAME`: the list of another version of the game, NAME is the place in the version that the runtime names. GROUP: `ALWAYS`, `FPS` (on unless the rate is 30), `RING` (with TMX_SOUND_RING=16) or `TEST` | `ppu.exe --patches` | another instruction at that place is refused |
| states | made: rows of 44 numbers, nothing of the game | the compiler, into `runtime/src/pipes.cpp` | a list that is named and not there stops the build. Without a list the game learns its pipelines while it is played |
| sizes | made: JSON | `tools/spu/translate.py` | changes the speed, never a result |
| natives | A loop: `IMAGE SHA-1 ADDRESS FUNCTION changes REGISTERS reads REGISTERS`. A whole function: `IMAGE SHA-1 ADDRESS FUNCTION function`, with `jumps` behind it if it may go on at another place. A piece inside a function: `IMAGE SHA-1 ADDRESS FUNCTION until ADDRESS changes .. reads ..`. A place that has to be enterable: `IMAGE SHA-1 ADDRESS entry`. A program that is translated closely: `IMAGE SHA-1 closely`. What the functions look like: the head of `tools/spu/natives.py` | `tools/spu/translate.py`, and the compiler for both halves | another program with that name, or an address without a loop, is refused |
| repairs | `IMAGE SHA-1 ADDRESS OLD NEW`: one instruction of an SPU program (ADDRESS: in local store, as it is linked) and the one that takes its place. For real mistakes of the game only, with the reason behind `;`. The translation has the new word, and the runtime puts it into the image in memory before the first SPU starts (the log says so) | `tools/spu/translate.py --repairs` | another program with that name, or another instruction at that place, is refused |
| images | `ADDRESS BYTES SHA-1 module PLACE ENTRY` or `ADDRESS BYTES SHA-1 policy A00 A00`, hexadecimal: a raw image without a header, as the jobs of a game's own scheduler are. `ADDRESS BYTES SHA-1 job 0 0`: a SPURS job without a JOBCRT header, which may stand anywhere (BYTES: a multiple of 10). PLACE and ENTRY (local store) have to be read in the code that loads it | `tools/scan/spu_programs.py --images` | another image at that address, a place that makes no sense, or an image that overlaps another program, is refused |

Each program has its own hooks and patches. Addresses hold for one version of one program.

**Two switches for the SPU programs**, both set while building:
- `TMX_SPU_TABLES=0` for `tools/translate_game.py` (or `tools/spu/translate.py`): the tables of a compiler's `switch` are not followed. The results are the same with and without; it is there to find out whether a fault comes from that.
- `TMX_FLAGS=-DTMX_SPU_DIVIDE` for `tools/build_spu.py`: an estimate of 1 / x with its second step (`frest`, `fi`) is one true division. Off as made, because the last bits of results become others: the kit's own table is not used then, but the exact version of the code and the interpreter go on using it. Don't use it where two copies of the game have to calculate the same.

**The line at the start of the log** (`runtime/src/brings.cpp`) says what is at work:

    the game brings: 5 hooks, 20 patches, 2 functions taken over, 1 of 1 native SPU loops, 100 pipelines, 21 of 23 functions of game.h, without: card_stop

The numbers of hooks and patches are those of the lists when the program was built. The player's half is made from the copies of the lists in the release; `make_release.ps1` refuses a program that is older than a list.
A list that is not named reads "no hooks"; an entry that is empty is named behind "without:". The game's own test should know what this line has to be.

## A new game in ten steps

"Kit" is the way from the game's folder to the kit, for example `../kit`. Nothing here downloads anything or needs a key.

1. Copy `kit/template` to a folder beside the kit, for example `F:/games/mygame`. Copy it: the kit's own folder is never a game.
2. Decrypt the programs of the disc (with the update, if there is one), the system's libraries and encrypted data files. Put them below `exe`. No keys in the project.
3. Fill in `game.txt`: title, title id, for each program its start path, SHA-1 and length. Check it: `python Kit/tools/game_file.py`.
4. Build the translator: `bash Kit/build_tools.sh`. Then a first look: `python -I Kit/tools/scan/scan_eboot.py`, `python Kit/tools/scan/spu_programs.py exe/game/EBOOT.elf exe/game/spu`. What stands under UNKNOWN is not translated: find out what it is before going on. Four kinds are known: ELF files, SPURS jobs, SPURS policy modules, and modules with a header that says for which place of local store they are linked. A raw image without a header gets a line in the list `images`, once you have read in the code that loads it where it belongs.
   `translate_game.py` also says what it left out: "not translated" instructions and "jumps out of the image".
5. Find out which libraries of the system the program imports. Those that start SPU programs of their own are translated (`[library]`), all others have to be functions of the kit. `tools/nid/names.txt` gives the numbers their names. A program without the block of process parameters is loaded too; its SDK version is ~0 then.
6. `python Kit/tools/translate_game.py`. It says for each list whether it is used. "unsupported" must be 0 for every program.
7. `python Kit/tests/syntax.py`: do the kit and the game's sources fit together? Then build: `build_game.py`, `build_spu.py`, `build_runtime.py` in `Kit/tools`. After an update of the kit all three again: the translated code and the runtime share structures, and `build_runtime.py` refuses libraries that were made with other headers or are older than their code (`tools/built_with.py`).
8. First start: `build/runtime/tmx.exe` with `TMX_SECONDS=60`, `TMX_LOG=FILE`, `TMX_HIDDEN_WINDOW=1`. Read the log from the top. The first call that is missing stops the program and is named. Write it in the kit, with a test, without the game's name, and start again. `python Kit/tools/make_exe.py` puts PROGRAM.exe into the game's folder, for a start with a double click; saved games are then in `Saved Games\PROGRAM` of the Windows user, settings in `user`, the log in `build/run/log.txt`.
9. When it draws: record frames (`TMX_CAPTURE`) as test material. Play; then `shader_states.py` for `[pictures] states` and `sizes.py` for `[spu] sizes`. Add functions to `src/game.cpp` one at a time, each with its reason.
10. Write `tests/kit_words.txt` and run `python Kit/tests/clean.py`: nothing of the game may stand in the kit. Then the setup and the release: icon, `README.txt`, `launcher/build.py program tests`, `make_release.ps1`.

A change of the kit for a new game must not change an older one: its generated code stays the same bytes, and its tests are run again.

## Games between PCs
Only for a game that brings the rest: the answers of the servers it used to talk to. The whole way, step by step, with a finished example: `features/two-copies-play-together` beside the kit. Read the head of both files first.
| File | What it gives |
|---|---|
| `runtime/src/net_wire.h` | `net_online(on, name)`: the console has a cable and `name` is signed in. `net_listen(port)`, `net_accept`, `net_take`, `net_give`, `net_drop`, `net_wait`: servers inside the program, which the game reaches at 127.0.0.1. `net_out` and `net_in`: the game's packets to and from other players. `net_friends(names)`: who counts as a friend and is there. `net_invite` (yours: the player invites somebody), `net_invited`, `net_uninvited` (somebody invites the player, and takes it back) |
| `runtime/src/copies.h` | the one real socket. `copies::start({ game, name, friend_address, port })`: copies with the same `game` find each other on the local network, or at `friend_address`. `about(text)`: what the others may know, for example of a hosted game. `neighbours()`, `tell(ip, text)` (arrives once and in order), `hear`. Set `net_out = copies::packet` once |
| `Options::only_here` | for tests: two copies on one PC, on 127.0.0.1 only, so Windows' firewall does not ask |
| `copies::play_with(ips)` | the game gets packets of these neighbours only. Without it everybody who found this copy can send bytes to the old game's own reader, also somebody who was refused: say who was let in, and the host that this player joins |
| `copies::stay_here()` | online play is switched off while a second copy on this PC still needs the link: nothing goes out of the PC any more and nothing from outside is listened to |
| `Options::same_numbers` | a neighbour has the same address in every copy. For games in which the host tells its guests where the others are |
| a packet to 255.255.255.255 | reaches `net_out` once, with `NET_ALL`, and `copies::packet` sends it to all neighbours. A game with a LAN mode of its own finds its games that way, without any server |

Split-screen for such a game: `runtime/src/second.h` (the second copy of the program and its half of the window) and `runtime/src/input_second.h` (which controller is whose). The port does what belongs to the game: `one_player(true)`, `second_wanted` while somebody may join, `second::begin` when `second_state().joined`, in the second copy the way through the menus into the first one's game, `second::plays()` there, and `second::end()`, `second_end()` when it is over. Both copies use `Options::only_here`, so nothing leaves the PC. The HDR settings of the first copy go over to the second one by themselves.

HDR (`hdr.h`) keeps the light above white only if the port says what kind of scene the game has, before main begins: `gpu::scene_two_samples` (8 bits, two samples a pixel), `gpu::scene_curve` (8 bits, stored with the curve of sRGB), `gpu::scene_marked` (a plain 8-bit picture whose end the game marks) or `gpu::scene_tone` (16-bit floats, brought into 8 bits by one last draw). All are explained in `gpu.h`, and only one of them goes at a time.

Rules: off until the player turns it on. Everything that comes from another copy is foreign data: make numbers of numbers and check texts before the game gets them. Give every player another name, for games tell players apart by it. A number or a name proves nothing: let an invitation carry a secret (`copies::random()`) and ask for it at the door. The host's PC must be reachable over UDP for play over the internet.
