# Architecture

The contract between the parts of Blasto PC. When code and this document disagree, fix one of them in the same commit.

## 1. The original, in short

`BLASTO.EXE` is a native kernel (renderer, collision, animation, player, effects, sound) plus a virtual machine that runs the script modules `MODULES\*.GP` of the disc: 41 456 instructions, 426 different commands. Levels, enemies, pickups, doors, menus and tuning tables are scripts; the kernel gives them commands. `FRONTEND.EXE` is the title, options, memory card and movies; `BABES.EXE` is `BLASTO.EXE` without some debug code. Data is in `BLASTO.DAT` with the directory `BLASTO.LFS`; movies (`.STR`) and speech (`.XA`) are separate files.

The port keeps that split: the kernel is C++ (`src/game/`), the scripts become Lua.

## 2. Layers and directories

| Directory | Contents | Namespace, target prefix |
|---|---|---|
| `third_party/` | vendored libraries | |
| `src/engine/`, `src/render/`, `src/audio/`, `src/input/`, `src/i18n/`, `src/media/`, `src/net/`, `src/formats/` (general formats) | the engine from silent-hill-pc: window, RHI, 2D and 3D drawing, sound output, input, files, mods, console, log, Lua host, movies, network transport | `sh::`, `sh_` |
| `src/formats/blasto/` | readers of Blasto's own formats (LFS, TIM, BOF, BLO, BLF, NMC, VAB, MMD, XH, GP): pure, bytes in, structures out | `blasto::fmt`, `bl_formats` |
| `src/import/` | first start: disc image → `<exe>/gamedata/` | `blasto::import`, `bl_import` |
| `src/game/` | the simulation: world, levels, collision, actors, animation, player, weapons, camera, effects' state, script binding. No rendering, no audio, no window | `blasto::`, `bl_game` |
| `src/session/` | a world shared over a network: host, client, snapshots and their changes, messages. No sockets, no UI ([MULTIPLAYER.md](MULTIPLAYER.md)) | `blasto::session`, `bl_session` |
| `src/view/` | presentation of a `World`: level, actor and effect rendering, HUD, sound playback of events | `blasto::view`, `bl_view` |
| `src/app/` | the program: main loop, screens, menus, saves, settings, developer tools | `blasto::app`, `BlastoPC` |
| `gamedata/` | in git: the game's scripts in Lua (`scripts/`) and the texts of the menus (`text/`). The build copies it beside the exe; the import adds its output there | |
| `tools/`, `tests/` | command line tools, the oracle, tests | |

`src/game/` depends only on `bl_formats`, the engine's Lua host, log and file system. `src/view/` reads a `const World`. Nothing in `src/engine` and the other engine directories knows Blasto.

## 3. Data

