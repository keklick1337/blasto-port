# The oracle

`tools/oracle` runs the machine code of the player's own `BLASTO.EXE`, `BABES.EXE`, `FRONTEND.EXE` and `SCUS_944.12` and shows what the original does: pictures, the state of every actor per frame, the result of a single function. Ported systems are compared with it. It is a developer's program: never linked into the game, never shipped, and what it writes comes from the disc, so it stays in `.tmp/` and out of the repository.

It interprets the CPU (delay slots, `lwl/lwr`) and the GTE in integers with its limits and flags, and replaces the PsyQ library at function level: disc, GPU, pads, vertical blanks, events, memory cards. `libgte`, `libsnd`, `libspu`, `rand` and everything of the game itself are the original's code; the sound chip is a model behind its registers. The GPU is a software rasterizer on 1024x512 16-bit VRAM.

## Build

    cmake -S tools/oracle -B .tmp/build-oracle -G Ninja && ninja -C .tmp/build-oracle

It is also part of the project's build. The disc image is `--disc FILE`, else `$BLASTO_DISC`, else `.tmp/Blasto.cue`, else the image beside the decompilation's checkout (`../blasto-decomp/disks/Blasto/Blasto.cue`).

Tests: `tests/oracle` (`ctest -R blasto_oracle`); the cases that need the disc are skipped without it.

## Time

A **tick** is one pass of the game's main loop: 1/30 s, two vertical blanks. `tick` in traces, `--frames`, `--shot at:` and the input file all count passes completed since the program started; line `N` of the input is what pass number `N` (from 0) reads, and the state after it is the trace line with `"tick": N+1`. Loops inside a pass (the map screen, waits) count one tick per two vertical blanks and are marked `"nested": 1`; `frame` and `game_time` of the game do not advance there.

A run depends on the disc and the input only. Running at once, tick by tick, or from a snapshot gives the same bytes.

## Command line

    O=.tmp/build-oracle/blasto-oracle
    $O levels
    $O run --level SPORT2 --frames 400 --shot every:30 .tmp/shots --trace .tmp/sport2.jsonl
    $O run --level SPORT2 --input walk.txt --frames 600 --no-draw --snapshot 0 .tmp/end.snap
    $O run --from .tmp/reference/FORT1/start.snap --frames 60 --break func_80041B8C
    $O run --level SPORT1 --frames 900 --wav .tmp/sport1.wav --no-draw
    $O run --exe BABES --level BABES --frames 300 --shot at:300 .tmp/shots
    $O run --exe SCUS_944.12 --frames 700 --shot every:60 .tmp/boot     # from power on
    $O call rsin 512 --ram .tmp/reference/SPORT1/start.snap
    $O info .tmp/reference/SPORT1/start.snap

`--help` lists every option. Functions are `func_80041B8C`, a plain address, or a library name (`rand`, `rsin`, `csqrt`); names and addresses are those of `BLASTO.EXE` and are moved for `BABES.EXE`. Arguments of `call` are numbers or `str:text`.

