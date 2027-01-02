# Lessons: mistakes that cost time

What happened, why, and the **rule** we took from it. "(our conclusion)" means not proven.

## 1. The graphics card and the PC

**1.1 Test mistakes reset the graphics card.** Tests that build wrong shaders or addresses on purpose ran on the real card: more than 30 driver timeouts in one night, and a slow desktop until a restart.
**Rule:** no planted mistake that can hang, or reach outside its memory, runs on the card. Check those on the processor or by validation messages. Every shader loop has a fixed upper limit.

**1.2 It happened again hours after we banned it.** The ban was a text, and the test list wasn't read before it was started. **Rule:** the queue enforces bans, not a document. After one lost device, stop everything and look for the cause.

**1.3 A lost card said nothing.** Only "sending commands failed". **Rule:** the report about a lost device (last commands, memory just freed, the driver's fault data) belongs in the first version of the renderer.

**1.4 Memory given back while the card still used it.** **Rule:** tell the renderer first, wait for the card, then free it.

**1.5 The desktop became slow, and we said the PC was fine,** because we had only looked at processor load. Ended programs were still held by the driver. **Rule:** believe the report. Measure what a person feels: the desktop's frame rate, the disk queue, stuck programs.

**1.6 Drives filled up** by 50 to 100 GB an hour from run folders. **Rule:** look on the first day at what one run leaves behind, and let the queue delete it. Never delete through a junction: the real files go too.

**1.7 One hanging program held the queue.** **Rule:** every run has a time limit, and a run that hits it says "this is not a result".

**1.8 Long runs with Vulkan's validation layer all failed,** 8 of 8, while runs without it were fine for much longer. We don't know why. **Rule:** use the layer for short runs and recorded frames.

**1.9 The game's own setup started 32 compilers** and starved everything beside it. **Rule:** every program that compiles, the shipped setup too, reads one limit.

**1.10 The virus scanner deleted our test program,** three times. **Rule:** if a program vanishes, look there first. Never switch the scanner off by script.

**1.11 The start took a minute longer than the day before, in `vkCreateInstance`.** Intel's driver (32.0.101.9261) keeps one store of shaders for each program NAME and reads all of it at every start. Several ports and all their test runs were called `tmx.exe`; that store had grown to its limit of 512 MB and cost 57 seconds. Under a name of its own the same program starts without that minute. **Rule:** a port has a program name of its own from the first run on, also in tests.


## 2. Measuring

**2.1 The same program was once faster, once slower.** Other programs, other clocks, other starting places. **Rule:** compare in turns, A B A B. Best: switch the variant inside one running program every 1.5 seconds. Never compare with a number from another day.

**2.2 Means hid stutter.** The mean was 33.69 ms, but 26 frames took over 42 ms. **Rule:** always give the slowest 1 % and the longest frames.

**2.3 Good numbers hid uneven motion.** FPS, slowest 1 % and longest frame were all fine, yet a player at once felt the game "speeding up and down". Each of those numbers looks at the time between frames. The eye sees where things are, against the moment they are shown.
**Rule:** for each frame, record the time step the game was given, how far camera and player moved, and when the frame came out. The cause in our first game is still open.

**2.4 The first guess about the slow part was not enough.** **Rule:** make the map of one frame before optimising anything.

**2.5 Endless comparing** of variants that differed by 0.1 %. **Rule:** write down before the first run what would decide it, and how many runs are allowed.

**2.6 One run is a hint, never a number.** We had to take several figures back. If two runs of the same program lie further apart than the difference you ask for, the answer is "not known", not "about the same".

**2.7 Our best figure for watts came from a version that left work out.** **Rule:** beside every number for speed or watts stands a count of the work done.

**2.8 The PC had gone to standby, and the tests ran on.** With Modern Standby programs keep running with the screen off, only throttled: starts took minutes, the graphics driver did not answer in time, and it looked like faults of the port. **Rule:** before a time counts, look into the system log (Kernel-Power, event 506: standby begins, 507: it ends), and throw away what lies between.

## 3. Tests that prove nothing

**3.1 Steps said "right" though nothing had happened.** Three long drives "passed" after the car was lost. **Rule:** each step states a minimum of work, such as seconds in a match, and fails below it.

**3.2 A count that nobody feeds always says zero.** A script counted sound gaps by a log line that this build never wrote. Zero looked like good news. **Rule:** a count of faults has to show in the same run that it can count. "Found nothing" and "did not look" must never print the same.

**3.3 Random numbers from a tame range.** A native routine was wrong for shading values above about 2,900. The test drew values up to 3. **Rule:** random tests go to and beyond every limit in the code.

**3.4 Planted mistakes "noticed" by the linker,** or by a test that was always red. **Rule:** first the right program passes each test alone. A planted mistake counts only if it compiled and the test itself refused it.

**3.5 Two truths.** The button test had its own table of keys, the game used another. **Rule:** a test uses the program's table, not a copy.

**3.6 Rare faults were called bad luck.** One freeze came once in about 800 to 1,500 starts. **Rule:** count every start in one table with version, load and result. Say "seen M times in N starts", never "gone". For a fault you found, make a build that provokes it, and try it without and with the cure.

**3.7 "Fixed" in the notes, not in the project.** **Rule:** "fixed" means in the main tree, with a test that fails without the fix.

**3.8 Key presses by the clock came too early** on a busy PC. **Rule:** scripted input follows the log or the game's state, never the clock.

**3.9 A larger resolution "passed", but nothing was sharper.** **Rule:** test the aim, not only the switch.

**3.10 Most red steps were faults of the tests.** About 23 of the last 28. The scripts ran together for the first time in the big round, at night. **Rule:** run each step once against a known good build first.

**3.11 A random test missed a shortcut's fault,** because its memory was so small that every page was watched at once. **Rule:** a random test needs room that nobody has touched yet.

**3.12 Ten runs refused to start and nobody noticed for an hour.** Windows takes `F30a` and `f30a` for the same folder. **Rule:** a series says at its end how many of its runs exist.

## 4. The game's threads against ours

Most of our hardest faults come from one difference: on the console some steps are "practically at once". On a PC any thread can lose its processor in between.

**4.1 The start that hung.** We reported a frame as shown before we had read the commands behind it. Separately, the game overwrote a jump on which our reader still slept. 9 of 12 starts hung without a frame limit, 0 of 72 after the fix.
**Rule:** report only what is read and done. Wherever the game writes over something the chip has "surely" read, wait for the reader.

**4.2 The cure gave up after 0.1 s,** too short under load. **Rule:** a wait that gives up needs a long limit and a loud line in the log.

**4.3 A lost wake-up.** A value was compared and read in two steps. **Rule:** compare the value that was read once. Every sleep can be woken by the thing it waits for, and has a time limit as well. It came again much later, between the translated programs themselves: a film's handler thread slept for good though work was reported, and the game waited for the film's thread. Each side stores its own flag, passes `lwsync` and loads the other's flag. We had translated `lwsync` to nothing, because x64 keeps every order that it promises. But it does not promise this one (store, then load), and the system's SPURS library counts on it all the same. On our PC both sides missed each other in 2 to 8 % of rounds in a tight test, and in the game once so far, after hours of runs. **Rule:** `lwsync` is a full barrier in the translation, like `sync`. If a thread sleeps for ever, read both flags: if both are set, a load overtook a store.

**4.4 A fixed sleep instead of a real wait** made loading take 2.5 to 10 s instead of 0.1 s on the Deck. **Rule:** wait for the event itself.

**4.5 Our runtime put a computing SPU to sleep.** "No command for a while" was taken for waiting, but a sound decoder gives no commands either. A 5 ms job rested up to 5.5 s. **Rule:** conclude "it waits" only from something the program did.

**4.6 A freeze inside the physics library's job queue.** A helper finds nothing to do and signs off a moment later. If the main thread adds a job in that gap, it still counts the helper, starts nobody, and waits for ever.
**Rule:** ask every job queue: who still counts somebody that has already gone? Our cure is a net: the waiting thread looks every 2 ms whether a job lies there and nobody is counted. In a test build that holds every helper in the gap it saved the game 21 times in one match.

**4.7 Memory that is used again after a fixed number of frames is a clock.** While loading, the game started SPU jobs whose descriptions it overwrote two frames later. On the console two frames are 67 ms, at 144 FPS they are 14.
**Rule:** look for work that is started and never waited for. The higher the frame rate, the closer it gets to the edge.

**4.8 A wait that counts jobs is no wait.** Our first cure for 4.7 waited until "as many jobs are done as were pushed before". A later job that ended first was counted in place of an older one. **Rule:** a counter says how many, never which. Wait for all of them, or for the very job.

**4.9 The compiler removed the game's waiting.** A loop that reads a word again and again, with an empty delay function in it, became a single read. It crashed far away from there. **Rule:** protect such loops from the first translation on.

**4.10 The game's own mistake looked like ours.** The second game sometimes stood still in one kind of place. One of its SPU programs gives back a memory block that doesn't exist. Mostly that does no harm, by chance.
**Rule:** for a standstill, record the state from the start and look for the **first** wrong state, not at the moment it stops.

**4.11 With a dump solved, without one not.** One freeze was explained within half an hour from a full dump. A sound fault left only a log line and is still open. **Rule:** never end a standing game before a full dump, with SPU memory and stacks. A watcher should do this by itself.

**4.12 A short sleep was long.** `usleep(40)` really took about 515 microseconds. **Rule:** measure the system's sleeps on the first day.

**4.13 A game without a lock relies on the chip being quick.** The second game writes its menu into the same memory for every frame and only sleeps a little before. We read it 10 ms later instead of 1, and 1 frame in 150 was torn. **Rule:** the time from "commands released" to "vertices read" is part of being right, not only of speed.

**4.14 The whole game was silent, and nothing reported an error.** Its sound engine is a chain of SPU jobs. Sony's job manager copied each next job over the one before with plain loads and stores, and we only noticed programs that arrive by a transfer, so the old job's translation ran again and again on the new job's data. **Rule:** a program is what stands in local store when it begins, not what was loaded there last. Compare it at the beginning.

**4.15 The game's own guard was wider than its buffer, and had a gap.** Two SPUs make the triangles in batches, each into a ring of its own, and the batches go to the chip in order. When one SPU got no processor for a while, the other filled its ring with batches that nobody could release and waited for the chip, the chip waited for the missing batch, and the picture stood still for ever. The game has a guard, "at most 64 batches past the last one released", and it failed twice over. The ring holds fewer than 64. And the guard is not asked at all while the other SPU holds the lock of the release: an SPU that loses its processor just then lets the other one run on without any limit (in the memory of two hung runs: 75 and 87 batches). On the console both SPUs keep running, so neither should show (a guess: we have not measured it there).
We first repaired only the 64, paused the SPU threads at random, saw 600 pauses go well and took it for cured. It was not: random pauses hardly ever fall inside a lock that is held for a moment. A pause exactly there (`TMX_HOLD_LINE`, 60 ms at every 500th time the lock is taken) hung the untouched game at the 6th pause and the half repaired one at the 11th. With both places repaired it went through 1200 in the same time.
**Rule:** for each guard of the kind "at most N ahead", work out whether N fits what lies behind it, and look for the ways around it. Do on purpose what the system does by chance, and do it at the worst place, while a lock is held, not only at random. A cure for a rare hang is unproven until the old program hangs in the test and the new one goes through many times as many pauses.

**4.16 Two threads wrote into one list of graphics commands.** A game stood still in some of its starts: the picture went on, but the main thread waited for ever in `cellGcmFinish` for a marker that never came. A second thread draws the start-up picture while the main thread sets up its tiles, both write into the same command list, and the game has no lock there. So a marker can be written over. The console needs a few milliseconds for the tiles, and the two rarely meet. Here the first wait lasted as long as the start of Vulkan, both threads went on at the same moment, and our short sleeps were longer than asked for. We had put three such starts down to a PC in standby.
276 starts without the card showed nothing, though most of them had longer waits on purpose. Then a test build let the main thread write markers for 1.5 seconds at that place: 23 of 24 starts lost some, and with a lock around both none of 24 did. That the starts that stood still were this very fault is our conclusion, from the place and the moment. The cure is in the port, not in the kit: while the main thread is at its tiles, the other thread leaves a picture out. In eight real starts with the card after that, the two threads met there every time, and all eight went on.
**Rule:** when a thread waits for a marker while pictures go on, ask who else writes into that list. Don't wait for a rare fault: repeat the suspected step thousands of times in a test build, and compare without and with the cure. And a stopped start is a result until its place in the log says otherwise.

**4.17 A line that counts as there at once came in pieces.** A game leaves room in its graphics commands, puts a jump to itself (a gate) at the beginning of the room and of every 128 bytes in it, and lets an SPU write over them. It relies on such a line being there in one step. We copied it from front to back, so the gate could be open before the rest had come, and the reader took the commands of an earlier picture for new ones. A test that widens the gap shows it a few times in 100,000 lines. The game stopped in 3 of its runs, 1.5 to 2.5 minutes after the start, each time with another message, and ran through in others. Our first cure, for a fault that we had only read in the code, was for something else.
**Rule:** what the console does in one step needs an order here: whatever lets somebody in goes last. Write the reader's last jumps and the writer's last places into the log of such a stop before you guess. Here it showed that the wrong command was already a right one a moment after it had been read, so somebody was still writing.

**4.18 Less load made fights slow.** Raw SPUs watched a count of jobs without a pause. We let them sleep until the game raises it. But it does so in two places, and only one of them woke the SPU. In a fight the queue behind the other filled up, the game slept 30 ms at a time for it, and 34 pictures in a row came at 7 a second.
**Rule:** search the whole program for **every** store that writes the word. A profile shows mostly the common one (our conclusion). Test in a fight too.

**4.19 The buffer was named as "in use" too late.** A renderer with two sets of buffers lets the chip write the name of a set to a label when it **begins** a picture, and 0 when it is done. Before it fills a set again it waits until the label does not name it. On the console the chip begins at once. Here the first picture of a level took 0.4 s (pipelines). The game was two pictures further on by then, the label did not name the old set yet, and the new commands went over those that had not been read. It stopped in 7 of 8 starts that got that far, at different places, each time behind a jump into such a buffer. The game also counts its pictures at a second label. Waiting for that number first, and only then for the name, closed the gap (no stop in 2 starts so far).
**Rule:** a label that says "busy" proves nothing before the reader has got there. Look for a count beside it that only goes up. And keep the time of each reserve, fill and hand-over in memory, to be shown at the stop: that settled in one run what reading the code had left open.

**4.20 The jump back that nobody had marked.** A program ended with "longjmp to …, which this thread has not set" when the game wanted to go back to its menu after an error. We had taken `setjmp` for a function that is called. In a program with several TOCs the linker puts a stub in between, which ends with a plain jump to it, and 8 of the 9 places that set a mark went over that stub. In the story of the same game the fault was there too and had not shown, because nothing had gone wrong there yet.
**Rule:** whatever the translator treats specially by its address (`setjmp`, `longjmp`, a hook) has to be found through the linker's stubs too. The translator now says how many stubs lead there, and names every jump to it that it does not understand. **And a port that is out already does not get this by itself:** a second game had been published two days before, translated without it, and stopped in a player's mission when one of its scripts failed, which the console plays over. After a fix in the translator, look which published ports it touches (here: does the program use `setjmp` over a stub?), and give them a test that makes such an error happen.

**4.21 The installation that was over too soon.** At its first start ever a game makes its data folder, says "installing" to its menus and "installed" a moment later. Its first page has a timer that loads the next pages. On "installing" the game leaves that page at once, and the timer goes with it. The console was slower than the timer. Our folder was there first, so the notice "Installing Game Data" stayed for ever, with 30 pictures a second and without any error. The second start was fine, because the folder was there.
**Rule:** always test a start with an empty user folder too, and one that follows it. When everything runs and the game still waits, look for its own scripts: here they were readable text in the packed menu files and gave the answer in minutes. We leave out the word "installing", because nothing is installed.

**4.22 The game rested to spare a disc that isn't there.** Every 40 s the picture stood still for 0.4 to 0.8 s in the menus of Rainbow Six Vegas (Unreal Engine 3), just when the film behind them began again. The calls of all threads, written down every 20 ms, showed the drawing thread waiting for a piece of the film, while the game's file thread slept: nobody was working. That thread goes round its open streams and then rests for 1.5 s, to save the disc's head some ways. The jump back to the first picture throws away what was read and starts no new round, so the film waited for the rest to end. The console runs the same code, so it may well stand still there too; we have not looked. Now a new round begins at once while somebody waits for a stream that has a rate and nothing left. With the cure, five restarts in three runs had no late picture; the same build without it stood still at both of its two, 627 and 421 ms.
Two tries misled us. The first cure looked at the stream when the reader came in, where the piece that it gives back still counted, and never acted. The next comparison looked like a success, but the run without the cure had no hitch either: the PC was busy, the game began later, and every run ended half a second before the film did.
**Rule:** when a thread waits and nobody works, look for a rest that the game takes on purpose, and what it is meant to spare. A cure says in the log when it acts, and it counts only if the run without it shows the fault at that place.

**4.23 Good news that came before the facts.** Two of about forty short runs stood still for good, and only while the PC was busy with something else. A speed test had shown them as "too few pictures", and we almost put that down to the busy PC. Our reader of the graphics commands told the game "the flip is done" and stored its new place a moment later. When Windows took it off the processor just between, the game looked at the old place, released two pictures more, and the end of the queue was where the reader stood.
**Rule:** publish the state first, then the news about it. A run that measured nothing is a finding: read its log before you repeat it. When you suspect a gap between two lines, plant a pause there: a fault of one run in twenty then comes at once, and the cure can be proved.

## 5. Pictures

**5.1 One register was ignored and everything was too dark.** **Rule:** log every unknown register with its first value, also harmless ones. The chip starts with the library's values, not with zeros.

**5.2 Letters missing for half a second,** because only samples of a texture were compared. **Rule:** no samples. Let the system report written memory, and look **after** a wait, not before it.

**5.3 Hunting a fault that the console has too.** The camera sinks into the ground on a PS3 as well. The other way round, a black floor looked right until footage showed a lit one. **Rule:** compare with the console first, level by level.

**5.4 "The newest value there is" was good for the sun and wrong for characters.** Visibility answers were allowed to be one frame old, and characters vanished. **Rule:** what the game reads itself is exact. Save the waiting by answering all questions at once.

**5.5 Reading beyond memory gave zeros without a word,** and the world turned blue. The chip adds addresses in 29 bits. **Rule:** no address outside memory without a line in the log.

**5.6 "Colour lies there, so depth is off" was only half of it.** With every colour masked, the depth is what that memory gets: a shadow map. **Rule:** a shortcut for a contradiction in the registers names both cases and tests both.

**5.7 An empty texture slot points at address 0, and that can be the screen.** We fetched the whole picture back from the card for 128 bytes, five times a frame. **Rule:** list every wait for the card with its cause, also when the speed is still good.

**5.8 The expensive part was not drawing.** Of 26 ms, 15 went into bringing pictures back, asking about written pages and destroying images. **Rule:** sample the drawing thread before making draws faster.

**5.9 Values change between the pieces of one draw.** The same small object three times, each with its own place. We drew at the end, with the last place for all three. **Rule:** when something changes while pieces are waiting, draw the pieces first.

**5.10 "Alpha is 0" means "0 or less".** A target without floats cuts to 0..1 before the comparison. We compared the raw number, and a whole kind of object vanished. **Rule:** compare as the target stores it.

**5.11 After a change that must not change pictures,** draw the same recorded frames with the old and the new renderer and compare to the pixel. It takes a minute and says more than any look.

**5.12 A memory a little larger than the largest program.** The chip keeps 544 instructions for vertex programs, one program has 512 at most. The second game loads 527 at once. Ours went round and spoiled the first program, so a floor was missing in one level. **Rule:** a counter that goes over the end is a line in the log.

**5.13 A missing thing is found by its picture.** Put all textures that a recorded frame uses on one sheet, with the draws that use them. The thing was there, so it was asked for and lost by us, not forgotten by the game.

**5.14 One piece of memory, two shapes.** Shadow maps and glow share it in every frame. **Rule:** what is cleared or wholly overwritten needs nothing from before. The rest can change its shape on the card.

**5.15 All white, and right as soon as we looked.** A scene was far too bright, but every recorded frame showed it as it should be. Recording writes all targets back to memory, and one of them was a single pixel: the mean brightness, which the game's processor reads without telling anybody. **Rule:** if looking at a fault makes it go away, ask what the looking does besides. And test the repair without the tool that hid the fault.

**5.16 An old answer belonged to another lamp.** A count of visible pixels that wasn't there yet was answered with the count that its place had held before. But the game gives the places to its lamps in turn. 1,748 of 2,395 late answers were wrong by more than a fifth, the glow became far too strong, and the picture went white beside a fire. **Rule:** an old answer may only stand in for a new one if both belong to the same object. The same address doesn't prove that.

**5.17 The emulator looked brighter, and it was the screenshot.** In a dark place the emulator's window was about twice as bright as ours, and hours went into looking for lost light. The display was in HDR mode: Windows then lifts ordinary windows to its own white level, and a capture of the window (PrintWindow) had that lift in it, 4 times in linear light on that PC. Our pictures were written by the renderer and had none. Undone, both were the same within a few of 255. **Rule:** before comparing brightness, compare a picture that must be the same in both, such as the title screen. If all of it differs by one factor in linear light, the capture did it. Work the factor out from that picture, undo it, or switch HDR off for the comparison. The white level that Windows reports later need not be the one of the capture.

**5.18 Every hitch had the same cause, and the files held the answer.** On the first visit a level stood still for 3 to 13 s in all, a tenth of a second at a time. Nearly all of it was pipelines made while a draw waited, because the programs had never been seen: the kit looked for them in one kind of archive only, and this game keeps them in level files that are one stream of zlib each. Two steps showed it: unpack one such file, and search it for the head of a card program (`CGB`, or 00 00 1B 5B and 00 00 1B 5C). Another part of the long pictures was our own test, which saved a screenshot at that moment.
**Rule:** if the log says that only a handful of programs were found before the start, the search has missed the game's files. Look inside every large kind of file for the head before you hook anything in the game's code. Measure hitches without screenshots.

**5.19 Ruled out with the wrong memory.** A picture was milky. The fog pass was found by reading the recorded frame's programs without a graphics card, and its ramp seemed to add next to nothing, so it was struck off the list. The ramp had been read at the right number in the wrong memory: a texture's offset counts in the card's memory or in main memory, and the lowest two bits of its format word say which (1 card, 2 main). Read again, the fog on black came to 45, 81, 89, and the darkest hundredth of the scene was 47, 83, 100. **Rule:** before you rule something out by a value, check that the value looks like what it should be (a fog ramp rises); and look for the darkest pixel first: if nothing is black, something is added to everything, and its colour is a number that you can search for.

## 6. Things tied to the frame rate

**6.1 There is no single switch.** About 580 lines had changed in the end. **Rule:** plan the search by kinds ([PLAYBOOK.md, step 11](PLAYBOOK.md#11-unlocked-frame-rate)).

**6.2 Rounding makes real advantages.** A machine gun fired up to 25 % faster. A pause of 0.08 s is 0.1 s at 30 FPS and 0.083 s at 120. **Rule:** let time run in every frame, but let timers end only where they would end on the console, or keep the remainder.

**6.3 "Ready" was said too early.** An hour later a weapon proved about 5 times too strong at 144 FPS. **Rule:** each "yes" names what was not tested. Mark every change "measured", "only run" or "only read".

**6.4 Cures can do harm.** One measured worse than nothing. Another would have halved a weapon's speed. **Rule:** nothing goes in on reading alone if it can be measured.

**6.5 A hook that never ran looked like a cure.** It hung in the function that resets the clock, not in the one that counts it. **Rule:** before comparing, prove by a number that the hook runs as often as it should.

**6.6 Two runs say nothing about a fight.** The same script gave the player 0 and 735 points of damage at the same rate. **Rule:** at least ten runs a side, a mean and its spread, and what the enemies do, not only how it ends.

**6.7 A step that is counted twice.** At a change of animation the game added the height of the new pose after its first step, then walked the same way again. At 30 FPS the sum was right. At 120 some jumps were only half as high, and the characters ended below the floor. Nothing in it is a constant or a counter.
**Rule:** look at everything that is worked out once "from where we are now". Compare whole movements at both rates, not speeds.

**6.8 A formula that fitted was still the wrong cause.** It matched in 40 of 40 cases, and the cure changed nothing. **Rule:** before building a cure, read the value at the suspected place while it happens. A hardware watchpoint named the guilty function within a minute, three times.

**6.9 The answer lies in the game's own clock.** The second game has one structure with its clocks and one function that counts timers down, used in 375 places. **Rule:** find that structure first, then all its readers, and follow each value to its **last** use. One use lay 180 lines behind the load. It was where every enemy chooses its target.

**6.10 The game plays a recorded controller.** One scripted scene moves by a recording with one entry per frame. At 120 FPS it was over after a quarter of the time. No constant and no counter gave it away. **Rule:** compare scenes that run by themselves too, by places at fixed times.

**6.11 Above 60 pictures a second, button presses were lost.** The speed of the game was right, but at 120 only 2 of 14 short presses fired the gun, at 144 only 1. The game reads the controller on a thread of its own every 16 ms and takes the input over once a picture. A new press got lost when a picture had no fresh look. With a pause that follows the rate, two looks a picture, it was 14 of 14. **Rule:** after a change of the rate, count short presses at every rate too, not only speed.

**6.12 The rate stopped at 90.** Set before the start, 120 came. Raised step by step in the running game, it stayed at 90: the game has two frame timers, and we knew one of them only by the value it starts with. After the first change it was a stranger. **Rule:** count the game's timers, know each again at every value you may have given it, and test the change in the running game, more than once.

**6.13 A step of time that was 0, but only on a PC that had been on for a day.** The player's position became no number, the view stood still for good and no key helped. The game keeps its time as a float of seconds from the console's time base and divides the player's movement by the step, without asking whether it is 0. Our time base began with the PC: after a day a float goes on in steps of 1/128 s, and two pictures closer together than that had the same time. With an uptime of 300,000 s pretended it came after 136 s; with the clock beginning with the program (`time_from_start`, `game.h`) the same presses ran for 900 s without a step of 0 (one run each; that the first two cases, after a day, had this cause is an inference). **Rule:** a fault that nobody can repeat may hang on how long the PC has been on. Give a game that keeps its time as a float a young clock, whatever its rate, and test it with an old one.

**6.14 At 60 the whole game ran 4 % slow, and nothing looked wrong.** Army of Two: The 40th Day (Unreal Engine 3) sends the time of each picture through the lockstep of its two partners, also for one player alone. There it is cut to whole milliseconds and averaged over ten pictures: 33 of 33.37 ms on the console, but 16 of 16.67 at 60. Our first cure was right in the menu and did nothing in the mission, where a sign that we took for "a partner is connected" is always set. The second one left out the game's own limit of 250 ms for one picture, and after a load the world ran 2.8 s ahead in ten steps. **Rule:** let the log compare the game's clock with real time every few seconds, and read it in the menu, in a mission and right after a load. Where you replace a value of the game's, take over its limits too.

**6.15 60 pictures a second, 30 movements.** The counter said 60, the speed of the game was right, and still nothing looked smoother: every second picture was nearly the same as the one before. Army of Two: The Devil's Cartel (Frostbite 2) moves in 30 steps a second by the clock. Three things had to go together: the main loop's own wait, a switch that counts every picture as 1/30 s, and the engine's own switch for pictures between two steps (`VisualFrameInterpolation`, off on the console). Then the film was smooth, but not the player's view: it is no part of the world that is filled in. Turning went 115, 0, 115, 0 points a picture. The engine foretells the view from the stick, but only in slow motion; made to do it always, turning goes 57, 57, 59, 57. **Rule:** a rate is unlocked when every picture shows a movement, not when the counter rises. Compare pictures that follow each other, once in a scene that runs by itself and once while the stick turns the view. Look first for what the engine brings for it: its own names for settings are in the program.

**6.16 The game that counts two signals for each picture.** Sony's OpenGL shows a picture at every second signal of the display. With `rate_by_signal` alone a chosen 60 would have changed nothing there, because the kit leaves the signal at the console's 59.94 for 60 (read in the code before the first run, not seen). **Rule:** first count how many signals the game lets pass for one picture. If it is more than one, set `signals_a_second` in `rate_changed` to the rate times that number, and 0 for the console's own rate. Then check with the same script of button presses at both rates that a walk and a turn end at the same place. Here they did at 30 and at 60, in one run each.

**6.17 The menu ran away under the player's thumb.** At 120 pictures a second a short press of the d-pad moved the choice by two or three. The speed of the game was right, and no run of ours had noticed: our presses only had to arrive. The game counts pictures until a held button counts again (10, then 3), in one place for all 24 buttons, so at 120 the waits were half as long. Now the real time of the picture goes off the wait, and less than half a picture left counts as nothing: a press of 0.12 s is one step at 60, 90 and 120, and a second held is 18 steps at each (it was 38 at 120). **Rule:** where a game may run faster than on the console, hold a direction in a menu for a second and count the steps, at the console's rate and at the highest. Look for the counter in the function that makes "just pressed" out of "held"; one place there mends every menu that asks it.

**6.18 The loading screen ended before the loading had begun.** Mercenaries 2 looks after ten pictures whether anything is still being read. Its script moves the player 0.1 s after that wait began, and only then is the new place asked for. Ten pictures are 0.33 s at 30, but 0.083 s at 120: nothing was being read, so all was "loaded", and the player fell through the floor. It came only when the first pictures were quick, so our own runs went well again and again while the player fell. What helped: write down in each picture of the wait its number, the time, and how much is asked for; the two times (0.083 and 0.10 s) lay side by side. Then a switch that makes the wait as short as it can get, so that the fall comes every time and the cure can be shown. The cure: such pictures count only every 1/30 s, and after the player was moved the wait goes on until something is under them, with a limit.

**6.19 The guard stood beside the hole.** Army of Two (Unreal Engine 3) stopped about once in ten starts, each time at another address. At the first stop a button with a place of -1 was being read, so we put a guard where buttons enter the queue. Its line never came into the log, and days later the game stopped again, one function earlier. The game counts its input in numbered steps and keeps a list of records for each player. When a call ends early on a busy PC, two steps are due in the next one, and a player made just then has one record. The game merges two for everybody, without asking how many there are, and takes whatever lies behind the list for a record: wild counts, wild buttons. Now no more are taken than there are; for an empty list the game has a way of its own. A switch that asks for one too many brings the stop at the same place at once, and with the cure it is gone. **Rule:** a wild value where it is used says little about where it comes from; go back to who read it first. A guard whose line never shows has not been proven, so force the fault. Games with the same engine and network code may have the same hole: look for the function that merges the records of several steps (here they have 254h bytes, with the list at +4B0 of the player and its length at +4B4). **The second game of the series has it too** (Army of Two: The 40th Day, read in the code, then forced): records of 620 bytes, the list at +4E0 and its length at +4E4, buttons up to 15 and axes up to 8, added up in a helper of its own, so a search for the first game's numbers found nothing. Looking from the lockstep function downwards did. There the removal behind the merge is worse than the merge: with one record and two due it moves minus 620 bytes, which is 4 GB. Forced without the cure it stops at once; with it the game plays on. With one player alone we found no way into it in the code; a second one who joins between two steps (split screen) opens it.

**6.20 A slider that reads back what the kit makes of its value.** The kit began to hold paper white below the brightest light (`hdr::paper_white()`), which is right. A port's own slider took its next step from that number: at the limit it set the same step again fourteen times a second, showed 250 and stored 260. Found by reading what had changed, before anybody met it; the test pretended a display of 1000 nits and could not see it. **Rule:** after an update of the kit, look at every place where the port asks for a value and sets it again, and try a slider at its limit, not only in the middle. In the same update `[spu] sizes`, recorded for the first time in a port that had none, brought about 3 pictures a second of 70: one place had given up its quick form 19 million times in one short run. Look at the `slow;` lines once in every game.

## 7. Release

**7.1 It worked only on the builder's PC.** **Rule:** test from the packed file, in a new folder with foreign letters, with an empty PATH. Start the packed program after every join.

**7.2 A damaged file was called good.** **Rule:** delete and damage every single file in turn.

**7.3 Ways to lock yourself out:** the keyboard set to "nobody", a page that waits for a key when only a controller is there. **Rule:** menus always listen to every device, and every wait ends by itself.

**7.4 We built a launcher and dropped it.** **Rule:** show a sketch of the way from double click to game before building it.

**7.5 A person played late, and found in one evening what 75 test steps had not.** Three of the six points were no faults by our tests' measure at all. They were what a player wants. **Rule:** let somebody play when the first scene draws, when the frame rate is unlocked, and when the setup exists. Write their words down before anybody explains them.

**7.6 The quick parts never ran in the packed game,** because program and library each had their own copy of a variable. **Rule:** the log says at each start which quick parts are in use, and a test reads it.

**7.7 Tests left 74 files with build paths in the finished release.** **Rule:** the release check runs last, and no test writes into the release.

**7.8 Five keys were accepted and refused at the next start.** **Rule:** write, start again, compare.

**7.9 One more button did not fit into the room made for four.** We put a fifth tab into a game's own row of four by handing the game a menu file with one more record and a child count one higher. It stopped with a read from an address without memory while it built the page. Its files (Rainbow Six Vegas, Ubisoft's "Magma" menus, `.mgb`) begin with a table: for each kind of part, how many there will be, and the loader makes room for that many. With 8 more of each kind in use the page came up (one run without, five with). **Rule:** before a record is added to a packed file, find every number that is worked out from the records: counts, sizes, places, and room reserved per kind. If only the reading function of that one file is answered differently, nothing on the disc changes, and no size has to match. The page itself needed no new object: the game's page of rows and drop-down lists was filled with other words while our tab was chosen.

## 8. A program that plays the game

For the second game we wrote a program that plays by itself: it finds the way, acts, and reacts to what happens. It found faults that no tour had shown.

**8.1 It stays outside the game.** It reads the running game's memory, writes nothing into it, and acts through the port's own input. So it meets what a player meets.

**8.2 Look into the game's data before writing a search.** The map that the game's own characters walk on, the solid things of the level, and the names of areas left in the data are the plan of the level, in order.

**8.3 Don't learn walls from being stuck.** A closed door or an open menu was "learnt" as a wall and shut the real way. Work out from the solid things where the floor is and whether a body fits.

**8.4 Send a turn once and wait for it.** It arrives 18 to 102 ms later. Correcting before that makes the view swing.

**8.5 Two kinds of runs, never mixed.** Without help: a proof that the game can be played. With help, such as refilled health: only "the level runs to its end". The result says which.

**8.6 The judge names the reason.** Reached or not, time, deaths, the longest standstill and its place, slow frames and their place, and whether the game crashed or was stopped by us.

**8.7 When it is stuck, suspect the port too.** Three faults of the port came out on the first evening this way. But an aid makes faults of its own: refilling the health of a dying player left them neither dead nor alive.

**8.8 What it can't judge:** how it sounds, how it feels, whether it is too hard, whether a picture is beautiful. That stays with a person.

**8.9 Work offline first.** Keep each level's map in a file and a small tool that walks a way over it without the game. A run takes minutes, the same question offline a second.

**8.10 A level is played to its end when the next one has begun,** not when the last place was reached.

**8.11 The game hung while loading, and had not hung.** At 60 pictures a second a race never got past one step of loading, and at 30 it had. We read the game's code for the message that ends the step. Then a run at 30 stopped there too, and one picture showed the level ready, with "START: begin event" on it. Our player had just been told to press nothing while loading. The keys were wrong as well: the port said "riding" too early, so Enter would have pressed the wrong button for people, too. **Rule:** when a game stands still, look at its picture before its code, and ask what changed in the player that presses the buttons. Compare the suspected setting (here the frame rate) both ways with the same player.

## 9. The setup on other people's PCs

**9.1 "Install again" deleted what it still needed.** Files that the translators had laid beside the programs were on nobody's list. The made-up game of our tests wrote nothing there, so every test was right. **Rule:** a made-up game does everything a real one does.

**9.2 Repair deleted first and fetched afterwards.** **Rule:** what is damaged stays until the new one takes its place. Write down the last step before you do it, so that it can be done again from any point.

**9.3 A folder that holds more than the disc.** Everything lying in it was counted as the game, and when the player cleaned up, the game asked for a repair at every start. **Rule:** only what the disc really has is the disc.

**9.4 An update could delete a file of the player's** that had the name and size of one of ours. **Rule:** delete only what your own list says you made.

**9.5 The place was asked for twice.** The log that already lay there made the folder "taken", and a second one came. **Rule:** choose once, when INSTALL is pressed.

**9.6 A damaged file was called "not found",** because two lines that both say what is wrong were joined with "or". **Rule:** damage every file once and read the words the player gets.

**9.7 The report was missing when it was needed most:** after a failed installation. **Rule:** try the fault report after every kind of failure.

**9.8 Build folders were in the finished programs,** through `assert` and `__FILE__`. **Rule:** `-DNDEBUG`, `-ffile-prefix-map`, and a search of the finished file.

## 10. Speed: ask what the time is spent on

**10.1 Asking was dearer than writing.** One game sets its shaders' constants by about 2,000 small writes a picture, and before each one we asked Windows what else had been written there: 9 to 11 of 18 ms. Our own statistic counted only a part of it. **Rule:** samples of the thread with true call chains, before believing your own counters.

**10.2 "It reaches 144 without the edge smoothing" was wrong.** Leaving that work out had also left out the glow. **Rule:** when you switch something off to see what it costs, look at the picture and name everything that is gone.

**10.3 Rules of an unknown effect show in made-up pictures.** We put steps, bumps and discs in the place of the scene and let the game's own SPU program smooth them. That showed in an hour what recorded scenes had hidden. And compare first: two games carried two different versions of the same well-known program.

**10.4 We measured what we had thought of.** Clock, driving, jumping and shots were right at every frame rate; the fog and the stairs were not. **Rule:** let a tool compare everything in memory at two frame rates (`kit/tools/rate_scan.py`), then measure whole movements by hand.

**10.5 A test program that ends in the middle looks right.** In a game without films, our system tests stopped at the 21st of 151. The lines before it said "right", so nobody noticed. **Rule:** the runner knows how many tests there are before it begins, names the one that ended the program, and goes on with the next.

**10.6 Nobody had seen the shaders before.** In 189 s of play, 298 pipelines were made while a draw waited. We knew one kind of archive, this game packs its shaders in its own. Now we catch each where the game opens it: at a first start the waiting fell from 5.11 s to 1.46, and to 0.34 with states learnt from earlier play. **Rule:** for stutter, look at first draws early. The log says how many shaders were found beforehand, and zero is a warning.

**10.7 The files were packed, the memory was not.** Of the shaders that one first visit needed, 206 stood in no file in a form we could find: the game packs its archives in its own way. We didn't take that packing apart. One picture of the running game's memory, searched for the programs that had been missed, showed them all in plain form, each behind its Cg head (00 00 1B 5B or 00 00 1B 5C, then 00 00 00 06), in the parts of the archives that are marked as shaders. Now each archive's shader parts are handed over (`program_opened`) when the game first asks that archive for something. Together with a list of 244 pipeline states learnt from earlier play, this made a first visit with an empty store and a driver that knew none of them (`TMX_SHADER_SALT`) smooth once the level was there: the longest picture there fell from 509 ms to 67, and no pipeline was made inside a draw. One stop is left, just when the level appears: 1.7 s for six pipelines, while the others were being prepared in the background; without the cure the longest one there was 0.4 s. How much the list alone does was not measured.
**Rule:** before you take a packing apart, look for the content in memory after loading. Measure a first visit as a new player has it: the driver keeps shaders too, and hides the fault from the one who builds the port. Say which part of the visit a number is about: our first report left out the loading, and was wrong. Delete the picture of the memory afterwards, it is full of the game's data.

**10.8 The SPUs stood at 100 %, and it was not them.** In a game whose triangles are made by two SPUs, both were always busy, so we gave the work to more: 27 ms a picture with 2, 72 with 4, 121 with 6. Two fifths of their time was waiting, partly for room in their rings, and that room comes from the thread that reads the graphics commands. That thread counted everything ahead anew behind each of about 700 labels a picture (mended in the kit on 28 December 2026; this port still had the older copy). With the mended reader: 14 ms with 2 SPUs, 10 with 4, 12 with 6. **Rule:** a loop that asks for something thousands of times is a wait; find out who is to answer (`TMX_SPU_WHERE`). An idea that made things worse is worth a second try once the real brake is gone. And compare your copy of the kit with the newest one before you look for a slow place yourself.

**10.9 The card was bored, and the game crawled.** 42 pictures a second, the card busy for 4 to 5 of 23 ms, the game's main thread resting. The drawing thread waited for the card 12 times in every picture: small pictures of the effects lie one over the other in the same memory, and each old one was brought back before the next was drawn, though nobody wanted it any more. And the mean brightness, four numbers, was fetched at once. Two lines in the port's `game.cpp` took that away: 94 (single runs, on different tracks). **Rule:** count the waits first (`TMX_STATS`, then `TMX_STORES`, see [PLAYBOOK.md, step 9](PLAYBOOK.md#9-speed-at-the-consoles-own-rate)).

**10.10 Two more shortcuts that did nothing.** We had also left out loading what lay below such a small picture, and looking whether the processor had written there. It sounded like work saved. Switched on and off every 300 pictures in the same race, both ways took the same time within the noise (indoors 12.3, 11.9, 12.1, 12.7 ms, outdoors 11.0, 10.4, 10.5, 10.7), so they did not go into the kit. **Rule:** measure each part of a speed-up by itself, in one run, and leave out what wins nothing: it can still be wrong.
