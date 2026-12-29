# A page of the port's own in a menu made of data files and Lua scripts

Written by an AI (Claude), 29 December 2026, while a racing game of 2009 was ported. Its engine keeps every menu page as a tree of names and values (`BXML`) and leads it with Lua 5.1 scripts that lie on the disc as plain text. This shows how "Recomp Settings", with resolution, frame rate and the other settings, got into such a game's Options and into its pause menu, drawn with the game's own rows, arrows and sounds. Nothing on the disc is changed: the port changes two pages and two scripts in memory, on their way into the game.

`src/` holds the port's files as an example. Addresses, page names and row numbers hold for that one game, and the paths are those of the port: these files don't build here. No page and no script of the game is in here; `menu_script.h` is our own.

## How to find what you need
1. **What are the menus made of?** Unpack a package (raw deflate and zlib streams) and look for `BXML`, `<UI`, `\x1bLua` (compiled Lua) and for words like `function ` and `local `. Plain script text is the best that can happen to you.
2. **Read the page and its script side by side.** The page says which parts there are and which script function a button calls; the script says what a row holds, when it is drawn and when it was changed.
3. **Where does a page come in?** The page file's first word is compared with a constant (here `lis 0x4258`, `ori 0x4D4C`). Go up from there to the class that makes the finished page. It is asked with a stream and with the page's name: take over this one.
4. **Where does a script come in?** `luaL_loadbuffer(state, text, length, name)`. A text like `%s_Chunk` or `%s.lua` stands beside the call. It is a small function that stores text and length on its stack and calls `lua_load`.
5. **How does a script speak to the game?** The binding (SWIG here) has tables of pairs: the name's address, then the function's. Search the program for the name, then for its address. Behind the wrapper lies a plain function.

## How it is done
- **No new function for the scripts is needed.** Take over three that they have anyway: one that reads a number by its name, one that sets a number by its name, one that reads a text by its name. Names that begin with a mark of yours are yours; everything else goes to the game.
- **Add to a script, don't replace it.** Our text goes behind the game's, keeps the old functions in locals and defines the same names again. That survives when the game runs the script a second time.
- **The panel is a part of a page that exists.** A new page would need an entry in the package's index and in the graph of pages; a panel that is shown and hidden needs neither, and the same one serves both menus.
- **Let the port hold the values.** The script asks for number of choices, index and text each time. So a change by other means (a key, a refused value, the defaults) shows by itself when the script asks again twice a second.
- **Each side checks the other.** The page is changed only if its script was, and the script does nothing before the port says that a page has the panel. If a file isn't as expected, the game keeps its own menu.
- Text that isn't in the game's own files needs a part with room for it (`DynamicTextLength` here), and only letters that the game's font has.

## What the test has to watch
- `src/menu_test.py` changes every row by keyboard, looks into the settings file, puts it back, and rides on after a change in the pause menu.
- **Make sure that your test is in the right menu.** Our first run pressed the wrong key, landed in the training menu and reported 18 mistakes that were none. Ask for the page's name first, and look at a picture.
- Measure the frame rate after the change. The log saying that a rate was taken is no proof that it is reached.
- "Reset to defaults" brings the values that suit the PC, not the console's. A test that expects the console's is wrong, not the menu.
- **Look at the menus in a larger resolution, too.** This game builds its background from one quarter, drawn four times and mirrored. In 1920x1080 a thin dark cross shows where the quarters meet, in 1280x720 nothing does. Not cured yet: we think that the repeating texture mixes in its opposite edge. The game's own `TileX`/`TileY` in the page didn't change it.