A fault (bad address, `break`, the game's own fatal error routine, no tick for a long time) ends the run with exit code 3, the registers and a backtrace with function names.

### Input file

One line per tick, the port's replay format: `frame buttons_hex [lx ly rx ry]`, `#` starts a comment. A line stays in force until the next one, so ticks may be left out. Sticks are 0..255 with 128 in the middle; a script that moves a stick makes the pad an analog one.

| bit | button | | bit | button |
|---|---|---|---|---|
| 0001 | L2 | | 0100 | select (map) |
| 0002 | R2 | | 0800 | start (pause) |
| 0004 | L1 | | 1000 | up |
| 0008 | R1 | | 2000 | right |
| 0010 | triangle | | 4000 | down |
| 0020 | circle | | 8000 | left |
| 0040 | cross (jump) | | 0200, 0400 | L3, R3 |
| 0080 | square (shoot) | | | |

### Trace

One JSON object per tick. The names are those of `src/game/state/fields.def`, which the oracle includes when it is built; vectors are arrays, references are addresses of the original.

| key | content |
|---|---|
| `tick`, `nested` | see above |
| `rng` | seed of `rand` |
| `frame`, `game_time`, `level_id`, `next_level`, `paused`, `babes_saved`, `enemies_killed` | GameState |
| `camera_pos`, `camera_rot`, `camera`, `buttons`, `movement_mode`, `max_speed`, `controls_locked`, `lives`, `air` | PlayerState |
| `player` | the player's actor |
| `actors` | all actors in the order of the original's list (newest first): `addr`, `name` (model, `null` without one), and the fields that matter for comparisons; every known field with `--full` |
| `levels` | the loaded level parts |
| `sound` | voices keyed on (`addr` in sound RAM, `pitch`, `vol`), speech and music streams started (`xa_start`: sector, file, channel) and stopped, since the last line; absent when there were none |

## Python

`tools/oracle/oracle.py` drives the same machine through `libblasto_oracle.so`:

```python
import sys; sys.path.insert(0, "tools/oracle")
from oracle import Oracle

o = Oracle()                                    # Oracle(draw=True) for pictures
o.load(".tmp/reference/SPORT1/start.snap")      # or o.start_level("CITY1"); o.run(200)

# Call a function on prepared memory.
v = o.alloc(12); o.write_words(v, [100, 200, 300])
print(o.call("rsin", 512), o.call("func_80041B8C", v, o.player + 0x1F4))

# Fields by name.
p = o.actor(o.player)
p.pos = (-20370, -30, -5011); p.health = 100
print(p.vel, p.anim_id, p.all())
print(o.view("GameState", o.game).level_id)

# Random cases from one state: mark() and rewind() take about a millisecond.
o.mark()
o.input(0x1000); o.run(30); print(p.pos)
o.rewind()

# Watch or replace functions.
with o.calls("rand", 0) as calls:
    o.run()
print(len(calls))
o.on_call("rand", lambda o: 5)                  # returns a number: replaces it; None: lets it run
```

`o.trace()` is a trace line as a dictionary, `o.picture(path)` saves the frame, `o.input_script(text)` takes an input file. Memory from `alloc` lies in the area of the console's kernel, which the game does not use. An `OracleError` carries the backtrace; after one, `rewind()` or `load()`.

## Whole levels beside the original

    BLASTO_DISC=disc.cue python3 tests/lockstep/levels.py BUILD_DIR SPORT1 7 2000
    BLASTO_DISC=disc.cue python3 tests/lockstep/levels.py BUILD_DIR ALL 7 2000

plays a level in both programs with the same random buttons (here seed 7, 2000 ticks) and compares every value of the trace: random numbers, game, player, camera, all actors in their order. The first tick that differs is printed with what differs. `--input FILE` takes a script instead. Everything is left in `.tmp/lockstep`.

The port has its data at once, the original waits for the disc. So the original's run is also written down as a load plan (`tools/oracle/load_plan.py`, the format is explained there): in which tick a cell, a model, a texture was there, when the disc was too busy to speak. The headless runner of the port (`tests/lockstep/runner.h`, `play_level`) follows the plan; what differs then is no matter of loading times. Menus have no cursor in the port's simulation: a run ends when somebody chooses something else than to go on.

To find the cause of a difference:

- Different random numbers: hook `rand` for the tick in question (`o.on_call("rand", ...)`) and count the callers from `o.backtrace()`; the number of steps between two seeds says how many calls are missing.
- A different value of an actor: hook the functions that write it and print their arguments.

### Visits

The random buttons see little of a level. `host.record(PREFIX)` in a script of `tests/playthrough/` writes down what it did, as an input file and a file of pokes: lines `tick set player.pos_x 100` for everything it changed by hand (places, health). Both programs can play these:

    python3 tools/oracle/load_plan.py SPORT2 a.input 1300 a.loads --pokes a.pokes --trace a.orig.jsonl
    BUILD/tests/lockstep/play_level BUILD/gamedata SPORT2 1300 a.port.jsonl a.input a.loads a.pokes --full
    python3 tools/compare_traces.py a.orig.jsonl a.port.jsonl

So the player can be put beside every placement of a level, or a fight be played, in the original as well. What differs for a tick or two after a jump is mostly the disc: the lines `made` and `unmade` of the plan say when a model was in the list of the original. Fields that hold a triangle, an actor or a level are compared as present or not.

`ctest` runs all 31 levels for 1000 ticks (`blasto_lockstep`; needs `BLASTO_DISC` and imported data).

## C++

`tools/oracle/src/oracle.h`, library target `oracle`: class `Machine` with `start_level`, `run_ticks`, `set_input`, `r32`/`w32`, `scratch_alloc`, `call`, `on_call`, `save`/`restore`, `trace_line`, `picture`. `tests/oracle/machine_test.cpp` shows each. Do not link it into anything but tests and tools.

## Levels

`run --level` takes the number or the name. The number is the index in the original's level table (`D_800BFB50`); numbers that are missing here are empty entries.

| | |
|---|---|
| main levels | 0 SPORT1, 1 SPORT2, 2 SPORT3, 7 DESERT1, 8 DESRTANT, 9 DESRTSWM, 12 CITY1, 14 CITY3, 15 SPIRE1, 17 FORT1, 21 FORT5, 23 FORT7, 24 FORT8 |
| gallery | 3 BABES, played with `--exe BABES` |
| connecting parts one can stand or swim in | 28 DES2SWM2, 29 DES2SWM3, 34 FRT7TO1, 40 CIT2SEWR, 41 SEW2SPIR, 44 FRT2RCV, 48 DES2CIT, 49 SWPTOEND |
| connecting parts without a start point | 25 DES2ANT1, 26 DES2ANT2, 27 DES2SWM1, 32 SWP2DES1, 37 SPR2FRT, 38 JET2CIT, 39 CIT2JET, 45 FRT2LCV, 46 FRT2THN, 47 SP3TOSWP |
| not on the disc | 30 TEST1, 31 TEST2 |

The connecting parts are loaded beside a main level in the real game. Started alone they run, but where the player appears means nothing, and in those without a start point he falls for ever.

## Reference material

    python3 tools/oracle/reference.py            # all levels and the front end, .tmp/reference, about 0.8 GB
    python3 tools/oracle/reference.py CITY1 FRONTEND

Make it again after a change of the oracle: snapshots carry a version. Every `.tmp/reference/<level>/` holds:

| file | content |
|---|---|
| `info.json` | `control_tick`: first tick at which the player obeys the pad; `kind`: `walk`, `swim` or `gallery`; `start_point`; lengths |
| `start.snap` | the machine at `control_tick`: the usual starting point for `call`, `--from` and tests |
| `idle.jsonl`, `idle/*.png` | trace of every tick and a picture every 30 ticks, nothing pressed |
| `walk.txt`, `walk.jsonl`, `walk/` | the same with a script: run, jump, jump while running, shoot, turn, walk back (swimmers: dive, rise, sidestep, turn, shoot) |
| `screens.txt`, `screens.jsonl`, `screens/` | the pause menu and the map |
| `*_end.snap` | the machine after the last tick |

A main level begins with about 28 free ticks, then its episode card stops the world until tick 190 or so; SPORT1 goes on with the flight of the rocket until 470. In FORT1 the player is shot within seconds if he does nothing, and the script runs him over an edge in some levels: deaths and restarts in the traces are the game's.

`.tmp/reference/FRONTEND/` holds the cards shown before the title (`boot_*.png`), one picture per screen (title, options, controller, sound, load without a memory card, credits, start of the game) with the input that leads there, and `title.snap`.

To play a reference again: `$O run --level SPORT2 --input .tmp/reference/SPORT2/walk.txt --frames 875 --trace ...`.

## Limits

- It has not been compared with a console or an emulator. What speaks for it: the tests, and the pictures, which were looked at for every level.
- Time inside a frame is not modelled. The game always gets its two vertical blanks per pass and never drops to a lower rate; disc reads finish almost at once, so streamed parts and speech begin a little earlier than on a console.
- Movies are skipped: the video decoder does not exist here. The front end goes on as if each had been watched.
- No memory card is ever inserted, so the save and load screens only show their messages about that.
- The rasterizer does not reproduce the GPU's exact edge and texture rounding everywhere. Compare pictures by eye or with a tolerance, and logic through traces. Dithering is off unless `--dither`.
- Reverb is not modelled in `--wav`.
