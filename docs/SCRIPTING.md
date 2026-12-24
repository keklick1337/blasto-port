# Scripts

Levels, enemies, doors, pickups and menus of Blasto are scripts. On the disc they are code for an interpreter inside the game (`MODULES\*.GP`); the port has them translated into Lua, and runs that Lua with the interpreter's rules. This page is for people who change or add scripts and for developers who write the commands in C++. Every command, event and field is described in the [Lua reference](LUA-API.md).

| Where | What |
|---|---|
| `gamedata/scripts/<module>/<item>/<script>.lua` | the game's scripts, one file each, in the repository and in every package |
| `gamedata/scripts/<module>/module.lua` | the list of a module's items and scripts |
| `scripts/mods/*.lua` in a mod | scripts of a mod |
| `src/game/script/commands.def` | all commands: name, arguments, result, meaning |
| `src/game/state/fields.def` | all fields of objects and of the game |
| `src/game/script/events.def` | all events |
| [LUA-API.md](LUA-API.md) | the three lists as a reference, with examples |

## A first script

```lua
script("MYLAMP", "OBJ", function(self, s)
    self:play_sound("am01", 18)
    while true do
        self.hidden = 1 - self.hidden
        s:wait(30)
    end
end)
```

A script of a mod ([MODDING.md](MODDING.md)) replaces the game's script with the same name; a new name can be started by other scripts (`self:spawn("MYLAMP")`) or by C++.

- `script(name, kind, function)` declares it. Names have up to 8 characters and case matters. The kind says what it runs on: `OBJ` an actor, `LEVEL`, `TAGGED` (a surface or part of a level), `GLOBAL` (the game), `COMMON` (a group of actors).
- `self` is the object the script belongs to, `game` the game, `s` the running script itself.
- The script runs until it waits or its function ends. `return` ends it early.
- Lua's coroutines, `math.random` and the clock are not to be used: two machines must compute the same. Use `game.random(n)`, 0 to n - 1.

## Waiting

`s:wait(n)` lets n frames pass, 30 a second, and the script goes on behind it. Other commands wait for something: `self:wait_anim_finished()`, `s:wait_message()`, `s:load_module_item(...)`. They may stand in loops and ifs, wherever a statement may stand.

**Local variables are lost over a wait.** Keep what is needed later in a field of the object (`self.script_int_a`) or among the script's own values:

```lua
script("MYDOOR", "OBJ", function(self, s)
    s:reserve(1)                 -- s[-1], 0 at first
    while s[-1] < 40 do
        s[-1] = s[-1] + 1
        self.pos_y = self.pos_y - 16
        s:wait(1)
    end
end)
```

Everything a script knows is therefore plain data, and that is what makes saved games, replays and network play possible: the game writes down the values and the place where the script waits, not a Lua function in its middle. For this the file is rewritten before Lua reads it (`src/game/script/script_form.h`): each wait gets a number, and the function is called again and goes to it. A script sees nothing of that, but there are a few rules, and breaking one is an error with its line when the file is read:

- A wait is a statement of its own, or the right side of an assignment: `self.object_a, _ = self:wait_x()`. It cannot be inside a condition or an expression.
- No wait in a `for` loop, whose counter would be lost: use `while` and `s[-1]`. No wait inside of a function within the function.
- A command that waits for something is asked again in every frame with its arguments worked out anew.

## Parts

A script can have parts, for events, for code that runs beside it and for subroutines:

```lua
script("MYGUARD", "OBJ", function(self, s)
    self:on_event(part.hit, event.hit)
    self:spawn(part.blink)
    while true do
        s:call(part.step)
        s:wait(30)
    end
end)

function part.step(self, s)
    self.rot_y = self.rot_y + 512
    s:wait(5)
end

function part.blink(self, s)
    while true do
        self.hidden = 1 - self.hidden
        s:wait(4)
    end
end

function part.hit(self, s)
    self:play_sound("am01", 18)
end
```

