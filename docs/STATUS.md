# Status

What works, what does not, and what was checked. Every part has its own heading.

## Engine

In place, used by `--test-scene` and covered by `sh_tests` where it can be tested without a device:

- Window, OpenGL 3.3, Vulkan and SDL3 GPU backends; textures, 3D meshes with the console's blend modes, fog and vertex colours; 2D canvas, text; bloom, tone mapping, FXAA, filters; screenshots.
- Mixer with ADSR, reverb, loops, streams and movie sound; WAV recording; output device or none.
- Actions with bindings for keyboard, mouse and controllers; rumble; prompts.
- Movies: the six of the disc play with sound to their end (320 x 240, 15 pictures a second; `app` in ctest plays them all).
- Fixed 30 Hz ticks with interpolated pictures, settings file, console, developer panels, fly camera, profiler, log, crash report.
- Files with mods over them, Lua sandbox with limits, hooks, texts by language.

Checked (Linux, NVIDIA RTX 5090, driver 615.78.08): GCC and Clang builds without warnings; the same test picture on OpenGL and Vulkan offscreen and on SDL3 GPU under Xvfb, equal but for edge smoothing pixels; Vulkan's validation layer silent; AddressSanitizer and UndefinedBehaviorSanitizer silent over the tests and over runs of the test picture on OpenGL and Vulkan.

Not checked:

