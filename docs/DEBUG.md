# Debug menu

Aids for people who make mods, look for mistakes or just want to look around: a menu over the running game. Everything in it is off until you switch it on.

## Open it

1. OPTIONS, PC SETUP, GAME, **DEBUG MENU**: on. (Or `debug_menu = 1` in `config.cfg`, or `--set debug_menu=1` for one run.)
2. **F10** while a level is played; F10 again, or going back from the first page, closes it. With the switch on, the settings of the pause menu have a line DEBUG MENU as well: the way for a controller and for a finger.

The console command `debugmenu [page]` works without the switch; `debugmenu off` closes it. Pages: `player`, `level`, `world`, `spawn`, `picture`, `sound`, `actors`, `scripts`.

It is used like the other settings: arrows, Enter and Escape, a controller, the mouse or a finger. The line below the list says what the chosen entry does. The game stands still behind the menu; what you change is done in one or two steps of the game that go by at once. WORLD, GAME GOES ON BEHIND lets it run.

There is no menu in the gallery, in the demo of the title, in unattended runs (`--input`, `--trace`, `--ticks`), and while the game itself waits for an answer (continue, map).

## Pages

### PLAYER

| Entry | What it does | Console |
|---|---|---|
| INVULNERABLE | nothing hurts him | `god` |
| ENDLESS AMMUNITION | also fuel of the jet pack and air under water | `endless` |
| UNSEEN BY ENEMIES | enemies do not notice him until they are hit. Turrets wake up all the same, and who already chases him goes on | `unseen` |
| FLY THROUGH WALLS | jump rises, dive sinks | `noclip` |
| REFILL | health, ammunition, air | `refill` |
| SPECIAL WEAPON | one of the seven, or none; the level of the pistol. The player carries one special weapon at a time, so there is no "all weapons" | `give WEAPON [ammo]` |
| JET PACK | puts it on or takes it | `jetpack [on]` |
| LIVES, CONTINUES | 0 to 99 | `lives N`, `continues N` |
| TO THE CHECKPOINT | the last one, or the start of the level | `checkpoint` |
| TO THE FREE CAMERA | puts him where the free camera is, and ends it | `go X Y Z` |

### LEVEL

| Entry | What it does | Console |
|---|---|---|
| GO TO A LEVEL | a new game begins there; FORT1 asks for one of its three start points | `level NAME [start]` |
| START AGAIN | this level as a new game | `level NAME` |
| BABES SAVED, ENEMIES KILLED | done / all | |
| LEVEL FLAGS | the switches that things of this level wait for, each with the models that name it. Setting one opens or wakes what it closes; scripts that wait for something else are not reached | `flag [N] [on]` |
| SHOW HIDDEN THINGS | what waits for a flag is there at once | `hidden` |
| DEBUG OF THE ORIGINAL | a switch the original has inside: L2 and R2 together lift the player, some doors open sooner | `original_debug` |

A level that is begun from here saves itself into `auto.save` like any other. Switch AUTOSAVE off to keep an older one.

### WORLD

| Entry | What it does | Console |
|---|---|---|
| SPEED OF TIME | 10% to 400% | `speed FACTOR` |
| TIME STANDS, ONE STEP | also without the menu | F6, F7; `pause`, `step` |
| GAME GOES ON BEHIND | the game runs while the menu is open, without your buttons | |
| ENEMIES STAND STILL | they can be hit, but do nothing | `freeze` |
| HOW NEAR | for the two below; ALL is everywhere | |
| KILL ENEMIES | as a strong shot does | `kill [radius]` |
| REMOVE ENEMIES | without a trace; they do not come back | `vanish [radius]` |

### CREATE

Enemies, pickups, babes and traps of all levels, in front of the player: the model on the left, its script or meaning on the right. What is made this way belongs to no placement: it does not come back and counts for nothing. Doors, platforms and triggers are parts of their level and are not in the list; the [level editor](EDITOR.md) puts them anywhere. Console: `spawn` lists the models, `spawn MODEL [distance]` makes one.

### PICTURE

| Entry | What it shows | Console |
|---|---|---|
| FREE CAMERA | closes the menu: W A S D, Q and E, mouse, wheel for the speed | F4; `fly` |
| WIREFRAME | edges only | `wireframe` |
| COLLISION | the triangles around the camera: green floors and ceilings, blue walls, orange unsafe, red what hurts, light blue what one passes through. Without the polygons of moving models | `collision` |
| NAMES AND BOXES | model, health and the box in which actors meet: red enemies, green pickups, pink babes, white the player, grey dead, blue all others | `boxes` |
| POSITION | a line with the player, the camera and the frame | `position`; `pos` |
| HIDE THE BARS | no bars, numbers, texts and crosshair | `hud` |
| FRAME COUNTER | | F3 |

### SOUND

Music of each level, the lines of Blasto and of the scenes, the sounds of the banks this level has loaded, and the movies. A sound marked GOES ON is stopped by the key that clears a line (Delete), or by SILENCE. The [panels of the editor](EDITOR-PANELS.md) have all banks of the game, not only those of the level.

### ACTORS

All there are, the nearest first. An actor's page has its place, health and number of the placement, GO THERE, KILL, REMOVE, and the scripts that run on it. Console: `actors [number]`.

### SCRIPTS

How many run, those of the player, the game and the level, and the errors. A line is `name  (SCRIPT.part)`: the name other scripts stop it by, and the code that runs in it, with its file below; children stand further to the right. ERRORS lists scripts that were asked for and do not exist, and the last errors of the log with file and line. Console: `script NAME`, `lua CODE`.

## Other keys for developers

| Key | |
|---|---|
| the key left of `1` | the console; `help` lists the commands |
| F3 | frame counter, with times, with the profiler |
| F4 | free camera |
| F2 | [level editor](EDITOR.md), and back; F5 ends a try from it |
| F6, F7 | stop the time, one step |
| Shift+F2 | developer panels |
| F10 | debug menu, when it is switched on |
| F12 | screenshot, with Shift without the menus |

## For contributors

`src/app/screens/debug_menu.*` is the menu and only asks. `src/app/game/debug_aids.*` does it: switches are put on before a tick and taken back after it, and what is asked for once is done within a tick. So a saved game, a hash or a comparison never holds a switch, and with everything off the world is the same bit by bit (`tests/debug_menu`). Whatever makes, moves or kills something is a function of `src/game/debug/debug_tools.h`. The log says when a game was played with aids.