- `function part.name(self, s)` stands behind its script. `part.name` can be given to every command that takes the name of a script: `spawn`, `spawn_child`, `on_event`, ...
- `s:call(part.name)` runs a part as a subroutine, which may wait. Arguments: `s:push(a, b)` before it and `s:call(part.name, 2)`; the part finds them in `s[-2]`, `s[-1]`. `return s:ret(value)` gives a result, which is in `s.result` after the call. A plain `return` in a subroutine goes back too, `s:finish()` ends the whole script.
- `return s:jump(part.name)` goes on in another part and does not come back.
- `at("COP")` and `at("COP", "walk")` are the code of another script of the same module, and of a part of it.
- `event.hit` is the number of an event; [all events](LUA-API.md#events).

## Objects and fields

An object is a number. It can be kept in any variable, compared, and passed as an argument; 0 is no object. `self.object_a.health` reads a field of the object that `object_a` names.

- Numbers are whole and have the size of the field; what does not fit is cut off, as in the original. Angles have 4096 steps for a full turn, 4096 is also 1.0 for scales, and y grows downwards.
- A vector is three fields: `pos_x`, `pos_y`, `pos_z`. An array has numbers from 0: `game.light1_color_0`.
- Reading a field of an object that is gone gives 0, writing to it does nothing. A name that does not exist is an error: the script is stopped, the message is in the log, and the game goes on.
- In a script of the game (`GLOBAL`), `self` and `game` are the same.
- `game.player` is a player's actor. With several players it is the one who set the script off: who touched, shot or used the object, or whose own script it is. A script nobody set off takes the nearest player. The same holds for the other fields that every player has (`camera`, `lives`, `buttons`, `air`, ...).

## Commands

```lua
self:set_anim(3)                         -- works on an object
local angle = game.random(4096)          -- needs no object
s:set_script_name("main")                -- works on the script itself
local found, open = self:get_shared_value("GATE", 2)
_, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(5)
```

The [reference](LUA-API.md#commands) lists them by topic. An `out` argument is not passed: it comes back as a further result behind the command's own one. If a command has nothing to give, the result is `nil`, and assigning `nil` to a field or to `s[-1]` keeps the old value.

Most used:

| Command | Meaning |
|---|---|
| `obj:spawn("NAME", a, b)` | starts another script on the object with arguments; `spawn_child`: it ends with this one |
| `obj:stop_script("name")`, `s:set_script_name("name")` | a script is stopped, paused and signalled by the name it gave itself |
| `obj:on_event("NAME", event)` | starts the script when the event comes, once; with a third argument 1 every time |
| `obj:raise_event(event)` | sends an event |
| `game.send_message(...)`, `s:receive_message()` | numbers for another object, kept until it takes them |
| `obj:create_shared_value`, `get_shared_value`, `set_shared_value` | named numbers of the level that stay when objects go and are saved |
| `s:load_module_item("MATT", "DESERT1", 1)` | loads scripts of another part of the game |

`blasto-scripts --stubs` prints the commands that have no C++ function yet. Such a command logs `TODO(port)` once and gives 0 or nothing.

## The script `s`

| | |
|---|---|
| `s[-1]`, `s[-2]` ... | the script's own values, the last one first. The arguments of `spawn` or of an event are there at the start, in order: the last argument is `s[-1]` |
| `s:reserve(n)` | makes sure there are n values, arguments included; new ones are 0. The first thing a script with arguments does |
| `s:push(a, b)`, `s:pop(n)` | adds, drops values |
| `s:finish()` | the script ends, also out of a subroutine |
| `s:become("NAME")` | goes on as another script: `return s:become("NAME")` |
| `s:call(code, n)`, `s:ret(value)`, `s:jump(code)`, `s.result` | see [Parts](#parts) |
| `s:with(obj)`, `s:end_with()`, `s.subject` | translated code: commands go to another object for a while, also over a wait. By hand just write `obj:command()` |
| `s:push_ref`, `s:hold`, `s:take` | translated code: arguments that a subroutine changes, and calculations that a wait interrupts |
| `s.pc` | the place in the code. A script that reads or sets it looks after its waits itself: nothing is rewritten, a wait returns `true` while it lasts (`if s:wait(1) then return end`), and the function begins anew after it |

Numbers have 32 bits in the original and 64 in Lua. `i32(x)` cuts to 32 bits, `idiv(a, b)` and `imod(a, b)` divide towards zero (0 when b is 0), `sar(a, n)` and `shl(a, n)` shift, `b2i(x)` turns true into 1.

## The game's scripts

They were translated from the disc's code by `blasto-scripts`; names for the variables and parts and the comments were added afterwards. The code itself stayed as it was translated, so that it can be compared with the original (`tests/script/`).

```lua
-- Script PLAYDIE (OBJ) of the item COMMON in PATHS.
script("PLAYDIE", "OBJ", function(self, s)
    s:call(at("setupAI"))
    self:set_anim(self.param_c)
    self:wait_anim_finished()
    self:set_respawn_delay(-1)
    self:remove_self()
    return s:jump(at("PEAR"))
end)
```

The names of the parts say what they do; `on_hit` runs on the event `hit`. The original has no names for its values and fields: what `s[-1]` or `script_int_a` hold in a script, and what something is in the game, was read from the code, so a comment can be wrong. "Purpose unknown" means what it says.

`module.lua` lists the scripts of a module with their place in the original's code and the addresses where each one begins and goes on after its waits. Saved games hold these addresses. A script may be changed in place; when it has more or fewer waits than addresses are listed, it gets numbers of its own, and a game saved while the old one was waiting stops that script on loading (the log says so).

A mod does not change these files. It has two ways to put its own in their place:

- A script with the same name under `scripts/mods/`. It is what every start by name gets; of several with one name the last one read counts. Scripts that go into the old one by `at("COP", "walk")` still get the old one.
- A file at the same path as the game's, `scripts/<module>/<item>/<name>.lua` in the mod. It takes the place of the file altogether, so keep the parts that others use with `at`.

## Writing commands in C++

A part of the game binds its commands when it is registered (`src/game/systems.cpp`):

```cpp
void register_doors(World& world) {
    CommandTable& commands = world.scripts().commands();
    // For actors: skipped when the subject is something else or gone.
    commands.bind("set_anim", [](Call& call, Actor& actor) {
        actor.anim = static_cast<s16>(call.arg(0));
    });
    // For any object, or none.  // [8005F600]
    commands.bind("get_part_center", [](Call& call) {
        const TaggedObject* part = call.world.tagged_object(call.subject);
        if (part == nullptr) return;                // Always results are 0 then
        call.result(-1);
        const Vec3i center = part_center(*part, call.arg(0));
        call.out(1, center.x);                      // by the number of the argument in commands.def
        call.out(2, center.y);
        call.out(3, center.z);
    });
    commands.bind("wait_signal", [](Call& call) {
        if (!signalled(call.script)) call.wait();   // run again in the next frame
    });
}
```

| | |
|---|---|
| `call.arg(i, fallback)`, `call.count()` | an argument as a number; how many were given: trailing ones can be missing, and some originals behave differently then |
| `call.ref(i)`, `call.name(i)`, `call.text(i)`, `call.vec(i)` | the same as an object, a name of 8 characters, a text, a vector |
| `call.result(v)` | the result. `commands.def` says `Always`, or `MayKeep` when the original sometimes leaves the script's last result alone: then just do not call it |
| `call.out(i, v)` | a result argument (`out`, `inout`, `vec_out`). Without it the variable of the script stays as it is |
| `call.wait()` | only for commands with the flow `Wait` |
| `call.player()`, `call.player_slot()` | the player this script is about. Never take slot 0 |
| `call.script`, `call.subject`, `call.world` | the running script, the object in front of the colon, the world |

A command may do anything to the world, also remove its own object. References to entities stay good until the entity is freed, `call.script` until the script is.

The other direction, from C++ to the scripts, is `world.scripts()`:

```cpp
scripts.start(actor.self, "DOOR", "OBJ", {1, 2});              // 0 when there is no such script
scripts.raise_event(actor.self, script_event::hit, other.id);  // argument 0 passes none, like the original
scripts.send_message(receiver, sender, type, args);
scripts.missing_scripts();                                     // names the game asked for and did not find
```

A script started before or during the scripts' phase of a tick runs in the same tick; order is the order of starting. Scripts, events and messages of an object end when it is freed (`World` does this).

Fields: add a line to `fields.def` and the member to the structure; the script name, the saved state and the hash follow from it. Never give two fields the same place of the original: scripts would read the one nobody writes (a test looks for it).

## Tools and tests

```sh
blasto-scripts translate <directory with *.GP> <out>    # writes <out>/scripts/... (gamedata/scripts began so)
blasto-scripts check <out>                              # compiles every script, prints errors
blasto-scripts --stubs                                  # commands without a function
```

The translated Lua is proved against the original's rules by `tests/script/`: a small interpreter written from the decompiled code (`reference.cpp`) works on bytes in the original's layout, and every script, started at every place the game can start it, must give the same calls with the same arguments, the same fields and the same stacks frame by frame, with made-up answers for the commands. `test_script` also does this with random programs, so it works without the disc.

| Variable | Meaning |
|---|---|
| `BL_SCRIPT_SEEDS=200` | more made-up situations for each script of the disc |
| `BL_SCRIPT_MODULES=dir` | where the disc's `*.GP` are: `raw/MODULES` of an import with `--raw`; without it that of `BLASTO_DATA` |
| `BL_SCRIPT=MATT/COMMON` | only items whose name contains this |
| `BL_SCRIPT_PROGRAMS=500`, `BL_SCRIPT_FIRST=1501`, `BL_SCRIPT_KEEP=dir` | more random programs; from this number on; writes them to look at one that differs |

Rules of the port that differ from the original on purpose: a division by zero gives 0 (the original stops), objects that are gone read as 0 (the original read memory), and `game.player` can be another player. One script of the disc, `CNVSND` in `BUZZ/COMMON`, runs on into the script behind it, which is meant for groups; fields at that point are found by their place in the original's structure where the name does not exist.

## Changing the lists

After a change of `commands.def`, `fields.def` or `events.def` add or correct the entry in `tools/scripts/lua_api.json` and run `python3 tools/scripts/gen_lua_api.py`: it writes [LUA-API.md](LUA-API.md) anew. The test `blasto_lua_api` fails when the two do not agree.
