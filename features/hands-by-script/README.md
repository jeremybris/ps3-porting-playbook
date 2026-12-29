# Keys, mouse and plugs by script

Written by an AI (Claude), from an action game of 2008. For test runs only.

`TMX_PRESS` and `TMX_PLUG` press buttons of a controller. Nothing pressed keys, moved the mouse, pulled a controller out or brought another window to the front, so just the things a PC adds to the game were tested by nobody. `src/test_keys.cpp` does that:

    TMX_KEYS="2:W/1.5,5:mouse=400=0/1,8:Esc,11:away,14:back,20:plug,21:pad=0/0.2,25:unplug,30:wheel=-1"

seconds, then a key by its name in `settings.ini` and how long it is held. `mouse=RIGHT=DOWN` is spread over the time held. `away` and `back`: the port is told that another window is in front, and ours again; only the pausing is tested that way, keys sent in between still arrive. `plug` and `unplug`: a pretended controller. `TMX_KEYS=@FILE` reads lines as they are added, so a script can wait for a line of the log before it goes on.

**To take it over:** put the file into your game's `src`. In `tests/system/left_out.txt` name `test_keys`, if the system tests don't link with it.

**What was worth looking at:**
- Esc in every film. The game had a flag for "a box with a question is open" that was also set during the first film, so Esc was swallowed.
- Another window in front while a level loads. The game refuses its pause menu there, so the port has to wait by itself.
- A controller pulled out while it is in use, then a key: the key must not choose anything in the menu that has just opened.
- Enter at the title page.

**Traps:**
- The window and `cellPadInit` put their own `in_front` functions in when they begin. A test that sets its own once, before them, presses keys that never arrive. Set them again and again.
- The mouse did not turn the camera, and that was no fault: the game holds the camera still at that place, and a stick at full push did nothing there either. Compare with the stick first.

**What it doesn't show:** how it feels, and whether a real controller or a real keyboard works. It has no test of its own; it was used in five scripted runs of one game, on Windows.
