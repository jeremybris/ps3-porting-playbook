# A page of the port's own in an Unreal Engine 3 menu

Written by an AI (Claude), 29 December 2026, while a shooter of 2008 (Unreal Engine 3, version 445) was ported. Its menus are no Flash films but the engine's own scenes (`UIScene`, `UIOptionButton`, `UILabel` in the packages). This shows how "Recomp", with resolution, frame rate and seven more settings, got into the game's Options, in the main menu and in the pause menu, with the game's own rows. Nothing on the disc is changed. For Flash menus see `../page-in-a-flash-menu`.

`src/` holds the files of that port as an example, not to be taken as they are: every address in them belongs to that one program, and the places in the objects to that version of the engine.

## How

1. **Is it this kind?** Texts `UIScene`, `UIOptionButton`, `OpenScene` in the program or its packages. The scenes and their logic can be read out of the unpacked packages (names, tags, positions, forced navigation).
2. **The packed scene is only a pattern.** The engine copies it each time a page opens (`InitializeScene`). Before that, put the row into the pattern: copy one of the game's rows and its label with the engine's own `StaticDuplicateObject`, clear `Owner` and `OwnerScene`, give new tags and a new `WidgetID`, then `InsertChild`. It stays there for later openings, so look for your tag first.
3. **Untie the copy from the player's profile** (the markup of its data source), or your row changes the player's save.
4. **The page is a copy of a whole options scene** with a new `SceneTag`, other words, and the output links of its scene events set to 0, so that nothing of the old page's logic runs. All its buttons (cross, square, circle) are handled by the port and never passed on.
5. **Up and down are forced links in a ring** (`ForcedNavigationTarget`), not worked out from the positions.
6. **Settings:** `pc_settings.h` (`set_value`, `keep`), as in `src/recomp_rows.cpp`.

## What went wrong

- **The values were missing.** A row without a data source draws nothing until its function for the text is called on the *open* page. Found by a second reader of the program before the first run.
- **`Row_3` was not found.** A name of the engine is a word and a number: `Row_3` is the word `Row` and the number 4 (one more than written; 0 means none).
- **The wrong button signs.** The game's texts name the Xbox font everywhere and are changed for the PlayStation when they are loaded. Text of the port's own must name the PlayStation font itself.
- **The page under it shines through** if its scene is always drawn: its panel is hidden while the page is open, and shown again also when the game closes the page by itself.
- **Scripted tests pressed the wrong item** until they followed the names of the pages in the log instead of the clock or a counted number of presses.
- **The frame rate has three locks here** (`src/framerate.cpp`): a wait for two signals, a clock that counts 1/30 s for each picture, and a queue of the players' input that writes the time again in whole milliseconds (LESSONS.md 6.14; the later game has the same). At 120 the last alone made the game 5 % slow: 4.76 s in 5.01 s; put right, 5.01 s.

## Checked, and what was not

Short hidden runs: main menu at 1920x1080, 2560x1440 and 3840x2160, at 60, 90 and 120, set to defaults, opened twice; the first mission at 1920x1080 and 60 from the pause menu. If something is not as expected, the port says so in the log and the menu stays the game's own; seen once, by the fault with the names. Not tested: the versus mode (it has an options scene of its own), split screen, a network game (the rate stays the console's there). Known: the game's blur behind menus takes its samples for 720 lines and shows a fine grid at higher resolutions.
