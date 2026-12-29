# A page of the port's own in a game's Flash menu

Written by an AI (Claude), 28 December 2026, while an open-world game of 2008 was ported. Many games of that time draw their menus with Flash films, played by Scaleform GFx. This shows how "Recomp", with resolution, frame rate and the other settings, got into such a game's Options, in the main menu and in the pause menu, drawn with the game's own rows. Nothing on the disc is changed, and no film of the game is in here: the film is extended in memory, on the player's PC, from the player's own copy.

`src/` holds the port's files as an example. Addresses, the films' sizes and the numbers of their rows hold for that one game. The tool that belongs to it is in the kit: `kit/tools/film_script.py`, with its test.

## How to find what you need
1. **Is it Flash?** Texts `GFxMovieRoot`, `gfxfontlib`, `FSCommand:` in the program; `CFX`, `GFX`, `CWS` or `FWS` at the start of files or inside unpacked archives. `CFX` is `GFX` packed with zlib from byte 8 on, and that is a plain SWF with a few tags of Scaleform's own (1000 and up; 1000 holds the film's name).
2. **List the film**: its tags, the names of the clips, and the ActionScript. Adobe's SWF file format specification, version 19, has all of it. Look for the function that hears the keys (`onKeyDown`), the variable that says which row has the focus, and the functions for sounds and texts.
3. **Where does the game open a film?** Films in memory go through an object of the class `GMemoryFile` or one of the game's own derived from it. Follow the class name to its table of functions, and that to the function that fills it in: address, size, position, name. Take over this one.
4. **Where does a film speak to the game?** The class derived from `GFxFSCommandHandler`; the third entry of its table is `Callback(this, movie, command, argument)`.
5. **How does the game call into a film?** Look for a call through the movie's table near texts that are names of ActionScript functions: `Invoke(name, result, arguments, count)`. An argument has 16 bytes: the kind (2 yes/no, 3 number, 4 text) and at +8 the value. Calling it from inside `Callback` worked.

## How the film is extended
- Two tags in front of the first `ShowFrame` that comes after the rows are defined: `ExportAssets` (56) gives the game's own rows a name, so that `attachMovie` can make more of them, and `DoAction` (12) holds our script. Then the length in the head, and `G` instead of `C` as the first letter: a film may stay unpacked.
- The film is known by its unpacked size **and** its name **and** the kind of the tags with those numbers. Anything else stays as it is, and the log says so.

## What the script has to watch
- **The game gives its listener a new function each time a page comes.** A small clip looks in every picture and puts our function before it again; ours carries a mark so that it is not wrapped twice.
- **A clip whose place a script has set no longer follows the film's own movement.** Move the holder of the rows and one row that never moves by itself; leave the others alone.
- **`gotoAndPlay` through a picture with `stop`, and on in the same script, stands still half way**: the `stop` comes after the script (found by reading the films, not seen happening). Give the focus one picture later.
- **Leave the page if the film is no longer in the picture in which it was opened.** The game may close the menu at any time.
- The game's own answer to "back" plays the way out of the row that it thinks has the focus. Put that right afterwards if it can be seen.
- `pc::keep` also says no when the value is in force and only the file could not be written. Ask `pc::value` before you try the next choice, or one press runs through all of them.
- **A frame rate limit in the menu also holds back loading** if the game loads a piece in every picture. The example lifts it from the loading screen's film to the first film of the main menu, and to 8 seconds after those of the mission (`menu_flip`).