- A visible window on a real desktop: focus, mouse look, vsync pacing, clipboard, icon. (Window and full screen were switched in a KWin without a display.)
- Real controllers and a real sound card (only made-up events and SDL's dummy output were used).
- Other graphics cards and drivers (Mesa's llvmpipe besides); macOS. Windows only under wine, see Packages.
- The movies were looked at in single pictures, not compared with the original.

Known, cause not found: one run (`--level CITY1 --input ... --ticks 760 --shot every:10`, OpenGL, a build of the first day) wrote its last picture and never ended; it was blocked, not busy, and SIGTERM did nothing. More than 430 further runs all ended. Reading the way out found no lock order and no wait of ours that could last for ever. What is left are waits inside libraries, none of them proven: presenting the last picture (it had five threads, as a run with a Wayland window has; an offscreen run has four), and SDL's USB threads, which are joined without a limit. Therefore:

- Once settings and saves are written, every step of the way out has 10 s (120 s with a sanitizer), the last picture and what runs after `main()` included. A step that takes longer is named on stderr and in the log, and the process ends with the exit code it would have had (`src/engine/loop/exit_watch.h`). `exit` in ctest makes each step hang in turn.
- Runs with a fixed step do not open controllers any more.

Missing:

- `src/net` has no lobby or signaling; its peer link is off by default (`SH_NET`) and was tried only between two ends in one process.
- The picture for the window is 8 bits a channel; there is no HDR display output.
- No update check.

## Packages

In place (`tools/ci/`, `tools/deps/`, `.github/workflows/`, guide: [BUILDING.md](BUILDING.md)): archives for Linux (x86-64, ARM), Windows (x64) and macOS with the program, its own files, guides and licenses; SDL3 is compiled in, nothing has to be installed. `tools/check.sh` runs everything before a release.

Checked:

- Both packages built in containers from a fresh clone, unpacked elsewhere, in a folder with a space and Cyrillic letters in its name: without an image the screen asks; with one beside the program it is imported with progress and the intro follows on the full screen; the second start takes a second. Levels played on OpenGL and Vulkan, pictures looked at. A folder that cannot be written to: data, settings and logs go to the user's directory.
- Linux: `--version` and the import in containers of Ubuntu 22.04, Debian 12, Fedora 42 and Arch; the program asks for the C library (2.35) only and loads the rest (OpenGL or Vulkan, X11 or Wayland, sound) when it is there.
- Windows, under wine 11.15: all tests that need no disc, import, levels. 900 ticks with the same keys in SPORT1, CITY1, FORT5 and DESERT1 give the same trace, byte for byte, as on Linux.
- Reports of a fault, `abort()` and an uncaught exception on both systems, their addresses named with the symbols kept beside the packages; the menu entry of `--install-desktop` (`desktop-file-validate`).
- ARM: the whole program built for Linux on ARM with Clang, run under an emulator (qemu): the import is the same byte for byte, and the tests pass, those with a disc image and the way through the whole game included. Left out: `exit`, for want of a graphics device, and the comparisons with the original's machine code, which that C++ library cannot build.
- macOS: the program and all tests compile and link for Apple silicon and Intel (Clang 19 and libc++ of Zig, `tools/ci/macos/cross_check.sh`). The scripts that make the package were tried with stand-ins for Apple's tools.
- The workflows by `actionlint`; their Linux, Windows and Android jobs and the example mods by `tools/ci/local_ci.sh`. Never on GitHub.

Not checked: anything on a real Mac (the package, SDL3 there, OpenGL, MoltenVK); a package for ARM Linux made in its container; a real Windows, a graphics driver of Windows, a package started from a file manager, the message box after a crash. The Windows program is not signed.

## Open files

In place (`src/formats/open/`, [FORMATS.md](FORMATS.md#open-files)): levels, models with and without bones as glTF 2.0; placements, demos, animation streams, the list of levels as JSON. The import writes them, the game reads them first, mods replace them and add levels. `blasto-convert` converts and checks single files.

Checked (`blasto_open`, `blasto_new_level`, `import` in ctest):

- Written and read again, all 35 levels, 73 models without and 86 with bones, 15 files with 4269 placements are equal to the disc's files in every field that is read. 32 runs of 1500 ticks have the same traces, 72 pictures of 12 levels the same bytes as with the files of the disc.
- Without the exact numbers, as from another program: 274 735 polygons in cells, 213 missing, 581 too many, 435 planes and 69 normals beside; from 45 starts of 15 levels the player stands at most 4 units from where he should after 300 ticks. No bone of 370 895 keys is turned, 61 are moved by at most 5 units.
- `examples/mods/training_yard`, a level made by a script: by name, number and console, an enemy, a lift, a ramp, the exit to SPORT1, saved and loaded, refused without the mod; a wrong list of levels harms no other.
- The import takes as long as before (0.8 s on 32 threads from memory, 2.8 s on one) and is smaller: 304 MB instead of 326. Levels are read in 1 to 17 ms, up to 3 ms slower than from the files of the disc.

Not checked: a file that Blender itself has written. No Blender was at hand; what it does to names, colours and custom properties was imitated by a program after its documentation.

Weaker than wished:

- If a program drops the second set of vertex colours, light above that of the picture is lost, up to 30 % of the pixels of a picture are a little paler. The log says so.
- Levels, models and pictures are not written back into the formats of the disc; placements and demos are.
- The movies stay as they are on the disc. Models of two old versions that the original refuses are not converted.

## Level editor

In place (`src/editor/`, [EDITOR.md](EDITOR.md)): things with all their values, start points, waypoints, marks and link points; sky, fog, lights, horizon, water and groups; faces, edges and vertices with textures, colours, collision and scripts; moving objects with a path; new levels, pieces and textures from other levels, import of `.glb`, `.obj` and `.png`; a check; trying a level at once.

Checked (`blasto_editor`, `editor_panels`, `editor_style` in ctest):

- All levels with a placement file, opened and written without a change, have the same polygons, objects, marks and placements when they are read again.
- An edited SPORT1 is played from another start on a new floor with an enemy set there; a new level is played; the script of a policeman runs in it although nothing in it loads that script.
- By console and mouse in a program without a window: a new level with a floor, a pulled-out box with a picture of its own, a platform made of faces that moves, water, an exit to SPORT1, enemies and items; saved and played in the normal game.
- 8 runs of 350 operations by chance in SPORT1, played and saved in between: everything taken back, the files are the same to the byte.
- 5 more runs of 250 with AddressSanitizer, without a report.
- It compiles with GCC 12 on Ubuntu 22.04, with MinGW, and with the Android NDK for ARM, 64 and 32 bits; only the Linux build was run.
- 1920 x 1080: SPORT1 and CITY1 take 1.4 to 1.8 ms a picture on a fast machine, 12 ms with all 10 725 faces selected.

Not checked: Apple's compiler; the editor on Windows, macOS or a phone; by hand with a real mouse for more than single clicks and drags; the file dialogs of the systems; an import of a file that Blender itself wrote.

Weaker than wished:

- An edited level is a whole file: two mods that change the same level do not mix.
- A level edited here plays by the rule of levels of mods, that missing scripts are loaded by themselves. In the levels of the disc this changes one part, SP3TOSWP, where three objects have a script the original never loads.
- The collision copies in neighbouring cells are not made in the same number as by the tool of the original (80 819 instead of 76 935 in all levels); what is stopped is the same in the tests.
- Characters stand still in the editor, and effects of scripts (flares, moving textures) only show when the level is played.

## Android and the touch screen

In place (`android/`, `tools/android/`, `src/engine/platform/phone.*`, `src/input/touch/`, `src/app/touch/`; guides: [BUILDING.md](BUILDING.md), [PLAYING.md](PLAYING.md)): an APK for ARM and x86, 64 and 32 bits, that draws with Vulkan; first start with the system's file dialog; pause, settings and `left.save` when the program goes into the background; the sound given to a call or a music player and taken back; haptics; a stick, a view and buttons for fingers, which show by what the player is doing (ground, water, jet pack, special weapon, a switch ahead, the babes) and which he can move and resize.

Checked on one phone (Samsung SM-G998B, Mali-G78, Android 12, 2400 x 1080, on a USB cable), with touches sent by adb:

- Import of the disc image: 304 MB in 1.6 s, also over the data of an older version, with settings and saved games kept and old saves loading at their place. Meanwhile both lie there, so it needs the space twice. A level (glTF) is loaded within one picture of 30 to 137 ms, seven levels tried. The program is ready 0.6 s after its start.
- Played with touches at 60 Hz with 4x edge smoothing, 45 to 60 s each: SPORT1 and CITY1 60.0 pictures a second, 99 % within 17.5 ms, none later than 22 ms; DESERT1 59.9, with one picture of about 70 ms in each run, cause not looked for. The first pictures of a level are late (up to 117 ms). Ten minutes of CITY1 (before the open level files): 60.0 all along, the processor at 44 degrees and the battery at 36 to 37 throughout, about 137 MB of memory that do not grow. CITY1 at 120 Hz: 120.0, 99 % within 9.3 ms, the processor at 48 degrees after a minute.
- Walking, looking, shooting, jumping, pause, map, saving, loading, the settings pages (bars, arrows, scroll bar, back), arranging, skipping a movie, the back key, leaving the game and coming back, quitting.
- With the soft distance on and off, 25 s each in CITY3 and DESERT1: 60.0 pictures a second and 99 % within 17.1 ms either way. The first 22 s, with the start of the level in them, have one late picture of 59 to 120 ms.
- The 32-bit ARM build starts and plays there as well; its frame times were not taken. The x86 ones were only built.

On a computer, with the mouse as the finger: three fingers at once, 4:3, Russian texts. `touch` in ctest has the places, gestures and what shows when, `touch_in_game` a finger in the running game.

Not checked: a person's thumbs (adb sends one finger); how the haptics feel; sound on the phone (the tests ran muted), a call or music at the same time; another phone, a tablet, a foldable, a camera hole at another edge; a controller at the phone; the buttons with the jet pack and at a ledge in a picture; how the game goes on after Android has ended it in the background.

Different: there are no buttons for the next and the last weapon, because Blasto has his pistol and one special weapon at a time. Only the first player has touch controls. No release key: the APKs carry a debug key until the owner gives his own ([BUILDING.md](BUILDING.md), "On GitHub").

## Strength and speed

At random (`tests/fuzz`, [BUILDING.md](BUILDING.md)), all without a failure at the end:

- The simulation: every button and stick, modern view, menus, wounds, deaths, weapons, jumps to any place, levels in any order. 600 seeds of 8000 ticks, a third of them with a second player, and with AddressSanitizer and UndefinedBehaviorSanitizer 380 seeds of 3000; every run twice with the same hash, and thousands of restored worlds that went on like the one they were taken from.
- The whole program with both sanitizers: keys, mouse, controller, all screens, console, saves, settings and window sizes while it runs. 203 runs of 6000 to 8000 pictures on OpenGL and 41 on Vulkan.
- 20 minutes in each of 14 levels: memory and the number of actors, scripts, messages and groups stay level. Only waiting triggers of the script `dive` pile up slowly while the player dives again and again, as the original's rules make them; a new level clears them.

Damaged input, with clear words in the log or on the screen and no crash: disc images cut, with broken sectors, zeros or noise, or without a part; missing and damaged files in `gamedata/`; settings, saves and the list of mods as noise, zeros, folders; folders that cannot be written to; mods with broken JSON, pictures, levels or Lua, scripts without an end or that multiply without one (at most 8192 scripts, triggers and messages and 4096 actors live at once); no sound device, no video, no OpenGL 3.3, no Vulkan.

Speed, on a fast machine (Ryzen 9 9950X3D, RTX 5090), without a hot spot that is worth work: a tick takes 0.01 to 0.07 ms on average, a level loads in 3 to 15 ms, the longest single tick is 17 ms, where the next level is read on the way. A picture costs the processor about 0.4 ms, a level is on the screen 0.3 s after the start of the program. A machine of ten years ago was not at hand; five times slower would still be far from the 33 ms of a tick. Without a graphics card (Mesa's llvmpipe on two threads, 1280 x 960) a picture takes 35 to 65 ms, with `render_height` 480 about 15 ms.

## Debug menu

In place (`src/app/screens/debug_menu.*`, `src/app/game/debug_aids.*`, `src/game/debug/`; [DEBUG.md](DEBUG.md)). While nothing of it is used the world is the same bit by bit (`tests/debug_menu`).

Limits: UNSEEN does not hold for turrets or for enemies that were hit; the collision view leaves out moving models. Not tried with a real controller, on a touch screen or in split screen.

## Scripts

In place (`src/scripts/`, `src/game/script/`, `src/game/world.*`; guide: [SCRIPTING.md](SCRIPTING.md)):

- All 8 script modules are 487 Lua scripts in `gamedata/scripts/`, translated by `blasto-scripts` from the disc's; names of variables and parts and the comments were added afterwards, without a change of the code. Each of them compiles. They have loops, conditions, named parts and waits as statements; none has a `goto`.
- The runtime with the rules of the original's interpreter: waits, value and call stacks, events, messages, children, pauses, signals, `with`, shared values, arrays, loading of module items. Everything a script knows is plain data in the world: it is saved, restored and hashed.
- Scripts written by hand and by mods, found before the original ones, in the same form. What cannot work (a wait in a condition or a `for` loop) is an error with its line.
- A reference of all commands, events and fields, [LUA-API.md](LUA-API.md), checked against the lists of the program by `blasto_lua_api`. 8 commands and 24 fields are marked there as not certain.
- Every command of `commands.def` has a function bound to it (`blasto-scripts --stubs`). Whether a command does the right thing is up to the part of the game it belongs to; see there.

Checked by `tests/script/`:

- All scripts of the disc against an interpreter written from the decompiled code, on equal objects and with the same made-up answers of the commands: the calls, their arguments, all fields and both stacks are equal after every frame. The normal test makes 7600 runs; 1.27 million runs (16 million frames, 93 % of the instructions the scripts can reach) gave no difference.
- 864 000 scripts of random instructions the same way.
- With the scripts in their present form all 31 levels were played beside the original's machine code again with six inputs of 2000 ticks (186 runs: 185 equal in every value, the other one is the camera of SPORT1 described below), and so were the 514 visits (428 equal, the same as before, none worse).
- AddressSanitizer and UndefinedBehaviorSanitizer are silent over these tests.
- 900 ticks without input in each of the 32 levels that load: no script error.

Not checked: the remaining 7 % of the reachable instructions, and the answers of real commands in place of made-up ones.

Different from the original on purpose: a division by zero gives 0; fields of objects that are gone read as 0; `game.player` is the player who set the script off. `CNVSND` runs on into a script for groups as on the disc, and reads another field there than the original (`object_c`); nothing comes of it while its actor has no `object_a`.

## Levels

In place (`src/game/level/`): loading of every level part on the disc, neighbours, cells around each player, tagged objects and their commands, placements of enemies, babes and items, level flags, atmosphere, collision of actors, lines and spheres, water, map discovery, start, change and end of a level, state that is kept while a level is away.

Checked against the original's own functions (`level_original`; polygons, lines and movement on snapshots of real levels):

- Polygons after loading in 8 levels, 160 000 lines against levels, 48 000 against rigid models, 60 000 cases of angles, vectors and distances: no difference.
- 24 000 moves of actors in 9 levels, with platforms, other actors and callbacks (`BL_MOVES=8000`: 324 000): no difference. About 1 move in 600 is passed over, where the original gives the number of a polygon of the cell just left as one of the new cell.

Checked tick by tick beside the original in the whole game: see "Whole levels" below.

Checked in `level`: all levels load and run 300 ticks; stored and restored worlds go on alike in all of them; all 18 ways from a main level through a connecting part into the next (the levels of these ways come and go in the same order as in the original); AddressSanitizer and UndefinedBehaviorSanitizer are silent over these tests. Changing to another level and restarting one were compared by hand from SPORT1.

Different from the original:

- The original waits for its disc. Here a model used for the first time and the cells of a new neighbour are there from the next tick, which is the shortest time of the original. Where it took longer, things appear a few ticks earlier, and random numbers go other ways: SPORT1 (9 units off), SPORT2, SPORT3, FORT1, DES2CIT, DES2SWM2, SEW2SPIR and SP3TOSWP do not end exactly alike. That the waiting is the cause was seen in several of these recordings, not proven for each.
- With several players a neighbour is loaded when any of them is near, and dropped only when all are on the same side. A level somebody stands in is never dropped at a gate; one that a script closes sends its players to the others.

## Whole levels

`tests/lockstep/levels.py` plays a level in the original and in the port with the same random buttons and compares every value of the trace in every tick: random numbers, game, player, camera, all actors in their order (docs/ORACLE.md). The port follows the loading times of the original there. All 31 levels that start without the gallery were played for 2000 ticks with 35 different inputs, 1085 runs. Some end earlier, with a choice in a menu or on the way back to the title. All but these are equal to the end:

- SPORT1 (4 runs): when the scripted camera of the beginning is gone, the original takes freed memory for its place for a moment. Only the camera differs.
- SPORT2, FORT8 and FRT2RCV (one run each, others than these): the wall he runs into was noted under the cell beside its own. The original takes what it reads in that other place for the wall: in SPORT2 and FRT2RCV he turns towards something else while he pushes, in FORT8 he does not push. The port takes the wall.

What this found and is corrected: grunts of the hero were neither spaced nor chosen as in the original; he could leave a level upwards; buttons that close a menu or the save screen counted as pressed.

What depends on the disc alone is not in the port: a line that is not said because the disc was at work, scripts that come later (a pear of the Xenomatic after up to three seconds), particles that wait for their texture, a map that opens one picture later. Nor is the map's slower look at the buttons (every third picture, everywhere else every second): in the port it closes up to one tick sooner.

## The game from the first level to the last

In place (`tests/playthrough/`, 19 entries `playthrough_*` in ctest, need the data; what each level wants: [WALKTHROUGH.md](WALKTHROUGH.md)). A script plays with buttons only; it puts the player near the next thing to do, as nobody looks for a path, and fills up his health and air between fights. It sets no flag, opens no door and kills nobody.

Checked:

- The whole game in one run, new game to the ending, twice: the shortest way (232 checks, 24 000 ticks), and with every enemy that can be beaten, every switch and all 35 babes, the door of the babes and the other ending (349 checks, 260 000 ticks).
- Each main level alone from its beginning to its end with everything in it. In the middle of each the game is saved, played on, taken back and played again with the same hash.
- The hidden ways, the eleven doors of the hall in FORT1, the giant and the cannon, all lives and continues up to the end of the game, drowning, pause and map.
- In the whole program from the last scene on: scene, movie (both), credits, title with VIEW BABES.
- Every placement of every level visited beside the original in lockstep, the player put next to it in both programs, shooting and walking there (514 runs of up to eight visits; docs/ORACLE.md, "Visits"). 428 are equal in every value. In DESERT1 the counters of sound triggers that are about to be removed differ for two ticks, without a result (about 70 runs). In 16 others something differs for the tick of a jump, that is, of being put there: a hit taken or not, a shadow, a model from the disc, the end of the save screen.

What this found and is corrected: a level's own start values (the fire of the jets in SPORT2), numbers of actors with bit 0 that a script tests (the spiders that carry babes), polygons left behind by actors that are gone (a saved game grew by a megabyte), distances beyond 0x3FFF0001, the floor under a player who has just left a moving object (the triangle he left is tried first, as in the original). Both ending movies never came to an end when nobody pressed a button: their sound is shorter than their pictures.

Not checked:

- Whether a person finds and can walk all the ways between: the jumps from one place to the next were not made by the script.
- That the bosses are as hard as in the original from start to end. They were compared for the first hundreds of ticks of their fights only.

Not to be had on the disc either: the enemies 63, 125 and 300 of SPORT2 and the turrets 45 and 46 of SPIRE1 wait for flags that nobody sets.

## Screens

In place (`src/app/`, `src/game/hud/`, `src/view/hud/`):

- First start: the disc image is looked for beside the program, in `data/`, in the user's directory and where it was last; else a screen asks for it (file dialog or drop), imports it with progress and says what is wrong with a file. `--import` does the same without a window.
- Saved games in ten slots with pictures. Walked through offscreen: saving into a free one and over a used one, loading from the title, over a running game and after the last life, erasing, a damaged file, an empty list, more than ten; with keys and with the mouse, in English and Russian, saving with OpenGL and Vulkan. Not tried with a finger on a phone since the list was made anew.
- The front end of the original: logos, `INT`, title with its codes, options, sound and speech pages, credits (after a page of the port's own), load page with files as memory cards, demos after 35 s, story movies before a new game, ending and credits after the last level. All movies can be skipped.
- In the game: the pause menu with its counts, sound and game options, continue page, map, title cards, game over, save points, the loading pictures.
- Pages of the port in the same style, from the title and from the pause menu: video, picture (as the original, enhanced, filters), sound, controls with a page for the keyboard and one for the gamepad and two keys for every action, game, mods. CONTROLS stands on the title in the place of the original's page for the PlayStation controller. They are tables for the mouse (`form_menu.cpp`): arrows, bars, scroll bar, back button; SOUND OPTIONS and GAME OPTIONS of the pause menu lead to them.
- The letters are outlines (`src/view/hud/letter_shapes`, `letter_sheet`): traced from the large font of the disc when they are first needed, in the widths of the original, also in the place of the small font, whose 12 lines are too few for a large window. The Cyrillic letters without a Latin twin, Ł, Æ, Œ, ß and the accents are drawn by hand (`drawn_letters.cpp`); a letter with an accent is put together from both. `smooth_text = 0` draws the console's pixels.
- 14 languages (`gamedata/text`), the language of the system at the first start. The title, the pages of the settings, the pause and the debug menu, the save pages and a title card were looked at in each of them, the import screen in six; that no text is missing, that its places for numbers and buttons are the original's and that every character has a letter is checked by `view_hud`. The translations other than Russian were not read by a native speaker. The level editor has English and Russian only. Arabic runs from right to left, but the pages are not mirrored: names stay on the left.
- Saved games: the whole world with a readable head, written beside the old file first; an automatic one at the start of a level and at save points. A save of a version with other structures begins its level again with the lives and continues.
- Controls: *modern* (default; mouse and right stick turn the view, Blasto runs where it looks and shoots where it points) or *original*.
- The babes of `BABES.EXE` (`--level BABES`, or VIEW BABES once the game was won), with their buttons, the disco lights and the way back to the title. The cheat code for the lights works in the levels as well.
- Unattended runs: `--level`, `--input`, `--ticks`, `--trace`, `--shot`, `--exec`. Console: `level`, `screen`, `pos`, `go`, `give`, `god`, `noclip`, `lua`, `script`, `speed`, `screenshot`, `key`, `mouse`, `pointer`.

Checked against the original in the oracle: pictures of the front end's pages, pause menu, map, title cards of the 13 levels with a start of their own, the babes over 700 ticks with every button but start (positions, turns and animations equal but for 19 ticks from tick 32 on, while their models load), the disco lights with their colours tick by tick; the states of pause and map in SPORT1 within one tick. Played by keys without a window: first start with import, new game, saving and loading, continue, game over, victory, all four demos, changing a key. `tests/app/` tests saves (also damaged ones), controls and texts without the disc.

Not checked:

- A visible window, a real controller, a real file dialog: everything ran offscreen.

Missing or different:

- No subtitles: the disc has no texts of the speech.
- The small LOADING sign while a neighbour level loads does not appear, because loading takes no time.
- The opening scene of a level cannot be paused or skipped, as in the original.
- A recorded input file holds buttons and sticks, not the choices made in menus nor the modern view; the keys of an input file do not move a menu's bar.
- Pictures on the pages of the original (LOAD, AUTOSAVE, EPISODE) stay English in every language.

## Actors

In place (`src/game/actors/`): creation, parents, attachment to bones, detaching and removal; models by name; the kinds of characters of `CHARDEF.GP`; named animations, sets loaded on demand, key frames blended in the original's fixed point, upper body apart from the lower, looking, turned and scaled bones; bone matrices and points on bones for muzzles and hands; breaking apart, frozen poses, tints, wipes, faces, borrowed skins; the generic update of enemies; who is on screen. `draw_state.h` is what the view reads: every actor with its matrices of this tick and the one before.

Checked against the original in the oracle (`tests/actors/`, needs the disc), everything equal unless said otherwise:

- 14 454 values of the characters; 8 000 steps of animations; 25 000 values of the sets, the pose of their frames included.
- 27 800 bone matrices to the last bit, of everybody met in five levels and with random turns, scales and frames of the upper body.
- The generic update 12 500 times in seven levels, also with random senses and targets; 528 meshes of broken, frozen and tinted models; 4 700 times who is on screen; new actors of every model met in 13 levels; 500 times detaching.
- Where each actor is drawn, for the walk of eight levels, swimming included: within 12 units and 0.02 of rotation, as the list for the view is in floats and the original rounds twice.

Pictures of 13 levels looked at beside the original's at equal ticks: poses, guns, enemies, burning, water line.

Not checked against the original: the colours of `set_vertex_tint` on bodies, lights and faces other than by eye; the commands `attach_to_bone` and `spawn_attached_actor`; a root bone below 0, which no actor of the tested levels has.

Different from the original:

- An animation frame outside of a model's file shows the nearest one; the original reads whatever lies there. Only speeds that no script sets lead to that, or a mount without the animation.
- Sets load in one tick, as they mostly do in the original, never later. What the original does when a load ends after another one was asked for is not reproduced.
- Broken and frozen rigid models have the colours of the file, not those a script has given their polygons.
- The original sorts bodies and effects some 300 units before the level. The view does the same with its depth buffer (`kBodiesBeforeWorld`), so Blasto shows through an edge he stands right behind, as he does there.
- Under water the original lets the gun sway with the level, out of the hand; here it stays in the hand.

## Player

In place (`src/game/player/`, `src/game/camera/`): buttons and their events, all states on the ground, on ledges, in and under water and with the jetpack, the babe carried, quicksand, lava, drowning, deaths and coming back, the camera with all its modes, the pass over all actors, the script commands of these parts. Every player has his own state; a second one plays in the same world. Among the babes the player is only the place the camera looks at, as in `BABES.EXE`. The controls of today's games are in `modern_controls.cpp`.

Checked against the original's machine code (`tests/player`, `bl_player_compare`): during a run of the original every call of the player's update, of the camera, of the buttons, of the start and of the return after a death is done again by the port on a copy of the state from before. All numbers of the player, his camera, jetpack, babe and gun, the random numbers and the order of the calls into other parts must be equal.

- 900 ticks of the reference inputs and four times 6000 ticks of random inputs in each of the 32 levels that start; besides 26 times 5000 ticks in each of 14 levels with the player put to random places of the level, his health and options changed and the jetpack given: about 7 million calls. What is left is listed below.
- Seen in these runs: all movement modes and nearly all of their states. Not seen: some of the performances with own animation sets (idling, special deaths); numbers 0, 1, 2, 3 and 7 of them were.

Checked in the whole program against the traces of the original (`.tmp/reference`, 15 levels with a start point, up to 1165 ticks): DESERT1, DESRTSWM, FORT5 and SPIRE1 are equal in position, speed, direction, animation, health, camera and random numbers in every tick. The first difference elsewhere is always a tick in which the original still waits for the disc and the port does not: models and floors arrive 1 to 3 ticks earlier. Enemies then shoot earlier and the random numbers go other ways. In SPORT1 the opening scene begins after 2 instead of 4 ticks of the follow camera; its height stops moving inside the last 15 units of a fraction that is cut off, and stays 30 units lower for that reason until the camera is reset.

The four recorded demos of the menu, given to the original from the start of their levels: no difference in 29000 calls of the player, camera and buttons. In the whole program with the original's loading times FORT1 (2962 ticks), DESRTANT (2886) and SPORT2 (2600) are equal to the end; SPIRE1 is equal for 2016 ticks, until its player leaves the continue screen another way than by going on, which the test cannot follow. Without these loading times enemies come 1 to 3 ticks earlier and the demos in the menu go other ways than on the console.

Different from the original on purpose:

- When a scripted camera is released in a tick in which the animations of the next movement mode are not there, the original can lose the movement mode and the player never moves again. The port keeps it.
- When the actor of a scripted camera is gone, the original takes the memory of the freed actor for its position for one tick. The port keeps the last position.

Not checked: inside the answers of other parts (each part has its own comparison); the tunnels between levels from their real entrances (the reference traces of them begin at a place no game begins), play with a real controller.

## Controls and motion

In place: the mouse and the right stick turn the view with every picture (`src/view/world/eye_track.*`), not with the 30 ticks; the camera keeps out of walls on the way; shots go to what the crosshair covers; a press shorter than a tick and a jump pressed up to four ticks too early count; field of view; aim help for controllers. All of it belongs to the modern controls and the picture: with the original controls the simulation gets the same inputs as before.

Checked:

- `view_motion`: camera and player on the screen in every picture of 40 s at 60, 144 and 240 pictures a second, in 15 levels, while he runs, turns, jumps, shoots, looks round, swims and dies. A step counts as out of line when it is more than twice its neighbours; there is at most one of the camera and two of the player in each run, where something steps between the camera and him. The turn of the view follows the hand to 0.01 units in every picture. `view_pops`: nothing of the level jumps into the picture with the soft distance (see "Picture of the world"). `frame_pacer`: the ticks spread evenly over the pictures of a display.
- `modern_controls`: twelve shots in different directions end within 20 units of the line through the crosshair; directions mean the picture in every position; jump, somersault, the bird of DESERT1 to ride on; with the jet pack each key goes its way and none at all keeps the height; in deep water of DESERT1 up and down, alone and while swimming, and staying at the surface while up is held.
- Played with scripted keys and mouse and looked at: ground, ledge, water, under water, jetpack, free look, rescue of a babe with its scene, the opening scene, 4:3, 16:9, 21:9.

Not checked: a real mouse and a real display with vsync; the bird in its own place in DESERT1.

## Several players

`src/game/` for up to four players, `src/session/` for a network, `--players N` for one screen; there is no online mode. What exists and what is left: [MULTIPLAYER.md](MULTIPLAYER.md).

Checked by `multiplayer` and `session`: joining and leaving, own input, camera, weapons, health, lives and return, scenes, two levels at once, level change, game over, four players at random in all levels without a script error, equal hashes of two runs and of a restored world; host and three clients over a bad network, joining in the middle, damaged packets. Split screens of two and four were looked at.

Not checked: two people with real controllers, a network between two machines.

## Weapons

In place (`src/game/weapons/` decides, `src/view/weapons/` draws): the pistol with its charge and the seven special weapons, ammunition, switching, taps, held and double taps, targets and their lock markers, all 31 kinds of shots with flight, homing, bounces and ends, rings, beams, mines and nukes, freezing, burning and the Xenomatic, enemy fire, damage by touch and by shot, reactions and deaths, power-ups and what they do to the guns, the script commands of these parts. State is kept for each player; two of them shoot in one world.

Checked against the original's machine code (`tests/weapons`, 13 entries `blasto_weapons_*` in ctest):

- Every function on random states, about 48000 calls: result, changed fields, calls into other parts and random numbers are equal.
- During a run of the original with somebody who shoots, each call of the weapons is done again by the port on a copy of the state: CITY1 with every weapon, SPORT1, SPORT2, FORT1, DESERT1, more than 80000 calls.
- Whole levels with walking and shooting at random, tick by tick, with the original's loading times as a plan (`tests/weapons/shooting.py`; every 250 ticks another special weapon): 13 levels, eight runs of 1950 ticks each, some shorter because the last life was lost. All 104 are equal to the end in places, speeds and health of all actors and shots, ammunition, charge and random numbers.
- `bl_weapons_soak`: 32 levels with one and with two players who shoot; a stored and restored world goes on the same way; silent under the address and undefined behaviour sanitizers.
- Pictures of shots, impacts, markers, rings and discs beside those of the original.

Different from the original:

- The model of a weapon just picked up is in the hand at once; the original loads it first.
- Which sparks an impact gives is drawn from the random numbers; where these differ because the original waited for the disc (FORT7 from tick 31 on), the other of the two kinds is seen.

Not checked: the fights with the bosses from start to end; two players against the original, which has only one.

## Sound

In place (`src/game/sound/` decides, `src/view/sound/` plays, `src/app/game/menu_sounds.*` for the menus):

- Banks of each level, single, tracked, random and attached sounds, distance and direction, fades, slides of the pitch, doppler, footsteps by the ground, the pause. Several players: the simulation places a sound for the nearest one, the view again for the one who sits here.
- The music: the sequencer of the console's library with the game's markers in the notes (sections, layers by danger, variables, macros), the danger from the enemies near, fades, a change of level that keeps the music.
- Speech of the hero and the cut scenes with the original's rules of who says what and when, cues of the cut scenes, the event at the end of a line. Lengths are counted in ticks by the simulation, so nothing depends on a sound device.
- The levels' reverb, mono, volumes of the settings (they begin where the original's do, 110 of 127).
- `blasto-sound music LEVEL --wav FILE` and `sound BANK NUMBER` write what is heard; the trace of `BlastoPC --trace` lists the sounds that start.

Checked against the original in the oracle:

- Sounds started, with tick, volume, direction and note, over 40 s with the recorded input (`walk`) and 30 s without: all equal in BABES and SPIRE1; equal but for one to three sounds of enemies and doors that appear some ticks earlier in SPORT1, SPORT3, DESERT1, FORT5, FORT7 (the original waits for its disc), and one tick apart in DESRTSWM. In CITY1, CITY3, SPORT2, DESRTANT and FORT1 the random numbers part when an enemy appears at another tick, after that only the kinds of sounds can be compared, not each one. FORT8 differs in three remarks of the hero, for the same reason.
- Music: every key-on of 20 s in 13 levels has the original's pitch and both volumes, at most one tick away; left over are notes the original loses because it has 24 voices. BABES as a wave: correlation 0.996.
- Volume by direction: 32490 cases equal. Length of a line: 114 of the hero's 342 lines within one tick.

Checked without the original: four minutes of every music with and without danger (not silent, sections change, spectrograms looked at), all 352 lines of speech (none silent, none noise), a minute of a level twice with the same samples, boot, title, sound screen and credits recorded. AddressSanitizer and ThreadSanitizer are silent over `tests/sound`.

Not checked: the music of the front end against the original (the oracle does not run the sound of `FRONTEND.EXE`), a real sound card, anybody's ears.

Different from the original:

- 64 voices instead of 24: notes and sounds the console would cut off are heard.
- Banks and music load at once; the original is silent for the time of the disc, about 12 ticks at the start of a level.
- After a saved state is loaded, the music begins again with its first section and a tracked sound without a loop that was under way is not heard to its end. The simulation itself is the same.
- Not a difference as far as the equal note volumes tell, but audible: the loudest places clip, as the console's chip clips. Most in `SWAMP_A` in danger: 5012 samples in four minutes at the volume the settings begin with, 61656 at full volume.

## Effects

In place (`src/game/effects/` decides, `src/view/effects/` draws): the emitters with their particles, the billboards, screen sprites (vortex, lives), bars of health, air, fuel and bosses, tints of the screen, the frame of the free look, steam, flames of jetpacks and jets, the ribbon to the player, smoke, steam and bubbles of bodies, the fan, blended lights; all script commands of these. Pictures are interpolated between ticks and fit any resolution and width.

Checked against the original in the oracle (`tests/game_effects/`, needs the disc): 35 000 updates of emitters, billboards with all their commands, 6 000 frames of the bars, 3 000 runs of the fan, shadows and effects of bodies over 400 frames, steam and blended lights: state and random numbers are equal. A stored state goes on the same.

Pictures looked at beside the original's: every kind of emitter and billboard, bars, lives, tint, look frame, steam, flames and ribbon one by one (`bl_effects_pictures`), and played levels with recorded input in SPORT1..3, CITY1, CITY3, DESERT1, DESRTANT, DESRTSWM, SPIRE1, FORT1, FORT5, FORT7, FORT8.

Not checked beside the original: the vortex and the puffs of the jetpack (seen in the port only, with a script made for it), the fan in play.

Different from the original:

- While the pause menu is open, emitters, billboards, steam, flames and ribbons stay in the picture and stand still. The original leaves them out then; during the title of a level the port does, too.
- In a picture wider than 4:3, billboards and flames of actors at the sides are drawn although the original counts these actors as not seen. Their animation stands still there, as the state is the original's.
- The original's cosine table wraps at 1.0: a spinning picture at angle 0 is turned over for one tick, and billboards that turn with the view are turned over on the left half of the screen. Not reproduced.
- The console's GPU leaves out triangles of more than 1023 x 511 pixels, so the glow of a lamp close by is not drawn. The view does the same for billboards and particles (measured at the original's size). Found by putting the player at 637 places of 29 levels in both programs.
- The billboard `Puff` uses a texture that is not on the disc; in the port it ends unseen.
- Not bound, because no script of the disc uses them and `commands.def` does not have them: 8008968C (colour of a billboard), 8008A268 (screen sprite with any texture), 800836EC (the constant 250000).

## Picture of the world

In place (`src/view/`, without the parts that have their own heading): levels with texture animation, water, translucent surfaces and polygons that scripts change; neighbour levels at their offsets; sky, horizon plane, fog, darkening, tint and sway under water; bodies with bones, rigid models and actors' own meshes with the lights, tints and mirrors of the original; round shadows and the outline of the player, lying on the floor; the camera, wider pictures (more at the sides), interpolation between ticks with cuts; the draw distance as a setting (1 to 10 times the console's), with a soft end; the preset `original` (512 x 240, nearest texels, 15 bits with dither).

Checked beside the original in the oracle, with `tools/blasto-shot`: it takes camera, poses and state out of the original's memory in the frame that is drawn, and draws the same with the port's code. Mean difference of a channel (0..255, slightly blurred, so that the console's pixels do not count) over 16 places in each of the 13 levels: 3.4 to 5.9. A good part of it is that the console cuts colours to 5 bits and so is 3 to 4 levels darker. The places with the largest differences were looked at: there the console drops or bends polygons close to the camera.

    python3 tools/blasto-shot/capture.py --level SPORT1 --visit 16 .tmp/shots/SPORT1     # needs the oracle and the disc
    .tmp/build/tools/blasto-shot/blasto-shot --data <gamedata/convert> .tmp/shots/SPORT1/*.json
    python3 tools/blasto-shot/compare.py .tmp/shots/SPORT1 --sheet .tmp/shots/SPORT1.png

The running game with the recorded input was looked at beside the original's pictures in the 13 levels; while the simulation stands where the original does, the pictures agree as well as those. Of the 19 passages between levels and BABES most cannot be compared like this: the port begins them at another place than the oracle, which starts them out of turn. They were only looked at.

Also checked: OpenGL and Vulkan give the same picture (mean difference below 0.2, at edges), the validation layer is silent; AddressSanitizer and UndefinedBehaviorSanitizer are silent over 450 ticks in DESERT1, DES2CIT and SPIRE1. A picture of a captured moment at 1080p with 4 samples takes 0.1 to 0.4 ms, up to 1.5 ms at four times the distance (`blasto-shot --bench`, RTX 5090, OpenGL). `tests/view_scene` checks the arithmetic without a device.

Glass (setting `clear_glass`, on by default, off in the preset `original`): translucent polygons without a picture on moving objects, such as the cages in SPORT1 and SPORT2, the shield in SPORT3 and the pieces of the puzzles. All layers are drawn with 40% of their light, then the nearest, picked by the depth, with the rest; panes seen from the side are brighter (`draw_in_layers` in `static_mesh.cpp`). Windows of the levels themselves and glowing effects stay as they were. Looked at: the cage of SPORT1 with OpenGL and Vulkan, the shield of SPORT3 with OpenGL; not the puzzles.

The soft distance (setting `distance_fade`, on by default, off in the preset `original`). Things vanished for three reasons: the level's polygons are left out one by one beyond 10 500; actors and items exist only within a distance of their own; neighbour levels are attached and taken away at once. Now the level fades from pixel to pixel over the last 30% of the distance into what lies behind it, sky included. Doors, blocks and platforms that are not actors yet are drawn from the level's data. What comes or goes far away by distance takes 0.4 s. What the game lets appear or vanish itself (teleports, shots, explosions, picked-up items) stays sudden, and the simulation knows nothing of all this.

`bl_pops` (`tests/view_motion`) plays a level at 240 pictures a second and counts the pixels that change from one picture to the next although nothing moved there; the test `view_pops` does it for SPORT1 and DESERT1. Part of the picture that jumps, in % per minute, over 96 s without effects:

| Level | without | with |
| --- | --- | --- |
| SPORT1 | 52.5 | 14.5 |
| DESERT1 | 20.3 | 0.2 |
| SPIRE1 | 7.3 | 0.0 |
| FORT8 | 4.9 | 2.0 |
| DES2CIT | 2.4 | 2.3 |
| CITY1 | 2.1 | 2.6 |

SPORT2, DESRTSWM, FORT1, DES2SWM1 and JET2CIT are below 1 either way. What is left was looked at: teleporting enemies, flashes, blinking lights, jets of steam, the fall through a water surface (the rest of SPORT1), walls that pass close to the camera.

Checked: traces of 8 levels are equal with the setting on, off and in the preset `original`; the 400 pictures of `original` are equal to those before the change; three back ends, split screen, the validation layer. The level editor shows the whole level without the fade. Cost with 4 samples on an RTX 5090, Vulkan: at most 0.006 ms of the graphics card at 1920 x 1080 and at 2400 x 1080; a software renderer takes up to 26% longer.

Still sudden or different: enemies with a mesh of their own that are removed far away; levels' moving objects without a stand-in, which only fade in once they are actors; between about 7 350 and 10 500 the level is paler than before; over the lava of SPIRE1 two surfaces that fade at the same place may show through each other. Not measured on a phone.

Not checked: other graphics cards.

Different from the original:

- A depth buffer instead of sorted polygons: nothing flickers through. Decals and layers are pulled forward by the same order the original sorts them in.
- Perspective texture coordinates, corners not rounded to pixels, fog from pixel to pixel instead of from corner to corner. The preset `original` does not bring the old way of these back.
- Titles and other things that stand before the camera are never cut by a wall.
- While the title of a level is shown the original leaves out the shadows; here they stay.
- Water farther than 9500 above or below the eye is left out like other polygons.