- `<exe>/gamedata/convert/`: what the import writes: levels and models as glTF 2.0 (`levels/*.glb`, `models/*.glb`), what stands in a level (`levels/*.json`), the list of levels (`levels.json`), demos (`demos/*.json`), `textures/**.png`, `sounds/**.wav` + JSON, `music/*.json`, `movies/*`, `speech/**.wav`, `tables/*.json`. No code: the scripts are in git. `version.json` names the import version; another version imports again. The formats are read and written by `bl_open` ([FORMATS.md](FORMATS.md#open-files)); the readers of the disc's formats (`bl_formats`) serve the import, and the game where a mod brings such a file. `blasto-import --raw` also keeps the archive's files as they are, in `raw/`, for tests and tools.
- `<exe>/gamedata/` (from git) and `<exe>/mods/<id>/` overlay it through the VFS: a mod replaces any file by its path.
- The disc image is found beside the exe, in `data/`, by `--image`, or asked for by the first-run screen. After the import it is not needed.

## 4. The simulation

`blasto::World` owns the whole game state. Two worlds can exist at once.

- **Tick.** `World::tick(const TickInput&)` is one original frame: 30 Hz (two VBlanks). `TickInput` holds one `PlayerInput` (buttons as semantic bits, sticks, view yaw and pitch for modern controls) per player slot. Rendering is separate and interpolates between the previous and the current tick.
- **Order.** A tick runs its parts in the order of the original main loop (`main.c`, `func_80038E14`), so results can be compared with the oracle frame by frame.
- **Players.** `World::players()` is an array of slots (`kMaxPlayers = 4`), one in use unless others join (`TickInput::join`, `leave`). No code asks for "the player" silently: `World::player(slot)`, `World::nearest_player(position)`, or the script binding's rule for `player` (its owner, else the player who set it off, otherwise the nearest one; a script that locks the controls keeps its player until it unlocks them).
- **Entities.** Actors, levels and script owners have an `EntityId` (index + generation) unique within a world. State refers to entities by pointer only inside one tick or through `EntityRef`, which resolves an id; a removed entity resolves to null.
- **Determinism.** The same inputs give the same state: the random generator, the timers and the iteration order are in the `World`. `World::hash()` covers all of the state and the tests compare it. No floats in state that feeds back into the simulation.
- **Events.** The simulation asks for sound, music, speech, screen shake, rumble, messages and movies by appending to `World::events()` (typed records with the entity and position), which the view drains after the tick. A server can forward them.
- **Snapshot.** Every state structure can be serialized (`save_state`, `load_state`). Script state is plain data: a script is a function name and an integer `pc`, never a Lua coroutine or closure. `StateIo::Part` marks where each object begins, so that a change can be sent instead of the whole.

`src/session/` builds host-authoritative play with prediction on this; what it does and what is missing is in [MULTIPLAYER.md](MULTIPLAYER.md). The network game itself is not part of the first release.

## 5. Scripts

The GP modules of the disc are translated into Lua, one file per script: `gamedata/scripts/` in git, translated by `tools/blasto-scripts` with the translator `src/scripts/` (`bl_scripts`; it does not know the game); the names of variables and parts and the comments were added afterwards. A script is a Lua function that waits as if it could stop anywhere, with parts for events and subroutines:

```lua
script("COP", "OBJ", function(self, s)
    self.health = 100
    self:on_event(part.on_hit, event.hit)
    while true do
        self:play_sound("am01", 18)
        s:wait(30)
    end
end)

function part.on_hit(self, s)
    ...
end
```

Script state has to be plain data (section 4), so no coroutine keeps the place. `script_form.*` reads a file before Lua does and turns the loops and ifs around a wait into jumps: every beginning and every place behind a wait has a number, a script keeps that number in `pc`, and the function is called again and goes there. `module.lua` lists the addresses of the original for these places; they are what saved games and the comparison with the original use. The translator finds loops, ifs and parts in the original's jumps (`src/scripts/structure.*`); no script has a `goto`.

- `self` is the object the script belongs to (an actor, the game, a level, a group); its fields have names, the same in C++ and Lua (`src/game/state/fields.def` is the one list: offset in the original, type, name).
- Commands have readable names (`src/game/script/commands.def`: number, name, arguments). Pure logic commands are translated inline (`+`, `==`, jumps); the others are methods of an object (`self:set_anim(3)`), of the running script (`s:wait(30)`) or of the game (`game.random(10)`), bound in C++ by the part of the game they belong to.
- The semantics of the interpreter (`pathkern.c`: per-script value and call stacks, waits, triggers by event number, children, messages, "with" on another object, pause counts) are kept exactly, and so is the order scripts run in.
- `tests/script/` proves the translation: every script of the disc against an interpreter written from the decompiled code, on the same objects.
- Everything can be overridden by a mod by the script's name.
- [SCRIPTING.md](SCRIPTING.md) is the guide: writing scripts, binding commands; [LUA-API.md](LUA-API.md) the reference.

## 6. Checking against the original

`tools/oracle` is a test program of the project's own that interprets the machine code of the player's `BLASTO.EXE` with the library calls (disc, GPU, SPU, pads) replaced, so it can: run a level with recorded input, print the state of the actors every frame, save the picture of a frame, and call a single function on prepared memory. It is never part of the game and is not linked into it. Ported systems are compared with it: functions on random input, levels as traces of positions and states.
