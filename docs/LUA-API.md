# Lua reference

<!-- Written by tools/scripts/gen_lua_api.py from the lists of the program and tools/scripts/lua_api.json. Do not edit: change the JSON file and run the script. -->

All that a script of Blasto PC can use: the names Lua gives it, the running script `s`, 338 commands, the events, and the fields of every object. It is a book to look things up in. How to write the first script is in [SCRIPTING.md](SCRIPTING.md), and how to put it into a mod in [MODDING.md](MODDING.md).

## Contents

- [How to read this](#how-to-read-this)
- [Globals](#globals) and [kinds of scripts](#kinds)
- [The running script `s`](#script)
- [Commands](#commands)
  - [Starting, stopping and waiting for scripts](#t-scripts)
  - [Events and triggers](#t-events)
  - [Messages](#t-messages)
  - [Loading scripts and models](#t-modules)
  - [Making, finding and removing actors](#t-spawning)
  - [Movement and collision](#t-movement)
  - [Waypoints](#t-waypoints)
  - [Distances, angles and numbers](#t-math)
  - [Senses: seeing, turning, looking](#t-senses)
  - [Animation](#t-animation)
  - [How an actor looks](#t-look)
  - [Characters: what a kind of enemy can do](#t-characters)
  - [Damage](#t-health)
  - [Weapons, shots and power-ups](#t-weapons)
  - [Parts of a level: switches, lifts, force fields](#t-surfaces)
  - [Levels and their flags](#t-levels)
  - [Shared values and arrays](#t-values)
  - [Billboards: explosions, glows and other flat pictures](#t-billboards)
  - [Emitters: sparks, smoke, debris](#t-emitters)
  - [Drawing for one frame](#t-drawing)
  - [Text and display](#t-hud)
  - [Camera](#t-camera)
  - [The player](#t-player)
  - [Progress of the game: babes, saving, the end of a level](#t-progress)
  - [Sound](#t-sound)
  - [Music](#t-music)
  - [Speech and cut scenes](#t-speech)
  - [Commands that do nothing](#t-nothing)
- [Events](#events)
- [Fields](#fields)
  - [Every object](#f-every)
  - [Actor](#f-actor)
  - [Part of a level or model (TAGGED)](#f-taggedobject)
  - [Level](#f-level)
  - [Group (COMMON)](#f-group)
  - [Model](#f-model)
  - [The game](#f-game)
  - [The player, as fields of the game](#f-player)
- [Buttons](#buttons)
- [All commands by name](#all-commands-by-name)

## How to read this

A command is written as it is called, with its results in front: `found, x, y, z = actor:get_mark_of_model(mark)`. Arguments in `[brackets]` can be left out. `args...` stands for any number of them.

The word before the colon or the dot says what the command works on:

| Written | Works on |
|---|---|
| `actor:` | an actor: `self`, `game.player`, `self.object_a` ... |
| `surface:` | a part of a level or model, `self` in a script of the kind `TAGGED` |
| `level:` | a level, `self` in a script of the kind `LEVEL` |
| `object:` | any object |
| `game.` | nothing in front, or the player the script is about. **With a dot**, not a colon |
| `s:` | the running script |

**Units.** All numbers are whole. Places and lengths are in units of the game: 256 are about a metre, Blasto is some 740 high, and **y grows downwards**. Angles have 4096 steps for a full turn, and 4096 is 1.0 for sizes and factors. Times are frames, 30 to the second. Yes and no are 1 and 0.

**Objects** are numbers too. They can be kept, compared and passed on; 0 is no object. Reading a field of an object that is gone gives 0, and a command on it does nothing.

**nil.** A result the command does not have is nil. Assigning nil to a field or to `s[-1]` keeps the old value there; a local variable becomes nil.

**Waits.** *waits* behind a command says that it lets time pass. It has to be a statement of its own: [The running script](#script).

**Honesty.** The game is known from its machine code, not from its makers. *Not certain* marks what is a guess, *no effect* what does nothing in this port.

## Globals

Lua 5.4 with these names. They are the same for all scripts, and all scripts and mods share one Lua.

### Of the game

| Name | What it does |
|---|---|
| `script(name, kind, function(self, s) ... end)` | Declares a script. The name has up to 8 characters, and case matters. The [kind](#kinds) says what it runs on. Of several scripts with one name and kind the last one read counts, so a mod can replace one of the game. |
| `function part.name(self, s) ... end` | A further piece of code of the script above it in the file. It is started by an event, by [`spawn`](#spawn) or by `s:call`. Inside of the script it is called `part.name`. |
| `at(name[, part])` | The code of another script of the same module or its `COMMON`, or of a part of it: `self:on_event(at("COP", "on_hit"), event.hit)`. The scripts of all mods are one module together. For all others use the name in quotes. |
| `event.name` | The number of an [event](#events): `event.hit`. |
| `game` | The game: its [fields](#f-game) and all commands that need no object. |

### Numbers

Lua counts with 64 bits, the game with 32. In your own scripts `//` and `%` are enough. These are for sums that shall come out as in the original, and for texts of four letters.

| Name | What it does |
|---|---|
| `i32(x)` | Cuts a number to 32 bits. A text becomes the number its first four letters stand for: `i32("COPS")`. A boolean becomes 0 or 1. |
| `idiv(a, b)` | Divides and drops the rest: `idiv(-7, 2)` is -3, where `-7 // 2` is -4. 0 when b is 0. |
| `imod(a, b)` | The rest that belongs to it, with the sign of a. 0 when b is 0. |
| `shl(a, n)` | Shifts the bits to the left, in 32 bits. |
| `sar(a, n)` | Shifts the bits to the right and keeps the sign. Lua's `>>` does not. |
| `sign(x)` | -1, 0 or 1. |
| `b2i(x)` | 1 for true, 0 for false and nil. Mind that the number 0 counts as true in Lua. |

### Of Lua

| Name | What it does |
|---|---|
| `math, string, table, utf8` | The usual ones. Missing are `math.random` and `math.randomseed` (use [`random`](#random)) and `string.dump`. |
| `print(...)` | Writes into the log of the program. |
| `assert, error, pcall, xpcall, ipairs, next, pairs, select, tonumber, tostring, type, getmetatable, setmetatable, rawequal, rawget, rawlen, rawset` | As in Lua. The order of `pairs` differs from machine to machine, so it must not decide anything in the game: use `ipairs` or sort. |

Not there: `coroutine`, `os`, `io`, `debug`, `require`, `load`, `loadfile`, `dofile`, `collectgarbage`. The same input has to give the same game on every machine, for saved games, replays and more than one player.

**Keep nothing in a global variable.** It is not saved and is shared with all others. Constants at the head of a file are fine (`local SPEED = 24`). What an object has to remember belongs into its fields, what a level has to remember into [shared values](#t-values).

A script that makes a mistake is stopped, the log names the file and the line, and the game goes on. So is one that works for more than 5 million steps of Lua without a wait.

<a id="kinds"></a>

### Kinds of scripts

| Kind | Runs on | `self` |
|---|---|---|
| `OBJ` | an actor | [Actor](#f-actor) |
| `TAGGED` | a part of a level or model with a name | [Part](#f-taggedobject) |
| `LEVEL` | a level. The one with the level's name starts with it | [Level](#f-level) |
| `COMMON` | a group of actors | [Group](#f-group) |
| `GLOBAL` | the game | [Game](#f-game) |

<a id="script"></a>

## The running script `s`

`s` is the script itself, the second argument of its function. It has values of its own and says when the script waits.

**Waiting.** `s:wait(n)` and all commands marked *waits* stand as a statement of their own, alone or as `a, b = self:command(...)`. They may be inside of `if`, `while` and `repeat`, but not inside of `for`, of a function in the script, or in the middle of a sum. The script goes on behind it.

**Local variables are lost over a wait.** A saved game must know all a script knows, and it does not know them. What is still needed afterwards goes into the script's values or into a [free field](#free-for-scripts) of the object.

```lua
script("MYLAMP", "OBJ", function(self, s)
    self:on_event(part.on_hit, event.hit)        -- code of a part, event by name
    self:spawn(part.blink, 10)                   -- runs beside this one
    while true do
        self.rot_y = self.rot_y + 32
        s:wait(1)                                -- goes on here in the next frame
    end
end)

function part.on_hit(self, s)                    -- s[-1] is the event's argument: who hit it
    self:play_sound("am01", 18)
end

function part.blink(self, s)                     -- s[-1] is the 10 from above
    while s[-1] > 0 do
        self.hidden = 1 - self.hidden
        s[-1] = s[-1] - 1
        s:wait(30)
    end
    self.hidden = 0
end
```

### Its values

| Name | What it does |
|---|---|
| `s[-1], s[-2] ...` | The script's values, the last one first. At the start they are the arguments of [`spawn`](#spawn), [`raise_event`](#raise_event) or `s:call`: with `spawn(part.x, a, b)` it is a in `s[-2]` and b in `s[-1]`. What does not exist reads as 0. |
| `s:reserve(n)` | Sees to it that there are n values, the arguments among them. New ones are 0 and **come behind**: a single argument is in `s[-3]` after `s:reserve(3)`. Do it first. |
| `s:push(a, ...)` | Adds values at the end. |
| `s:pop(n)` | Drops the last n values. |

### Its end

| Name | What it does |
|---|---|
| `return` | Ends the script; so does the `end` of its function. In code that was called with `s:call` it goes back to the caller. |
| `return s:finish()` | Ends the script, also from inside of a call. |
| `return s:become(name)` | Goes on as another script of the same object, by name. It keeps its values. |
| `return s:jump(code)` | Goes on at `part.x` or `at(...)`, and does not come back. |

### Calling a part

`part.x` can be called like a function that may wait. Its arguments are pushed first, and the call says how many they are, so that they are dropped afterwards.

```lua
s:push(200, 40)
s:call(part.fly_up, 2)                -- 2 arguments
if s.result == 1 then self:remove_self() end

function part.fly_up(self, s)          -- s[-2]: how high, s[-1]: how fast
    while s[-2] > 0 do
        s[-2] = s[-2] - s[-1]
        self.pos_y = self.pos_y - s[-1]
        s:wait(1)
    end
    return s:ret(1)
end
```

| Name | What it does |
|---|---|
| `s:call(code[, n])` | Runs `part.x` or `at(...)` and goes on behind it when that returns. Drops the last n values then. *Waits*, so it is a statement of its own. |
| `return s:ret(value)` | Back to the caller with a result. Without a caller it ends the script. |
| `s.result` | What the last called code returned. |

### Who it is about

| Name | What it does |
|---|---|
| `s.owner` | The object the script belongs to, the same as `self`. Read only. |
| `s.subject` | The object of `s:with`, else `self`. Read only. |

### Seen in translated scripts

The scripts of the disc were made by a machine for a machine. In a script of your own these are not needed.

| Name | What it does |
|---|---|
| `s:with(object)` | `s.subject` is this object from now on, also over a wait. Gives the object. |
| `s:end_with()` | Undoes `s:with`. |
| `s:push_ref(object, field) or s:push_ref(index)` | Pushes a field or a value of the script as an argument that the called code can write to. |
| `s:hold(value)` | Puts a half finished sum aside, over a wait. |
| `s:take()` | Takes it back. |
| `s.pc` | The number of the place where the script goes on. A function that uses it does all its waiting by hand, in the old form (`s.pc = 1; if s:wait(1) then return end`), which still works. |

All other methods of `s` are commands, and are listed with their topics: [`wait`](#wait), [`wait_signal`](#wait_signal), [`wait_message`](#wait_message), [`receive_message`](#receive_message), [`load_module_item`](#load_module_item) and more.

## Commands

<a id="t-scripts"></a>

### Starting, stopping and waiting for scripts

An object can run any number of scripts at once. A script is started by its name in quotes, or by `part.x`, `at("NAME")` for code of the same file or module.

A script is stopped, paused and signalled by the name it gave itself with [`set_script_name`](#set_script_name), not by the name in `script(...)`. The first script of a spawned or placed actor has the name of its model from the start.

```lua
script("MYDOOR", "OBJ", function(self, s)
    s:set_script_name("main")
    self:spawn_child(part.hum)            -- ends together with this script
    s:wait_signal()                       -- until someone calls door:signal_script("main")
    self.vel_y = -40
    s:wait(30)
    self.vel_y = 0
end)

function part.hum(self, s)
    while true do
        self:play_sound("amfx", 12)
        s:wait(20)
    end
end
```

| Command | What it does |
|---|---|
| <a id="wait"></a>`s:wait(frames)` *waits* | Lets this many frames pass (30 a second). The script goes on behind it. 0 does not wait. |
| <a id="spawn"></a>`object:spawn(script, args...)` | Starts another script on the object: a name, or `part.x` / `at(...)`. It runs beside this one. The further arguments are the first values of the new script, the last one in `s[-1]`. They must be numbers or objects: write `i32("am01")` for four letters. |
| <a id="spawn_child"></a>`object:spawn_child(script, args...)` | The same as [`spawn`](#spawn), but the new script ends when this one ends. |
| <a id="spawn_sibling"></a>`object:spawn_sibling(script, args...)` | The same as [`spawn`](#spawn), but the new script ends with the parent of this one. |
| <a id="set_script_name"></a>`s:set_script_name(name)` | Gives the running script a name for [`stop_script`](#stop_script), [`pause_script`](#pause_script) and [`signal_script`](#signal_script). |
| <a id="stop_script"></a>`object:stop_script(name)` | Ends the object's script of this name, with its children. |
| <a id="stop_other_scripts"></a>`s:stop_other_scripts()` | Ends all other scripts of the object this one belongs to. |
| <a id="stop_parent"></a>`s:stop_parent()` | Ends the script that started this one with [`spawn_child`](#spawn_child). This one ends with it. |
| <a id="pause_script"></a>`object:pause_script(name)` | Pauses the object's script of this name; its children go on. Pauses are counted: two need two [`resume_script`](#resume_script). |
| <a id="resume_script"></a>`object:resume_script(name)` | Takes back one [`pause_script`](#pause_script). |
| <a id="pause_scripts"></a>`object:pause_scripts([disable])` | Pauses all other scripts of the object, and its triggers as [`pause_triggers`](#pause_triggers) does. Pauses are counted. The argument makes no difference in the port. |
| <a id="resume_scripts"></a>`object:resume_scripts()` | Takes back one [`pause_scripts`](#pause_scripts). |
| <a id="signal_script"></a>`found = object:signal_script(name)` | Wakes the object's script of this name out of [`wait_signal`](#wait_signal). Gives 1 when there is such a script, so it is also the way to ask whether one runs. |
| <a id="signal_parent_script"></a>`s:signal_parent_script()` | Signals the script that started this one with [`spawn_child`](#spawn_child). |
| <a id="wait_signal"></a>`s:wait_signal()` *waits* | Waits until another script signals this one, and takes the signal. Returns at once when the signal came before. |
| <a id="take_signal"></a>`signalled = s:take_signal()` | Takes a signal without waiting: -1 when there was one, else 0. |
| <a id="get_self"></a>`object = object:get_self()` | The object itself. Of use only in translated code; write `self`. |
| <a id="get_game"></a>`game = game.get_game()` | The game, the same as the global `game`. |

<a id="t-events"></a>

### Events and triggers

A trigger starts a script when an event reaches the object. The names of all events are in the chapter [Events](#events). Arguments of the event are the first values of the script that is started: with one argument it is `s[-1]`.

```lua
script("MYBARREL", "OBJ", function(self, s)
    self:on_event(part.shot, event.hit, 1)     -- 1: every time, not only once
    self:on_event(part.gone, event.killed)
end)

function part.shot(self, s)                    -- s[-1]: who hit it
    if s[-1] == game.player then self:play_sound("bl01", 5) end
end

function part.gone(self, s)
    self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0)
    self:remove_self_with_respawn(-1)
end
```

| Command | What it does |
|---|---|
| <a id="on_event"></a>`object:on_event(script, event[, keep])` | When the event reaches the object, starts the script on it (a name, `part.x` or `at(...)`). It does so once; with `keep` = 1 every time. The trigger stays when this script ends. |
| <a id="on_event_while_running"></a>`object:on_event_while_running(script, event[, keep])` | The same as [`on_event`](#on_event), but the trigger goes away when this script ends. |
| <a id="remove_trigger"></a>`object:remove_trigger(event[, script])` | Removes the object's triggers for the event. With `script` only those that start this code; give it as `part.x` or `at(...)`, a name in quotes finds none. |
| <a id="remove_all_triggers"></a>`object:remove_all_triggers()` | Removes all triggers of the object except those of [`event.removed`](#event-removed). |
| <a id="pause_triggers"></a>`object:pause_triggers([disable])` | Switches the object's triggers off, except those of [`event.removed`](#event-removed). An event that comes meanwhile starts nothing, now or later; a message stays and can still be taken. Pauses are counted. The argument makes no difference in the port. |
| <a id="resume_triggers"></a>`object:resume_triggers()` | Takes back one [`pause_triggers`](#pause_triggers). |
| <a id="raise_event"></a>`object:raise_event(event, args...)` | Sends an event to the object, with further numbers for the scripts it starts. Events above 0xFFFF reach every object that waits for them. |

<a id="t-messages"></a>

### Messages

A message is a kind and some numbers. Unlike an event it is kept until the receiver takes it, so none is lost. Messages come in the order they were sent.

Parts of a level ([kind TAGGED](#kinds)) get messages by themselves when something happens to them: see [Parts of a level](#t-surfaces).

```lua
-- One object:
game.send_message(self.object_a, 4, 1)

-- The other one:
while true do
    s:wait_message()
    local got, kind, value = s:receive_message()
    if kind == 4 then self.hidden = value end
end
```

| Command | What it does |
|---|---|
| <a id="send_message"></a>`game.send_message(receiver, kind, args...)` | Sends a message with up to 8 numbers to an object, and raises [`event.message_received`](#event-message_received) on it. |
| <a id="broadcast_message"></a>`game.broadcast_message(group, kind, args...)` | Sends a message to every actor whose [`message_kind`](#actor-message_kind) is `group`. That is a number made of four letters: write `i32("COPS")`. |
| <a id="wait_message"></a>`s:wait_message()` *waits* | Waits until there is a message for the object this script belongs to. It is not taken yet. |
| <a id="receive_message"></a>`got, kind, ... = s:receive_message()` | Takes the oldest message. `got` is -1, or 0 when there is none; the other results are nil then. At most 8 numbers follow the kind. |

<a id="t-modules"></a>

### Loading scripts and models

The scripts of the disc are in modules, each with items: `MATT` / `DESERT1` is `gamedata/scripts/matt/desert1/`. An item can be used after it is loaded, and a level's own script loads what the level needs. `COMMON` of a module is there with every other item of it. Scripts of a mod are always there.

A model has to be loaded before an actor can have it. [`spawn_actor`](#spawn_actor) loads it by itself; to avoid a late appearance ask for it with [`request_model`](#request_model) first.

```lua
script("MYLEVEL", "LEVEL", function(self, s)
    s:load_module_item("BUZZ", "SPORT2", 1)      -- the policeman's scripts
    self:request_model("COP")
end)
```

| Command | What it does |
|---|---|
| <a id="load_module_item"></a>`s:load_module_item(module, item[, unload_when_unused])` *waits* | Loads the scripts of an item and waits for it. An empty module name means the module of this script. With `unload_when_unused` = 1 the item goes away when none of its scripts runs any more. |
| <a id="unload_module_item"></a>`s:unload_module_item(module, item)` | Lets go of an item that was loaded. An empty module name means the module of this script. |
| <a id="unload_module"></a>`game.unload_module(module)` | Lets go of a whole module. |
| <a id="is_script_loaded"></a>`loaded = s:is_script_loaded(name)` | Not 0 when a script of this name can be started now. |
| <a id="request_model"></a>`object:request_model(name[, unused, number])` | Loads a model and raises [`event.model_loaded`](#event-model_loaded) on the object when it is there. `number` is written behind the name. The second argument does nothing in the port: give 0. |
| <a id="unload_unused_models"></a>`game.unload_unused_models()` | *No effect.* Freed memory on the console. |
| <a id="is_disc_busy"></a>`busy = game.is_disc_busy()` | Was 1 while the console read from the disc. In the port always 0. |
| <a id="set_next_load_priority"></a>`game.set_next_load_priority(priority)` | *No effect.* Ordered the reading from the disc. |

<a id="t-spawning"></a>

### Making, finding and removing actors

A new actor stands where the object stands that made it, and looks the same way. It collides with nothing until its script says so ([`collision_kind`](#actor-collision_kind), [`collision_mask`](#actor-collision_mask)).

A level holds at most 4096 actors.

```lua
local egg = self:spawn_actor("EGG", "MYEGG")
egg.pos_y = egg.pos_y - 200                 -- y grows downwards
egg.vel_y = -60
egg.object_a = self
```

| Command | What it does |
|---|---|
| <a id="spawn_actor"></a>`actor = object:spawn_actor(model, script[, number])` | Makes an actor with this model and starts the script (kind `OBJ`) on it. An empty script name starts none. `number` is written behind the model's name. The maker is in [`creator`](#actor-creator). |
| <a id="spawn_attached_actor"></a>`actor = actor:spawn_attached_actor(model, script[, unused])` | Makes an actor that hangs on this one: it moves, turns and goes away with it, and its position is relative to it. The third argument does nothing. |
| <a id="detach_from_parent"></a>`actor:detach_from_parent()` | An attached actor becomes a free one, at the place where it is seen. |
| <a id="attach_to_bone"></a>`actor:attach_to_bone(holder, bone, slot)` | Puts this actor into the hand or on the back of `holder`: it follows the holder's bone. `bone` is the number of the bone + 1. `slot` 0 is the place for a gun, 1 that for a jetpack; each holds one actor. |
| <a id="remove_self"></a>`actor:remove_self()` | Removes the actor at the end of the frame. An actor that was placed in the level may appear again; [`remove_self_with_respawn`](#remove_self_with_respawn) says when. |
| <a id="remove_self_with_respawn"></a>`actor:remove_self_with_respawn(frames)` | Removes the actor for good or for a time: it comes back after `frames`, or never with -1. Sets the level flag [`removed_flag`](#actor-removed_flag). |
| <a id="set_respawn_delay"></a>`actor:set_respawn_delay(frames)` | Says when a placed actor may come back after it is gone: after `frames`, never with a negative number. Does not remove it. |
| <a id="remove_actors_without_flag"></a>`game.remove_actors_without_flag()` | Removes every actor whose [`required_flag`](#actor-required_flag) is not set in its level. |
| <a id="find_actor_by_model"></a>`actor = game.find_actor_by_model(name)` | An actor with this model, 0 when there is none. Of several the newest one. |
| <a id="find_actor_by_model_prefix"></a>`actor = game.find_actor_by_model_prefix(name, length)` | The same, but only the first `length` letters have to fit. |
| <a id="is_model_named"></a>`yes = actor:is_model_named(name[, length])` | 1 when the actor's model has this name. With `length` only so many letters are compared. |
| <a id="get_model_number"></a>`number = actor:get_model_number()` | The number in the model's name: 12 for `PLAT12`, 0 when it has none, 2 without a model. |
| <a id="join_group"></a>`group = actor:join_group(name, number, script)` | Puts the actor into the group with this name and number. The first one makes the group and starts `script` (kind `COMMON`) on it; an empty name starts none. An actor that has a group keeps it. |

<a id="t-movement"></a>

### Movement and collision

An actor does not move by itself. Its script sets the velocity ([`vel`](#actor-vel), units per frame) and calls [`move_and_collide`](#move_and_collide) in every frame, or lets the senses do it: actors with sense flags are moved by the game ([Senses](#t-senses)). A script may also just change `pos_x`, `pos_y`, `pos_z`; then nothing stops the actor.

The box of an actor is [`width`](#actor-width) and [`depth`](#actor-depth) to each side and [`height`](#actor-height) up.

```lua
script("MYBALL", "OBJ", function(self, s)
    self:set_body_size(80, 160, 80)
    self:set_gravity(6)
    self:set_drag(4000, 4096, 4000)            -- 4096 keeps all of the speed
    self.vel_x = 40
    while true do
        self:move_and_collide(1 | 2 | 4)
        if self.contact_flags & 0x400 ~= 0 then self.vel_y = -50 end   -- on a floor: jump
        s:wait(1)
    end
end)
```

| Command | What it does |
|---|---|
| <a id="move_and_collide"></a>`actor:move_and_collide(mask)` | Moves the actor for one frame: velocity, gravity, drag, walls, floors and other actors. `mask` holds the bits of the table. What it touched is in [`contact_flags`](#actor-contact_flags), [`ground_actor`](#actor-ground_actor) and their neighbours, and the events [`event.touched_ground`](#event-touched_ground) and [`event.touched_wall`](#event-touched_wall) are raised. |
| <a id="set_body_size"></a>`ok = actor:set_body_size(width, height, depth)` | Size of the collision box: half the width, the height, half the depth. |
| <a id="set_gravity"></a>`gravity = actor:set_gravity(gravity)` | What is added to [`vel`](#actor-vel) y in every frame. Falling ends at 200 units per frame. |
| <a id="set_drag"></a>`ok = actor:set_drag(x, y, z)` | How much of the speed is kept in a frame, for each axis: 4096 is all of it, 2048 half. With 0 for both x and z there is neither drag nor gravity. |
| <a id="add_velocity_along"></a>`ok = actor:add_velocity_along(pitch, yaw_offset, speed)` | Adds speed in a direction. `yaw_offset` is counted from where the actor looks, `pitch` is up and down. |
| <a id="push_toward_point"></a>`frames = actor:push_toward_point(x, y, z, speed)` | Adds the velocity that leads to the point with this speed, and gives the frames that takes. Keep away from it when the actor is there already. |
| <a id="move_to_position"></a>`frames = actor:move_to_position(x, y, z, speed)` | Sets the velocity so that the actor goes to the point, `speed` units per frame. Call it in every frame until it gives 0: the actor is there and stands still. |
| <a id="move_to_mark_of_model"></a>`frames = actor:move_to_mark_of_model(mark, speed)` | The same as [`move_to_position`](#move_to_position), to a mark that belongs to the actor's model in the level. 0 also when there is no such mark. |
| <a id="get_mark_of_model"></a>`found, x, y, z = actor:get_mark_of_model(mark)` | Position of a mark that belongs to the actor's model in the level, counted from 0. Marks are the points that lifts and doors move between. `found` is -1, or 0 when there is none. |
| <a id="get_mark_count_of_model"></a>`count = actor:get_mark_count_of_model()` | How many marks belong to the actor's model in the level. |
| <a id="face_velocity"></a>`actor:face_velocity()` | Turns the actor at once to where it is moving. |
| <a id="get_ground_height"></a>`y = game.get_ground_height(x, z)` | Height of the **water surface** at a place, in spite of its name. 0xFFFFFF where there is no water. For the floor below an actor use [`floor_y`](#actor-floor_y) or sense 8. |
| <a id="get_surface_type"></a>`kind = actor:get_surface_type(contact)` | What the actor touches, by the table. `contact`: 1 the ground, 2 a wall, 3 a ledge, 4 the floor below it. |
| <a id="get_actor_flags"></a>`flags = actor:get_actor_flags()` | The same as reading [`flags`](#actor-flags). |
| <a id="set_actor_flags"></a>`actor:set_actor_flags(flags)` | The same as writing [`flags`](#actor-flags). |
| <a id="mark_reference_point"></a>`actor:mark_reference_point()` | Keeps the actor's position in [`reference_point`](#game-reference_point) and raises [`event.reference_point_set`](#event-reference_point_set). |

**Bits of the collision mask**

| Bit | Meaning |
|---|---|
| 1 | walls stop it |
| 2 | floors carry it |
| 4 | other actors stop it |
| 8 | looks for ledges to hang on |
| 0x80 | polygons of moving platforms and doors count |
| 0x200 | looks around itself, not only ahead |
| 0x1000 | flying thing: one test along its way |

**Kinds of ground (get_surface_type)**

| Number | Ground | Number | Ground |
|---|---|---|---|
| -1 | none | 9 | metal |
| 0 | default | 10 | conveyor belt |
| 1 | tiles | 11 | waterfall |
| 2 | rock | 12 | sand |
| 4 | no place to come back to after a fall | 13 | grass |
| 5 | water, can be passed | 14 | no collision |
| 6 | crusher | 15 | hurts |
| 7 | lava |  |  |

<a id="t-waypoints"></a>

### Waypoints

A placed actor can have a way of up to 8 steps. Each step names a point of the level ([`waypoint_ids`](#actor-waypoint_ids)) and an action ([`waypoint_actions`](#actor-waypoint_actions)) that is just a number for the script. `index` is the step, 0 to 7. The editor shows the points.

```lua
-- Walks from step to step.
s:reserve(1)                                  -- s[-1]: the step
while true do
    self:turn_to_waypoint(s[-1])
    self:wait_near_waypoint(s[-1], 0, 300)
    s[-1] = (s[-1] + 1) % 8
end
```

| Command | What it does |
|---|---|
| <a id="get_waypoint_x"></a>`x = actor:get_waypoint_x(index)` | x of a step. |
| <a id="get_waypoint_y"></a>`y = actor:get_waypoint_y(index)` | y of a step. |
| <a id="get_waypoint_z"></a>`z = actor:get_waypoint_z(index)` | z of a step. |
| <a id="get_waypoint_value"></a>`yaw = actor:get_waypoint_value(index)` | The direction that is set at a step's point. |
| <a id="get_waypoint_id"></a>`id = actor:get_waypoint_id(index)` | The number of a step's point in the level. An index of 8 to 15 gives the actions instead. |
| <a id="get_waypoint_id_of"></a>`id = actor:get_waypoint_id_of(other, index)`<br>`id = actor:get_waypoint_id_of(index)` | The same for the way of another actor, or of this one. |
| <a id="set_waypoint_id"></a>`id = actor:set_waypoint_id(other, index, id)`<br>`id = actor:set_waypoint_id(index, id)` | Changes a step in the way of another actor, or of this one. |
| <a id="find_waypoint_with_action"></a>`index = actor:find_waypoint_with_action(from, action)` | The first step from `from` on that has this action, 8 when there is none. |
| <a id="find_next_waypoint_with_action"></a>`index = actor:find_next_waypoint_with_action(from, action)` | The first step from `from` on with this action, if one of them is nearer to the player than the first is to the actor. 8 when there is none. |
| <a id="distance_squared_to_waypoint"></a>`squared = actor:distance_squared_to_waypoint(index)` | Square of the distance to a step's point. |
| <a id="turn_to_waypoint"></a>`actor:turn_to_waypoint(index)` | The actor turns to a step's point ([Senses](#t-senses) do the turning). Turns only sideways, not up or down. |
| <a id="wait_near_waypoint"></a>`actor:wait_near_waypoint(index[, unused, radius])` *waits* | Waits until the actor is within `radius` of a step's point, seen from above. Without all three arguments the radius is 280. The second one does nothing. |

<a id="t-math"></a>

### Distances, angles and numbers

Angles have 4096 steps for a full turn: yaw 0 looks along +z, 1024 along +x. Distances are compared as squares, which is quick: nearer than 500 is `< 500 * 500`. A square of 0x3FFF0001 means "too far to tell".

```lua
if self:get_player_distance_squared() < 800 * 800 then
    self.rot_y = game.turn_angle_toward(self.rot_y, self:angle_to(game.player), 512)
end
```

| Command | What it does |
|---|---|
| <a id="random"></a>`number = game.random(count)` | A random number from 0 to `count` - 1. The only source of chance a script may use: all machines get the same. |
| <a id="sine"></a>`sine = game.sine(angle)` | Sine of an angle, 4096 is 1.0. For the cosine add 1024 to the angle. |
| <a id="angle_to"></a>`yaw = actor:angle_to(actor)`<br>`yaw = actor:angle_to(dx, dz)` | The yaw from this actor to another one; 0 without an actor. With two numbers they have to be **own position minus the other**: the result points against that vector. |
| <a id="angle_from_point"></a>`yaw = actor:angle_from_point(x, z)` | The yaw from this actor to a point, whatever the name says. |
| <a id="vector_to_angles"></a>`frames, pitch, yaw, pitch_step = actor:vector_to_angles(dx, dy, dz[, divisor])` | Pitch and yaw to a point, from **own position minus the point**. With `divisor` also how many frames a turn takes with that divisor, and how far the pitch has to change in each; without it those two results are nil. |
| <a id="turn_angle_toward"></a>`angle = game.turn_angle_toward(from, to, fraction)` | Turns an angle to another one the short way, by `fraction` / 4096 of what is left. At the end it gives exactly `to`. |
| <a id="approach"></a>`value = game.approach(from, to, divisor)` | Goes from one number to another by 1 / `divisor` of what is left. At the end it gives exactly `to`. |
| <a id="ring_difference"></a>`difference = game.ring_difference(from, to, range)` | The short way from one number to another on a ring of `range` steps, with its sign. 4096 for angles. |
| <a id="rotate_vector"></a>`ok, x, y, z = actor:rotate_vector(pitch, yaw, roll[, x, y, z, scale])` | Turns a vector by three angles and gives the new one. `scale` / 4096 makes it longer or shorter. With only the angles it turns [`work_vector`](#actor-work_vector) in place. |
| <a id="rotate_offset"></a>`actor:rotate_offset()` | Turns [`vector_b`](#actor-vector_b) the way the actor looks and puts it into [`vector_a`](#actor-vector_a). |
| <a id="local_to_world"></a>`x, y, z = actor:local_to_world(x, y, z[, add_position])` | Turns a vector the way the actor looks, with its scale. With `add_position` = 1 the result is a point in the world: `x, y, z = self:local_to_world(0, -300, 200, 1)` is a point before the actor's chest. |
| <a id="transform_bone_point"></a>`x, y, z = actor:transform_bone_point(bone, x, y, z)` | A point given relative to one of the actor's bones, as a point in the world. |
| <a id="interpolate_vector"></a>`x, y, z = game.interpolate_vector(from_x, from_y, from_z, to_x, to_y, to_z, step, steps)` | A point on the line between two others: `from` + (`to` - `from`) * `step` / `steps`. All of them as three numbers. |
| <a id="distance_squared_to_actor"></a>`squared = actor:distance_squared_to_actor(actor)` | Square of the distance to another actor. |
| <a id="distance_squared_to_point"></a>`squared = actor:distance_squared_to_point(x, y, z)` | Square of the distance to a point. |
| <a id="distance_squared_to_player"></a>`squared = game.distance_squared_to_player(x, y, z)` | Square of the distance from the player to a point. Very far points give nonsense: the number gets too large. |
| <a id="home_distance_squared_to_point"></a>`squared = actor:home_distance_squared_to_point(x, y, z)` | Square of the distance from the actor's [`home_pos`](#actor-home_pos) to a point. |
| <a id="get_player_distance_squared"></a>`squared = actor:get_player_distance_squared()` | Square of the distance to the nearest player, as of the last frame. The cheapest way to ask. |
| <a id="get_far_distance"></a>`distance = game.get_far_distance()` | Always 40000. |
| <a id="swap"></a>`old_a, a, b = game.swap(a, b)` | Exchanges two values. In Lua `a, b = b, a` does the same. |

<a id="t-senses"></a>

### Senses: seeing, turning, looking

Senses are small jobs the game does for an actor in every frame: look for the player, turn to a target, watch the edge of the floor, move the actor and its animation. Switch them on with [`set_sense_flags`](#set_sense_flags). A change of a result raises an event ([Senses in the events](#events)), and the present results are in [`sense_results`](#actor-sense_results): the same bits for yes, the bit times 256 for no.

What to turn to is set by the commands `turn_to_...`, what the head looks at by `look_at_...`. How far and how wide an actor sees belongs to its [character](#t-characters).

```lua
script("MYGUARD", "OBJ", function(self, s)
    self:apply_character_defaults()
    self:turn_to_player()
    self:set_sense_flags(0x1 | 0x10 | 0x10000)
    self:on_event(part.alarm, event.sees_player)
end)

function part.alarm(self, s)
    self:set_anim(3)
end
```

| Command | What it does |
|---|---|
| <a id="set_sense_flags"></a>`flags = actor:set_sense_flags(flags)` | Switches senses on (adds bits) and lets the game work for the actor in every frame. |
| <a id="clear_sense_flags"></a>`flags = actor:clear_sense_flags(flags)` | Switches senses off (removes bits). |
| <a id="replace_sense_flags"></a>`flags = actor:replace_sense_flags(flags)` | Sets exactly these senses. If the actor never had any, call [`enable_sense_update`](#enable_sense_update) too. |
| <a id="enable_sense_update"></a>`zero = actor:enable_sense_update()` | Lets the game do the senses of the actor. [`set_sense_flags`](#set_sense_flags) does it by itself. |
| <a id="turn_to_player"></a>`actor:turn_to_player()` | The target to turn to is the player. |
| <a id="turn_to_actor"></a>`actor:turn_to_actor(actor)` | The target to turn to is this actor. |
| <a id="turn_to_point"></a>`actor:turn_to_point(x, y, z)` | The target to turn to is a point. |
| <a id="turn_to_home"></a>`actor:turn_to_home()` | The target to turn to is the actor's [`home_pos`](#actor-home_pos). |
| <a id="turn_to_yaw"></a>`actor:turn_to_yaw(yaw)`<br>`actor:turn_to_yaw(pitch, yaw)` | Turns to a fixed direction. |
| <a id="set_turn_divisor"></a>`actor:set_turn_divisor(divisor)` | How slowly it turns: in each frame by 1 / `divisor` of what is left. 8 at first. |
| <a id="push_turn_target"></a>`actor:push_turn_target()` | Keeps the present target; [`pop_turn_target`](#pop_turn_target) takes it back. Use the two in pairs, within one part. |
| <a id="pop_turn_target"></a>`actor:pop_turn_target()` | Takes back the target kept by [`push_turn_target`](#push_turn_target). |
| <a id="look_at_player"></a>`actor:look_at_player()` | The look bone, usually the head, follows the player. |
| <a id="look_at_yaw"></a>`actor:look_at_yaw(yaw)` | The look bone turns to a fixed direction. |
| <a id="set_look_bone"></a>`actor:set_look_bone(bone)` | Which bone looks, -1 for none. |
| <a id="set_look_divisor"></a>`actor:set_look_divisor(divisor)` | How slowly the look bone turns, as [`set_turn_divisor`](#set_turn_divisor). |
| <a id="second_look_at_player"></a>`actor:second_look_at_player()` | The second look bone follows the player. |
| <a id="set_second_look_bone"></a>`actor:set_second_look_bone(bone)` | Which bone is the second one that looks, -1 for none. |

**Bits of the sense flags**

| Bit | Sense | Events |
|---|---|---|
| 1 | sees the player: within view range and angle, nothing between | [`event.sees_player`](#event-sees_player), [`event.lost_sight`](#event-lost_sight) |
| 2 | the player or a shot of his is near | [`event.player_near`](#event-player_near), [`event.player_not_near`](#event-player_not_near) |
| 4 | the player can be reached with the arm | [`event.player_in_reach`](#event-player_in_reach), [`event.player_out_of_reach`](#event-player_out_of_reach) |
| 8 | floor below; lava, belts and steep ground count as none | [`event.left_ground`](#event-left_ground), [`event.on_ground`](#event-on_ground) |
| 0x10 | turns sideways to the target | [`event.turned_to_target`](#event-turned_to_target), [`event.turning`](#event-turning) |
| 0x20 | turns the look bone to its target | [`event.looks_at_target`](#event-looks_at_target), [`event.look_moving`](#event-look_moving) |
| 0x40 | the same for the second look bone | [`event.second_looks_at_target`](#event-second_looks_at_target), [`event.second_look_moving`](#event-second_look_moving) |
| 0x80 | gets into and out of water | [`event.entered_water`](#event-entered_water), [`event.left_water`](#event-left_water) |
| 0x10000 | runs the animation, with the shots and sounds that belong to its frames |  |
| 0x20000 | stays when the player is far away |  |
| 0x40000 | is kept on its kind of ground: on land or in water |  |
| 0x100000 | hovers at the height in [`script_int_a`](#actor-script_int_a) |  |
| 0x400000 | turns up and down as well as sideways |  |
| 0x800000 | bit 2 also for other enemies |  |

<a id="t-animation"></a>

### Animation

The animations of a model are numbered by its [character](#t-characters). To see them move, the actor needs the sense 0x10000 ([Senses](#t-senses)). [`anim_status`](#actor-anim_status) tells how far one is: 0 blending in, 1 started, 2 playing, 3 finished.

In all of these commands `once` = 1 plays the animation one time and holds its last frame; without it the animation repeats.

```lua
self:set_anim(5, 1)
self:wait_anim_finished()
self:set_anim(0)
```

| Command | What it does |
|---|---|
| <a id="set_anim"></a>`anim = actor:set_anim(anim[, once])` | Goes over into an animation, unless it is the one that plays. |
| <a id="set_anim_now"></a>`anim = actor:set_anim_now(anim[, once])` | The same as [`set_anim`](#set_anim) without a transition. |
| <a id="restart_anim"></a>`anim = actor:restart_anim(anim[, once])` | Goes over into an animation and begins it anew, also when it plays already. |
| <a id="play_anim_frames"></a>`status = actor:play_anim_frames(first, last, speed, blend_speed)` | Plays the frames of the model from `first` to `last`, without a numbered animation. Call it in every frame. 256 is one frame of the animation per frame of the game. Gives the status, 3 at the end. |
| <a id="wait_anim_started"></a>`actor:wait_anim_started()` *waits* | Waits until the transition into the animation is over. |
| <a id="wait_anim_finished"></a>`actor:wait_anim_finished([speed, step_speed])` *waits* | Waits until the animation is finished. With two arguments the actor walks meanwhile: `speed` is its forward speed, `step_speed` that of the five frames after each step. |
| <a id="push_anim"></a>`actor:push_anim()` | Keeps the number of the present animation; [`pop_anim`](#pop_anim) goes back to it. Use the two in pairs, within one part. |
| <a id="pop_anim"></a>`anim = actor:pop_anim()` | Goes back to the animation kept by [`push_anim`](#push_anim). |
| <a id="get_last_anim_frame"></a>`frame = actor:get_last_anim_frame()` | Number of the last frame of the actor's model. |

<a id="t-look"></a>

### How an actor looks

Colours are three numbers from 0 to 255; 128 leaves the picture as it is, more makes it brighter. To hide an actor set [`hidden`](#actor-hidden), to resize it [`scale`](#actor-scale).

```lua
-- Falls to pieces and goes away.
s:reserve(1)
while self:shatter_model(1, s[-1], self.height) ~= 1 do
    s[-1] = s[-1] + 1
    s:wait(1)
end
self:remove_self()
```

| Command | What it does |
|---|---|
| <a id="set_tint"></a>`actor:set_tint(red, green, blue, semi_transparent)` | Multiplies the colours of the actor. `semi_transparent` = 1 lets the background shine through. |
| <a id="set_vertex_tint"></a>`actor:set_vertex_tint(mode, semi_transparent, red, green, blue, amount)` | Mixes one colour into the colours of the actor: `mode` 1 on, 0 or 2 off. `amount` is 0 to 256, from nothing to that colour only. |
| <a id="tint_model"></a>`actor:tint_model(red, green, blue[, blend])` | Gives the whole model one colour. `blend` 1 makes it translucent too, 2 only translucent. |
| <a id="set_light_color"></a>`actor:set_light_color(red, green, blue)` | Colour of the light that falls on the actor, 128 for each is neutral. |
| <a id="set_skin_model"></a>`actor:set_skin_model(model)` | The actor takes the shape of another model with the same bones, and keeps its own movements. An empty name ends it. |
| <a id="freeze_pose"></a>`actor:freeze_pose()` | The actor stays in its present pose as a stiff thing, ready for [`shatter_model`](#shatter_model). Other actors no longer collide with its polygons. |
| <a id="shatter_model"></a>`finished = actor:shatter_model(mode, step[, floor_or_x, z])` | One step of falling to pieces; call it in every frame with `step` growing from 0. `mode` 0 scatters, 1 lets the pieces fall to the height `floor`, which is counted from the actor's position, 2 blows them away along `x` and `z`, 3 scatters and fades. With mode 1 it gives 1 when all pieces lie; the others have no end of their own, so stop them after some frames. |
| <a id="restore_model"></a>`actor:restore_model()` | Undoes [`freeze_pose`](#freeze_pose), [`shatter_model`](#shatter_model) and [`tint_model`](#tint_model). |
| <a id="attach_shadow"></a>`shadow = actor:attach_shadow()` | Gives the actor a shadow on the ground. 0 when it has one already. |
| <a id="get_body_part_color"></a>`color = actor:get_body_part_color(part)` | Colour of a body part of the actor's character, for the drops when it is hit. 0 when there is no such part. |
| <a id="hold_texture"></a>`ok = actor:hold_texture(name)` | Kept a picture in the memory of the console. In the port all pictures are there: always 1. |

<a id="t-characters"></a>

### Characters: what a kind of enemy can do

A character is the description of a kind of figure: size, health, weapons, how far it sees, where its animations begin and end. It has the name of the model. The script `chardef` of the disc describes all of the game; a script of your own can add more, up to 81 altogether.

[`begin_character`](#begin_character) opens one, and all commands `set_character_...` and `add_character_...` after it describe that one. What stands in front of the colon does not matter for them. An existing character is changed for all actors that have it.

```lua
self:begin_character("MYBIRD")
self:set_character_size(120, 300, 120)
self:set_character_health(400)
self:set_character_view_range(5000)
self:set_character_view_angle(60)
self:set_character_weapon(0, 14, 0, -200, 150)    -- small fireballs, from the beak
self:add_character_animation(0, 1, 24)             -- animation 0 is frames 1 to 24
self:add_character_animation(1, 25, 40)
self:set_character_attack_frames(32)
```

| Command | What it does |
|---|---|
| <a id="begin_character"></a>`index = object:begin_character(name)` | Opens the character with this name, or makes a new one. Everything below works on it. |
| <a id="apply_character_defaults"></a>`actor:apply_character_defaults()` | Gives the actor what its character says: size, drag, gravity, health and damage. The first thing an enemy's script does. |
| <a id="add_character_animation"></a>`object:add_character_animation(anim_id, first_frame, last_frame)` | Animation number `anim_id` is these frames of the model, counted from 1. |
| <a id="add_character_anim_sound"></a>`object:add_character_anim_sound(frame[, sound])` | Plays a sound when an animation passes this frame. A sound of 0x100 is a step with the left foot, 0x200 with the right one. Frame -1 sets the sound of its shots. |
| <a id="set_character_size"></a>`object:set_character_size(width, height, depth)` | Collision box: half the width, the height, half the depth. |
| <a id="set_character_health"></a>`object:set_character_health(health)` | Health at the start. |
| <a id="set_character_touch_damage"></a>`object:set_character_touch_damage(damage)` | What the player loses when he touches it. |
| <a id="set_character_shot_damage"></a>`object:set_character_shot_damage(damage)` | What the player loses when its shot hits him. |
| <a id="set_character_shot_spread"></a>`object:set_character_shot_spread(spread)` | How badly it aims. 0 hits exactly, 100 is the usual. |
| <a id="set_character_weapon"></a>`object:set_character_weapon(slot, shot[, x, y, z])` | What it shoots: `slot` 0 is the first weapon, 1 the second. `shot` is the number of a [shot](#t-weapons), with a colour in the upper three bytes if wanted. The point is where the shot leaves, relative to the actor. |
| <a id="set_character_attack_frames"></a>`object:set_character_attack_frames(frame1[, frame2, frame3, frame4, frame5, frame6, frame7, frame8])` | In which frames of the animations it shoots, up to 8. Add 1000 to a frame for the second weapon. |
| <a id="set_character_view_range"></a>`object:set_character_view_range(distance)` | How far it sees. |
| <a id="set_character_view_angle"></a>`object:set_character_view_angle(degrees)` | How wide it sees, in degrees to each side. |
| <a id="set_character_touch_range"></a>`object:set_character_touch_range(distance)` | How far it reaches (sense 4). |
| <a id="set_character_active_range"></a>`object:set_character_active_range(distance)` | Farther away from the player than this it is taken out of the level, and comes back later. |
| <a id="set_character_gravity"></a>`object:set_character_gravity(gravity)` | Gravity, 12 at first. |
| <a id="set_character_drag"></a>`object:set_character_drag(x, y, z)` | Drag as in [`set_drag`](#set_drag), at first 512, 4096, 512. |
| <a id="set_character_anim_speed"></a>`object:set_character_anim_speed(speed)` | Speed of its animations: 256 is one frame per frame of the game. |
| <a id="set_character_blend_speed"></a>`object:set_character_blend_speed(speed)` | Speed of the transitions between animations, 85 at first. Larger is quicker. |
| <a id="exchange_character_anim_speed"></a>`old = actor:exchange_character_anim_speed(which, speed)` | Changes the animation speed (`which` 0) or the transition speed (1) of the character of this actor, and gives the old one. All actors of the kind change. |
| <a id="add_character_body_part"></a>`object:add_character_body_part(unused, height, parameter, bone, color)` | A place of the body where one shot kills, for example the head. `height` is where it is, `bone` which bone it belongs to, `color` that of the drops. The first argument is not used: parts are counted as they come. *Not certain:* What `parameter` does exactly is not known. |
| <a id="get_character_weapon"></a>`shot = actor:get_character_weapon(slot)` | What the actor's character shoots with weapon 0 or 1. |
| <a id="get_character_muzzle"></a>`x, y, z = actor:get_character_muzzle(slot)` | Where the shots of weapon 0 or 1 leave, relative to the actor. |

<a id="t-health"></a>

### Damage

[`health`](#actor-health) is a field any script can change. When something should notice it, use [`damage_self`](#damage_self): it raises the events. Blasto has 6000 at most, 8000 after the upgrade; most enemies have some hundred.

```lua
-- Burns the player who touches it.
self:on_event(part.burn, event.hit, 1)

function part.burn(self, s)
    if s[-1] == game.player then game.player:damage_self(300, self) end
end
```

| Command | What it does |
|---|---|
| <a id="damage_self"></a>`actor:damage_self(amount[, attacker])` | Takes health from the actor and raises [`event.hit`](#event-hit), or [`event.killed`](#event-killed) when none is left. The attacker is the argument of the event. |

<a id="t-weapons"></a>

### Weapons, shots and power-ups

A shot is an actor. Its weapon, power and level are in [`shot_code`](#actor-shot_code), who fired it is in [`shooter`](#actor-shooter).

```lua
script("MYTURRET", "OBJ", function(self, s)
    while true do
        self:fire_shot_from_bone_offset(0, 13, 0, -100, 200)
        s:wait(60)
    end
end)
```

| Command | What it does |
|---|---|
| <a id="fire_shot_from_bone"></a>`shot = actor:fire_shot_from_bone(bone, type)` | The actor fires a shot from one of its bones, in the direction it aims. 0 when there is no room for more shots. |
| <a id="fire_shot_from_bone_offset"></a>`shot = actor:fire_shot_from_bone_offset(bone, type[, x, y, z])` | The same, from a point beside the bone. |
| <a id="fire_shot_from_bone_point"></a>`shot = actor:fire_shot_from_bone_point(type, x, y, z, bone)` | The same as [`fire_shot_from_bone_offset`](#fire_shot_from_bone_offset), with the arguments in another order. |
| <a id="fire_shot"></a>`shot = game.fire_shot(type, vel_x, vel_y, vel_z)` | Makes a shot that nobody fires. The three numbers are its **velocity**. It appears at the origin of the world, so set its `pos_x`, `pos_y`, `pos_z` at once. |
| <a id="explode_shot"></a>`actor:explode_shot()` | Lets this shot explode: effect, damage around it, and it is gone. |
| <a id="update_shot_trail"></a>`actor:update_shot_trail()` | Draws the trail of this shot for this frame. |
| <a id="find_shot_target"></a>`found = actor:find_shot_target()` | Looks for a target in the direction this shot flies and puts it into [`object_a`](#actor-object_a). A shot of an enemy takes the player. |
| <a id="find_nuke_shot"></a>`shot = actor:find_nuke_shot(unused)` | A guided missile in flight that no script has taken yet, first of all one that aims at this actor. 0 when there is none. The argument does nothing. |
| <a id="set_shots_muted"></a>`game.set_shots_muted(muted)` | 1: new shots make no sound. |
| <a id="allocate_shot_id"></a>`id = game.allocate_shot_id()` | The number of a new stream of flames, 0 to 31. The flames of one stream belong together. |
| <a id="find_nearest_special_powerup"></a>`actor = actor:find_nearest_special_powerup()` | The nearest secret weapon that lies about and is not taken. 0 when there is none. |
| <a id="collect_powerup"></a>`what = actor:collect_powerup(mode)` | Gives this actor, a pickup, to the player. `mode` 0 finds out what it is from the letter in its model's name, 3 takes it from [`script_short_a`](#actor-script_short_a) with the ammunition in [`script_short_c`](#actor-script_short_c) and bits in [`script_short_d`](#actor-script_short_d) (1 endless, 2 without a sound, 4 without a remark), 1 and 2 only do the sound and the kind, 4 is the laser upgrade. Kinds: the numbers of the player's weapons, 19 health, 20 a life, 21 gold, 22 god mode, 23 invisible, 24 jetpack, 25 fuel. The result is the kind; 0x45 it was refused, 0x46 he has this weapon already, 0x29A nothing special. |
| <a id="remove_special_weapon"></a>`game.remove_special_weapon(weapon)` | Takes a weapon from the player, 0 for any. If he holds it he gets the pistol. |
| <a id="use_bonus_switch"></a>`object:use_bonus_switch(bonus)` | What the secret switches do. 0 and 1 kill all enemies around, 2 full health and more of it, 3 invisible, 4 big head, 5 the weapons of the start and full health, 6 opens a door for later (level flag 180), 7 laser upgrade, 8 and 9 swap left and right. |
| <a id="draw_weapon_banner"></a>`shown = object:draw_weapon_banner(weapon, time)` | Shows the name of a weapon and its turning model on the display, for this frame. This actor is the turning model; `time` 0x29A makes it. 0 in the dark half of blinking. |
| <a id="draw_jetpack_flames"></a>`actor:draw_jetpack_flames()` | Draws the flames of this jetpack for this frame, and its fuel on the display. |
| <a id="claim_shot_textures"></a>`actor:claim_shot_textures(weapon)` | *No effect.* Loaded pictures from the disc. |
| <a id="load_weapon_textures"></a>`actor:load_weapon_textures(weapon)` | *No effect.* Loaded pictures from the disc. |
| <a id="load_powerup_weapon_textures"></a>`actor:load_powerup_weapon_textures()` | *No effect.* Loaded pictures from the disc. |

**Numbers of the shots**

| Number | Shot | Number | Shot | Number | Shot |
|---|---|---|---|---|---|
| 1 | pistol | 12 | flames of an enemy | 22 | egg |
| 2 | rapid fire | 13 | fireball | 23 | time bomb |
| 3 | flame thrower | 14 | small fireball | 24 | jello |
| 4 | heat seeker | 15 | plasma | 25 | fire grenade |
| 5 | xenomatic | 16 | fyrball | 26 | ice grenade |
| 6 | freezer | 17 | fyrball without sound | 27 | heat seeker of an enemy |
| 7 | nuke | 18 | bolt | 28 | ice |
| 8 | mega blast | 19 | short bolt | 29 | part of a heat seeker |
| 9 | spear | 20 | spark | 30 | flame bomb |
| 10 | phlegm | 21 | spark bolt | 31 | ice bomb |
| 11 | laser |  |  |  |  |

For the shots of enemies the upper three bytes of the number can be a colour, red first: `0xFF4000 << 8 | 18` is an orange bolt.

<a id="t-surfaces"></a>

### Parts of a level: switches, lifts, force fields

Polygons of a level or of a model can carry the name of a script. They form one object of the kind `TAGGED`, and the script with that name runs on it. Its polygons are in numbered parts. The commands of this chapter start with `surface:`, `self` in such a script.

A tagged object gets messages when something happens to it: the kind is the number of the table, then follow the number of the part, the place as x, y, z, and the actor that did it.

```lua
script("MYPLATE", "TAGGED", function(self, s)
    while true do
        s:wait_message()
        local got, kind, piece, x, y, z, who = s:receive_message()
        if kind == 4 and who == game.player then
            self:set_part_color(piece, 0, 255, 0)
            game.play_sound_at("amfx", 1, x, y, z)
            self:set_surface_level_flag(self.id)
        end
    end
end)
```

| Command | What it does |
|---|---|
| <a id="set_part_color"></a>`surface:set_part_color(part, red, green, blue)` | Colour of all corners of a part. |
| <a id="get_part_color"></a>`found, red, green, blue = surface:get_part_color(part)` | Colour of the first corner of a part. |
| <a id="set_part_color_trail"></a>`surface:set_part_color_trail(part, red, green, blue)` | Running light: the part gets the colour, and each of the eight before it half as much as the next. |
| <a id="set_part_solid"></a>`surface:set_part_solid(part, solid)` | 0: everybody goes through the part, shots and camera too. 1: solid again. |
| <a id="get_part_center"></a>`found, x, y, z = surface:get_part_center(part)` | The middle of a part in the world. `found` is -1, or 0 when there is no such part. |
| <a id="get_part_polygon_center"></a>`found, x, y, z = surface:get_part_polygon_center(part, index)` | The middle of one polygon of a part. |
| <a id="get_part_polygon_normal"></a>`found, x, y, z = surface:get_part_polygon_normal(part, index)` | The direction one polygon of a part looks, as a vector of the length 4096. |
| <a id="scroll_part_texture"></a>`changed = surface:scroll_part_texture(part, texture, u, v, scale_u, scale_v)` | Moves and stretches the picture of a part: 4096 is its full width, and scale 1.0. Works only with an empty name for `texture`. Gives the number of polygons. |
| <a id="animate_liquid_surface"></a>`surface:animate_liquid_surface(part, brightness)` | One frame of glowing lava: `brightness` 0 to 128 rises and falls, the picture flickers and the corners move. |
| <a id="update_fan"></a>`actor:update_fan()` | One frame of a fan with the strength in [`script_int_a`](#actor-script_int_a): its sound, the wind that pulls actors along [`vector_a`](#actor-vector_a) and pushes them along [`vector_b`](#actor-vector_b), and the blades that kill. |
| <a id="claim_texture"></a>`ok = surface:claim_texture(texture)` | Kept a picture in the memory of the console. In the port always 1. |

**Messages of a tagged object**

| Kind | When |
|---|---|
| -1 | a player uses it |
| 1 | a shot hits it |
| 2 | it is woken up again |
| 3 | someone touches it as a wall |
| 4 | someone touches it as floor or ceiling |
| 8 | someone finds it as a ledge |
| 0x40 | a player stands on it or above it |

<a id="t-levels"></a>

### Levels and their flags

A level has 511 flags, numbers 1 to 511, each 0 or 1. They are saved with the game and stay when the player leaves the level and comes back. Doors, switches and placed actors use them. To read one: `self.level.flags_12`.

```lua
if self.level.flags_40 == 0 then
    self:set_level_flag(40)
    self.pos_y = self.pos_y - 500
end
```

| Command | What it does |
|---|---|
| <a id="set_level_flag"></a>`actor:set_level_flag(flag)` | Sets a flag of the actor's level to 1. |
| <a id="clear_level_flag"></a>`actor:clear_level_flag(flag)` | Sets a flag of the actor's level to 0. |
| <a id="set_surface_level_flag"></a>`surface:set_surface_level_flag(flag)` | Sets a flag of the level this part belongs to. |
| <a id="clear_surface_level_flag"></a>`surface:clear_surface_level_flag(flag)` | Clears a flag of the level this part belongs to. |
| <a id="set_level_visible"></a>`old = game.set_level_visible(level[, visible])` | Shows (1) or hides (0) a loaded level by its name and gives the old value, -1 when it is not loaded. Without the second argument it only asks. |
| <a id="get_level_value"></a>`value = game.get_level_value(index)` | One of the 128 numbers a level brings along, by index. They come from the level's file; read them to find out how far or how fast something shall go. |
| <a id="reveal_map_section"></a>`game.reveal_map_section(section)` | Uncovers a section (0 to 8) on the map of the player's level and opens the map. |

<a id="t-values"></a>

### Shared values and arrays

A shared value is a number of a level with a name and a number, for example `"GATE", 2`. Every script of the level can read it, it is saved, and it stays when the actors go. Make it with `create_...` once: creating does not look for an old one. So ask first, as in the example.

There are three sets of the same commands, by what stands in front of the colon: an actor, a part of a level (`surface`), or the level itself. The values are the same ones. At most 220 can exist at once. [`event.shared_value_changed`](#event-shared_value_changed) is raised whenever one is made or set.

An array is a row of numbers that belongs to nobody. Keep its number in a field, and free it when it is no longer needed.

```lua
local found, open = self:get_shared_value("GATE", 2)
if found == 0 then
    self:create_shared_value("GATE", 2, 0)
elseif open == 1 then
    self.hidden = 1
end
```

| Command | What it does |
|---|---|
| <a id="create_shared_value"></a>`actor:create_shared_value(name, number, value)` | Makes a shared value in the actor's level. |
| <a id="get_shared_value"></a>`found, value = actor:get_shared_value(name, number)` | Reads a shared value. `found` is 1, or 0 when there is none; `value` is nil then. |
| <a id="set_shared_value"></a>`found = actor:set_shared_value(name, number, value)` | Changes a shared value that is there. |
| <a id="create_surface_shared_value"></a>`surface:create_surface_shared_value(name, number, value)` | [`create_shared_value`](#create_shared_value) for a part of a level. |
| <a id="get_surface_shared_value"></a>`found, value = surface:get_surface_shared_value(name, number)` | [`get_shared_value`](#get_shared_value) for a part of a level. |
| <a id="set_surface_shared_value"></a>`found = surface:set_surface_shared_value(name, number, value)` | [`set_shared_value`](#set_shared_value) for a part of a level. |
| <a id="get_shared_value_of_self"></a>`found, value = level:get_shared_value_of_self(name, number)` | [`get_shared_value`](#get_shared_value) for a level. |
| <a id="set_shared_value_of_self"></a>`found = level:set_shared_value_of_self(name, number, value)` | [`set_shared_value`](#set_shared_value) for a level. |
| <a id="create_array"></a>`array = game.create_array(count)` | Makes an array of `count` zeros and gives its number. |
| <a id="set_array"></a>`game.set_array(array, index, values...)` | Writes one or more numbers from `index` on. The first index is 0. |
| <a id="get_array"></a>`value = game.get_array(array, index)` | Reads a number; nil when there is no such array. |
| <a id="free_array"></a>`game.free_array(array)` | Removes an array. |

<a id="t-billboards"></a>

### Billboards: explosions, glows and other flat pictures

A billboard is a picture that always faces the camera. [`create_billboard`](#create_billboard) gives a handle, a small number; 0 means there was no room for more (62 at once). Some end by themselves, others stay until [`destroy_billboard`](#destroy_billboard). An actor can keep up to four handles in [`billboards`](#actor-billboards), one per byte; they go away with it.

```lua
-- A red lamp that stays with the actor.
local lamp = self:create_billboard(4, 0, -300, 0, 1)
game.set_billboard_color(lamp, 255, 40, 40)
game.set_billboard_size(lamp, 200)
self.billboards = lamp                        -- goes away with the actor
```

| Command | What it does |
|---|---|
| <a id="create_billboard"></a>`billboard = object:create_billboard(type, x, y, z[, attach])` | Makes a billboard at a place in the world. With `attach` = 1 the place is relative to the actor, and the picture moves with it. |
| <a id="destroy_billboard"></a>`game.destroy_billboard(billboard)` | Removes a billboard. |
| <a id="destroy_billboards"></a>`game.destroy_billboards(billboards)` | Removes up to four billboards whose handles are packed in one number, as in [`billboards`](#actor-billboards). |
| <a id="set_billboard_pos"></a>`ok = game.set_billboard_pos(billboard, x, y, z)` | Moves a billboard. |
| <a id="get_billboard_pos"></a>`found, x, y, z = game.get_billboard_pos(billboard)` | Where a billboard is. `found` is 0 when it is gone. |
| <a id="set_billboard_size"></a>`ok = game.set_billboard_size(billboard, size)` | Size of a billboard. |
| <a id="get_billboard_size"></a>`size = game.get_billboard_size(billboard)` | Size of a billboard. |
| <a id="set_billboard_color"></a>`ok = game.set_billboard_color(billboard, red, green, blue)` | Colour of a billboard, 128 for each is the picture's own. |
| <a id="set_billboard_depth_bias"></a>`ok = game.set_billboard_depth_bias(billboard, bias)` | Draws it as if it were nearer to the camera, 0 to 1023, so that it does not sink into what is around it. |
| <a id="set_billboard_hidden"></a>`ok = game.set_billboard_hidden(hidden, billboard)` | Hides (1) or shows (0) a billboard. The number for hidden comes first. |
| <a id="set_billboards_hidden"></a>`ok = game.set_billboards_hidden(hidden, billboards)` | The same for up to four handles in one number. |
| <a id="stop_billboard_animation"></a>`game.stop_billboard_animation(billboard, stop)` | 1 holds the present picture, 0 goes on. |
| <a id="is_billboard_ended"></a>`ended = game.is_billboard_ended(billboard)` | Not 0 when the animation is over or the billboard is gone. |

**Types of billboards**

| Type | Picture | Type | Picture | Type | Picture |
|---|---|---|---|---|---|
| 0 | puff of smoke | 14 | flash | 28 | grey explosion |
| 1 | explosion | 15 | zap | 29 | turning plasma |
| 2 | fireball | 16 | nuke, fire | 30 | lightning, behind |
| 3 | flare, blinking | 17 | nuke, flash | 31 | lightning, before |
| 4 | flare | 18 | flame of a jet | 32 | bubble |
| 5 | flare, fading | 19 | puff of a jet | 33 | piece of an eyebot |
| 6 | charge | 20 | column of steam | 34 | piece of the eye boss |
| 7 | charging | 21 | cloud of steam | 35 | piece of a sheik |
| 8 | charge, fading | 22 | glow of fire | 36 | piece of jelly |
| 9 | charging, fading | 23 | teleport | 37 | piece of a fish |
| 10 | plasma | 24 | clone | 38 | tiny piece |
| 11 | trail of plasma | 25 | force field | 39 | shadow |
| 12 | nuke | 26 | heat shot |  |  |
| 13 | rings | 27 | wide flare |  |  |

<a id="t-emitters"></a>

### Emitters: sparks, smoke, debris

An emitter throws up to 32 particles from one point. Most end by themselves. There are 32 at once; the handle is 1 to 32, or 0 when none was free.

```lua
local sparks = game.create_emitter(16, self.pos_x, self.pos_y, self.pos_z, 16, 0)
game.set_emitter_color(sparks, 255, 200, 0)
```

| Command | What it does |
|---|---|
| <a id="create_emitter"></a>`emitter = game.create_emitter(type, x, y, z, count, scale)` | Throws `count` particles, at most 32. `scale` changes their size: 0 is the usual one, about 100 makes them one step larger. |
| <a id="set_emitter_color"></a>`game.set_emitter_color(emitter, red, green, blue)` | Colour of the particles. Each one is a little lighter or darker. |
| <a id="set_emitter_pos"></a>`game.set_emitter_pos(emitter, x, y, z)` | Moves the point the particles come from. |
| <a id="set_emitter_frames_left"></a>`game.set_emitter_frames_left(emitter, frames)` | How many frames the emitter goes on. Call it in every frame with a small number to keep one alive. |

**Types of emitters**

| Type | Particles | Type | Particles | Type | Particles |
|---|---|---|---|---|---|
| 0 | bubbles | 10 | small puffs of smoke | 20 | cyan smoke |
| 1 | sparks of plasma | 11 | cloud of dust | 21 | pieces of a fish |
| 2 | red smoke | 12 | pieces of an alien | 22 | tiny pieces |
| 3 | green smoke | 13 | pieces of an eyebot | 23 | tall splash |
| 4 | green cloud | 14 | sparks of a flame | 24 | small splash |
| 5 | steam of plasma | 15 | green drops | 25 | wide splash |
| 6 | large debris | 16 | blue sparks | 26 | bubbles at the surface |
| 7 | debris | 17 | pieces of jelly | 27 | smoke at the surface |
| 8 | splinters | 18 | pieces of the eye boss | 28 | feathers |
| 9 | puffs of smoke | 19 | pieces of a sheik |  |  |

<a id="t-drawing"></a>

### Drawing for one frame

These commands draw something for the present frame only. Call them in every frame as long as it shall be seen.

```lua
-- A ring that grows for a second.
s:reserve(1)
while s[-1] < 30 do
    s[-1] = s[-1] + 1
    game.draw_energy_ring(20 * s[-1], 30, 0xFF800000, 0x0000FF00, self.pos_x, self.pos_y, self.pos_z, 0, 10, 0)
    s:wait(1)
end
```

| Command | What it does |
|---|---|
| <a id="draw_energy_ring"></a>`game.draw_energy_ring(inner_radius, outer_width, outer_color, inner_color, x, y, z, depth_offset, height, pulse)` | A flat ring around a point. A colour is red, green, blue and an empty byte (`0xRRGGBB00`), or a number below 256 for grey. `height` makes the outer edge stand up; a negative one lets it tremble like lightning. `pulse` lets the light beat. |
| <a id="draw_glow_disc"></a>`game.draw_glow_disc(radius, x, y, z)` | A disc of light that faces the camera, orange. Add `1 << 31` to the radius for blue. |
| <a id="draw_steam_jet"></a>`pieces = actor:draw_steam_jet(full)` | A column of steam from the actor down to the height [`vector_a`](#actor-vector_a) y. With `full` = 0 the lower end is cut by 800 for each step [`script_int_d`](#actor-script_int_d) is above [`script_int_c`](#actor-script_int_c). |
| <a id="draw_jet_flame"></a>`actor:draw_jet_flame(size, x, y, z)` | The flame of a rocket, at a place relative to the actor. |
| <a id="draw_screen_color"></a>`game.draw_screen_color(red, green, blue, blend)` | Covers the whole screen with a colour. `blend` = 1 lets the picture shine through. |
| <a id="blend_light_colors"></a>`game.blend_light_colors(color_from, color_to, value, range, billboards)` | Gives up to three billboards (handles in the bytes of `billboards`) a colour between two others: `value` of `range` steps. The colours are red, green, blue with an empty last byte (`0xRRGGBB00`). |
| <a id="create_vortex_sprite"></a>`sprite = game.create_vortex_sprite()` | Makes the whirl that covers the screen when the player goes through a vortex. |
| <a id="place_vortex_sprite"></a>`game.place_vortex_sprite(sprite, size, angle, color)` | Size, angle and colour (`0xBBGGRR`) of the whirl. It is always in the middle. |
| <a id="destroy_screen_sprite"></a>`game.destroy_screen_sprite(sprite)` | Removes the whirl. |
| <a id="load_effect_textures"></a>`actor:load_effect_textures(set)` | *No effect.* Loaded pictures from the disc. |

<a id="t-hud"></a>

### Text and display

The display is 512 wide and 240 high, whatever the window is; 256, 120 is the middle.

```lua
-- Two seconds of text that fades in.
s:reserve(1)
while s[-1] < 60 do
    s[-1] = s[-1] + 1
    game.draw_text(256, 100, math.min(s[-1] * 400, 6000), "HELLO")
    s:wait(1)
end
```

| Command | What it does |
|---|---|
| <a id="draw_text"></a>`game.draw_text(x, y, brightness, texts...)` | Writes text for this frame, centred at the place. `brightness` is 0 to 8160: from black to white. Several texts are joined. A number is not written; make it a text first: `"" .. n`. |
| <a id="show_boss_health"></a>`game.show_boss_health(health, max_health)` | The bar with the health of a boss. Call it in every frame; the bar goes away 75 frames after the last change. |
| <a id="show_air_bar"></a>`game.show_air_bar()` | The bar with the player's air ([`air`](#game-air)), for this frame. |
| <a id="show_lives"></a>`game.show_lives(mode)` | The face with the number of lives: 1 makes it, 2 draws the number (call it in every frame), 0 removes it. |
| <a id="draw_babe_count"></a>`game.draw_babe_count(saved, remaining, brightness)` | Writes how many babes are saved and how many are left, for this frame. `brightness` in percent. |

<a id="t-camera"></a>

### Camera

The camera is an actor, [`camera`](#game-camera), and has the mode in its [`script_short_a`](#actor-script_short_a). For a scene of your own let an actor take it over, move that actor, and give the camera back. While a scene runs, [`controls_locked`](#game-controls_locked) = 1 stops the player.

With several players each has his own camera; these commands work on that of the player the script is about.

```lua
-- Three seconds from above, then back. Another script begins it: self:spawn_actor("", "MYEYE")

script("MYEYE", "OBJ", function(self, s)
    self.pos_y = self.pos_y - 2000
    self.rot_x = -700                         -- looks down
    game.controls_locked = 1
    self:take_over_camera()
    s:wait(90)
    game.release_camera()
    game.controls_locked = 0
    self:remove_self()
end)
```

| Command | What it does |
|---|---|
| <a id="take_over_camera"></a>`old_mode = actor:take_over_camera()` | The camera stands where this actor stands and looks where it looks. |
| <a id="release_camera"></a>`old_mode = game.release_camera(unused...)` | The camera goes back to the player. |
| <a id="copy_camera_transform"></a>`mode = actor:copy_camera_transform()` | Puts this actor to the place and the direction of the camera. |
| <a id="set_camera_offsets"></a>`old_pitch = game.set_camera_offsets(pitch, yaw, height, unused, distance)` | Where the camera wants to be: pitch and yaw relative to the player, height above him (negative is up), distance (negative is behind). The fourth argument does nothing. |
| <a id="reset_camera_offsets"></a>`game.reset_camera_offsets()` | Back to the usual place. |
| <a id="set_camera_speeds"></a>`game.set_camera_speeds(turn, tilt, follow, offset)` | How quickly the camera turns, tilts, follows and changes its place: the part of the way per frame, 4096 is all at once. |
| <a id="reset_camera_speeds"></a>`game.reset_camera_speeds()` | Back to the usual speeds: 1024, 3072, 1024, 256. |
| <a id="shake_camera"></a>`game.shake_camera(strength)` | Shakes the cameras of all players up and down; it dies away by itself. |

**Modes of the camera**

| Mode | Camera | Mode | Camera |
|---|---|---|---|
| 0 | to the right of the player | 7 | locked |
| 1 | follows him | 8, 9 | led by a script |
| 2 | to the left | 10 | near |
| 3 | circles | 11 | death |
| 4 | looks around |  |  |
| 5 | swimming |  |  |
| 6 | circles and turns |  |  |

<a id="t-player"></a>

### The player

[`player`](#game-player) is Blasto's actor: `game.player.health`, `game.player:damage_self(100)`. More about him is in the [fields of the game](#f-player).

Blasto has sets of animations; those outside the basic one are asked for, waited for and then used, as in the example. The sets: 0 basic, 1 carrying and riding, 2 jetpack, 3 swimming, 4 special ones with a number, 10 and 11 idling, 13 dying.

```lua
-- Set 4, number 2, animation 0 of it; then the basic set again.
script("MYDANCE", "OBJ", function(self, s)       -- runs on the player
    game.select_player_anim_set(4, 2)
    local ok = self:wait_use_anim_set(4, 2)
    if ok == 1 then
        game.lock_player_anim_set(4)
        self:restart_anim(0, 1)
        self:wait_anim_finished()
        game.unlock_player_anim_set(4)
    end
    game.select_player_anim_set(0, 0)
    self:wait_use_anim_set(0, 0)
end)
```

| Command | What it does |
|---|---|
| <a id="get_player_x"></a>`x = game.get_player_x()` | The same as `game.player.pos_x`. |
| <a id="get_player_y"></a>`y = game.get_player_y()` | The same as `game.player.pos_y`. |
| <a id="get_player_z"></a>`z = game.get_player_z()` | The same as `game.player.pos_z`. |
| <a id="get_player_yaw"></a>`yaw = game.get_player_yaw()` | The same as `game.player.rot_y`. |
| <a id="set_player_yaw"></a>`game.set_player_yaw(yaw)` | Turns the player at once. Use this instead of `rot_y`, or the controls turn him back. |
| <a id="get_buttons"></a>`buttons = game.get_buttons()` | The buttons the player holds, by the [bits of the buttons](#buttons). |
| <a id="is_player_firing"></a>`ready = game.is_player_firing()` | 1 when the player stands idle and may do something. The name misleads: it does not tell about shooting. |
| <a id="kill_player"></a>`result = game.kill_player(anim_set, anim)` | Kills the player with this animation of this set. With a negative `anim` he dies without one, after so many frames. Does nothing while the level ends. |
| <a id="refill_player"></a>`game.refill_player()` | Full health, the usual ammunition and full fuel. |
| <a id="apply_pending_health"></a>`game.apply_pending_health()` | Gives the player the health he collected, up to his maximum. |
| <a id="set_rumble"></a>`game.set_rumble(strength)` | Lets the player's gamepad shake; 0 stops. |
| <a id="select_player_anim_set"></a>`ok = game.select_player_anim_set(set, number)` | Asks for a set of the player's animations. |
| <a id="wait_use_anim_set"></a>`result = actor:wait_use_anim_set(set, number)` *waits* | Waits until the set asked for is there, and uses it. 1 it is in use, -1 nobody asked for it, -2 the place is locked. |
| <a id="lock_player_anim_set"></a>`old = game.lock_player_anim_set(set)` | Nothing may replace the set until it is unlocked. |
| <a id="unlock_player_anim_set"></a>`old = game.unlock_player_anim_set(set)` | Undoes [`lock_player_anim_set`](#lock_player_anim_set). |
| <a id="is_player_anim_set_loaded"></a>`loaded = game.is_player_anim_set_loaded()` | 1 when any of the sets 0 to 4 is there. |
| <a id="reset_safe_positions"></a>`ok = game.reset_safe_positions()` | After a fall the player comes back to the last places he stood on. This makes the present place the only one: use it after you moved him. |
| <a id="clear_safe_positions"></a>`game.clear_safe_positions()` | Forgets those places. |
| <a id="reset_player_trail"></a>`game.reset_player_trail()` | In the port it does the same as [`reset_safe_positions`](#reset_safe_positions). |

<a id="t-progress"></a>

### Progress of the game: babes, saving, the end of a level

To go to another level set [`next_level`](#game-next_level).

```lua
-- To the first start of level 3.
game.next_level = 3 | 0 << 6
```

| Command | What it does |
|---|---|
| <a id="save_game"></a>`game.save_game()` | Opens the screen for saving after this frame. |
| <a id="request_game_exit"></a>`game.request_game_exit(reason)` | The player lost: 4 he died, 8 he fell, 0x10 he drowned, 0x40 another end. The scene with the skull follows, then a life less or the end. |
| <a id="end_game_over"></a>`game.end_game_over()` | Ends the scene with the skull; the player comes back. |
| <a id="get_babe_saved"></a>`saved = game.get_babe_saved(index)` | 1 when the babe with this number is saved. |
| <a id="set_babe_saved"></a>`saved = game.set_babe_saved(index, saved)` | Marks a babe as saved (1) or not (0). |
| <a id="get_babe_count"></a>`saved, remaining = game.get_babe_count()` | Counts the babes of the level: how many are saved and how many are left. |
| <a id="set_story_flag_once"></a>`before = game.set_story_flag_once(flag)` | For hints that are given once in a game: 0 the first time for this flag (0 to 31), later not 0. |
| <a id="set_epod_seen"></a>`game.set_epod_seen()` | From now on the menu lets the player go back to the fortress. |
| <a id="set_cheat_flags"></a>`game.set_cheat_flags(flags)` | Switches on cheats and rewards of this session, by the bits of [`cheat_flags`](#game-cheat_flags). Cannot switch them off. |
| <a id="test_cheat_flags"></a>`all_set = game.test_cheat_flags(flags)` | 1 when all these bits are set. |
| <a id="set_flag_800100ac"></a>`game.set_flag_800100ac()` | Opens the gallery of the babes in the menu. |

<a id="t-sound"></a>

### Sound

A sound is a bank, four letters, and a number in it. The banks: `amfx` general effects, `bl01` weapons, `am01`, `am02`, `am03` and `amvt` surroundings, `en01` to `en04` and `enrb` enemies, `bd01` grunts. The ambient and enemy banks change with the level; `amfx` and `bl01` are always there. The panel [Sounds](EDITOR-PANELS.md#sounds) of the program plays them all.

A loop sound goes on until it is stopped or its object goes. It has a number of your choice, which only has to differ from the other loop sounds of the same object. 0x29A makes it sound higher when it comes nearer and lower when it leaves.

Volumes are 0 to 127. Pitches are notes, 0 to 127, one step is a semitone.

```lua
self:play_sound("amfx", 12)
self:start_loop_sound("bl01", 41, 2112)      -- 2112: our own number
s:wait(90)
self:stop_loop_sound(2112)
```

| Command | What it does |
|---|---|
| <a id="play_sound"></a>`actor:play_sound(bank, sound)` | Plays a sound once where the actor is; the farther away, the softer. On the player it is always loud. |
| <a id="play_sound_at"></a>`game.play_sound_at(bank, sound, x, y, z)` | Plays a sound once at a place. |
| <a id="play_global_sound"></a>`game.play_global_sound(bank, sound)` | Plays a sound once, equally loud everywhere. |
| <a id="play_sound_with_volume"></a>`game.play_sound_with_volume(bank, sound, volume)` | The same with a volume: -1 is the sound's own, -2 keeps the present one. |
| <a id="stop_sound"></a>`game.stop_sound(bank, sound)` | Stops a sound. |
| <a id="stop_all_sound_voices"></a>`game.stop_all_sound_voices()` | Stops all sounds at once. |
| <a id="fade_sound_volume"></a>`game.fade_sound_volume(bank, sound, volume, frames, mode)` | Moves the volume of a sound to `volume` within these frames; -1 is its own volume, -3 goes to 0 and stops it. `mode` is 2; with 3 a movement that is under way is adapted. |
| <a id="get_sound_volume"></a>`volume = game.get_sound_volume(bank, sound, which)` | Volume of a sound: `which` -1 its own, -2 the present one. |
| <a id="slide_sound_pitch"></a>`game.slide_sound_pitch(bank, sound, note, frames, mode)` | Moves the pitch of a sound to `note` within these frames, 0 is at once. -1 is its own pitch. `mode` is 2; with 3 a movement that is under way is adapted. |
| <a id="get_sound_pitch"></a>`note = game.get_sound_pitch(bank, sound, which)` | Pitch of a sound: `which` -1 its own, -2 the present one. |
| <a id="start_loop_sound"></a>`sound = actor:start_loop_sound(bank, sound, id)` | Starts a sound that goes on and follows the actor. If one with this `id` plays already, nothing changes. -1 when it cannot be played. |
| <a id="stop_loop_sound"></a>`actor:stop_loop_sound(id)` | Stops a loop sound. |
| <a id="stop_all_loop_sounds"></a>`object:stop_all_loop_sounds()` | Stops all loop sounds of the object. |
| <a id="get_loop_sound"></a>`sound = actor:get_loop_sound(id)` | Not 0 while this loop sound plays. |
| <a id="set_loop_sound_volume"></a>`actor:set_loop_sound_volume(id, percent)` | Makes a loop sound louder or softer than usual by so many percent: -50 is half, 0 as usual. |
| <a id="set_loop_sound_pitch"></a>`actor:set_loop_sound_pitch(id, offset)` | Makes a loop sound higher or lower than usual by so many notes. |
| <a id="start_attached_sound"></a>`sound = surface:start_attached_sound(bank, sound, id)` | [`start_loop_sound`](#start_loop_sound) for a part of a level. Say where it is with [`move_attached_sound`](#move_attached_sound). |
| <a id="stop_attached_sound"></a>`surface:stop_attached_sound(id)` | [`stop_loop_sound`](#stop_loop_sound) for a part of a level. |
| <a id="get_attached_sound"></a>`sound = surface:get_attached_sound(id)` | [`get_loop_sound`](#get_loop_sound) for a part of a level. |
| <a id="move_attached_sound"></a>`surface:move_attached_sound(id, x, y, z)` | Where a loop sound of a part comes from. |
| <a id="get_main_sound_bank"></a>`bank = game.get_main_sound_bank()` | The bank `amfx` as a number. It can stand wherever a bank is asked for. |
| <a id="get_ambient_sound_bank"></a>`bank = game.get_ambient_sound_bank()` | The bank of the surroundings in the present level. |
| <a id="get_enemy_sound_bank"></a>`bank = game.get_enemy_sound_bank()` | The bank of the enemies in the present level. |
| <a id="load_level_sounds"></a>`game.load_level_sounds(level_name)` | Loads the banks that belong to a level, by the level's name. |

<a id="t-music"></a>

### Music

The music follows the danger by itself: the more enemies are near, the wilder it is.

```lua
game.fade_out_music(60)
s:wait(60)
game.play_music("DESERT1")
```

| Command | What it does |
|---|---|
| <a id="play_music"></a>`game.play_music(level_name)` | Loads the music of a level, by the level's name, and starts it. If it plays already it is faded in. |
| <a id="start_music"></a>`game.start_music(unused)` | Starts the loaded music, or fades it in. |
| <a id="fade_in_music"></a>`game.fade_in_music([frames])` | Brings the music back to its usual volume, in 90 frames if nothing else is said. |
| <a id="fade_out_music"></a>`game.fade_out_music([frames])` | Makes the music silent, in 90 frames if nothing else is said. |
| <a id="set_music_variable"></a>`game.set_music_variable(variable, value)` | The pieces listen to eight numbers, 0 to 7. 4 is the dance club, 5 god mode, 7 the fight with a boss (0 normal, 1 and 2 the two halves of the fight). *Not certain:* What 0 to 3 and 6 are for in each piece is not known. |

<a id="t-speech"></a>

### Speech and cut scenes

What Blasto, the babes and the enemies say comes from the disc. The game decides which of several lines is taken, and does not let one speak over another: a command can do nothing for that reason.

A cut scene is one long recording with a list of cues. When a cue is reached [`event.cutscene_cue`](#event-cutscene_cue) is raised with its kind and value; what happens then is the work of scripts. Positions in the recording are counted 150 to the second.

```lua
-- A cut scene of our own list of cues.
game.begin_cutscene_cues(3)
game.add_cutscene_event(0, 1, 2)              -- at the start: kind 1, value 2
game.add_cutscene_end_marker(1500, 1)         -- after ten seconds
game.end_cutscene_cues()
self:on_event(part.cue, event.cutscene_cue, 1)
while game.play_cutscene(3) == 0 do s:wait(1) end
```

| Command | What it does |
|---|---|
| <a id="play_event_line"></a>`result = game.play_event_line(line, yaw)` | Blasto says a line of the story, 0x32 to 0x4D, 0xC8 or 0xCB, if he looks within about 61 degrees of `yaw`. Pass [`get_player_yaw`](#get_player_yaw) when the direction does not matter. -1: it could not be said now, try again later. Some numbers above do something else: 0x3E8 leads to level 1, 0x3E9 fades out the music, 0x3EA plays the music of DESERT1, 0x7D0 stops the speech. |
| <a id="play_babe_comment"></a>`game.play_babe_comment(kind)` | Blasto talks about a babe: 1 when he sees one, 2 when he has saved one. |
| <a id="play_babe_voice"></a>`clip = game.play_babe_voice(kind, x, y, z)` | A babe speaks at a place: 2 one of her lines, 3 one of the three she has for being saved. -1 when she could not. |
| <a id="play_player_hurt_voice"></a>`game.play_player_hurt_voice(damage_type)` | Blasto cries out, or says his last words when his health is gone. The number is the kind of damage. |
| <a id="play_enemy_voice"></a>`actor:play_enemy_voice(reason)` | A line about this enemy, or one of its own. `reason`: 0 and up what Blasto says when he killed it with that kind of damage, -2 when a shot did nothing to it, -3 and -4 the enemy cries, -5 one of three lines for a special scene. Only for enemies or with the bit 0x200 in [`flags`](#actor-flags). |
| <a id="play_beam_grunt"></a>`game.play_beam_grunt(x, y, z)` | Someone groans at a place, at most every 45 frames. |
| <a id="play_first_teleport_line"></a>`game.play_first_teleport_line()` | What Blasto says when he is teleported for the first time. Once in a session. |
| <a id="play_ant_wizard_voice"></a>`game.play_ant_wizard_voice(x, y, z)` | A line of the ant wizard at a place. |
| <a id="play_crystal_boss_voice"></a>`game.play_crystal_boss_voice(x, y, z)` | A line of the crystal boss at a place. |
| <a id="play_tiny_boss_voice"></a>`result = actor:play_tiny_boss_voice(x, y, z, mode)` | `mode` 0: a line of the tiny boss at a place; 1: he stops speaking; others: his sound without words. |
| <a id="play_cutscene"></a>`started = game.play_cutscene(cutscene)` | Starts cut scene 0 to 8. 0 means not yet: try again in the next frame. The music becomes softer. |
| <a id="set_cutscene_actor"></a>`game.set_cutscene_actor(slot, actor)` | Puts an actor into one of 16 places, so that the scripts of a cut scene find each other: 1 is Bosc, 4 the robot, 5 the camera. |
| <a id="get_cutscene_actor"></a>`actor = game.get_cutscene_actor(slot)` | The actor in this place. |
| <a id="begin_cutscene_cues"></a>`game.begin_cutscene_cues(cutscene)` | Begins the list of cues of a cut scene, 0 to 8. The commands below add to it. |
| <a id="add_cutscene_event"></a>`game.add_cutscene_event(position, kind, value)` | A cue with a kind and a value. |
| <a id="add_cutscene_negative_event"></a>`game.add_cutscene_negative_event(position, kind, value)` | The same with the value made negative. |
| <a id="add_cutscene_action"></a>`game.add_cutscene_action(position, action[, value1, value2, value3])` | A cue of kind 5, for the camera and the figures: one number for what to do and three more. They come packed in one value: bits 0-4, 5-13, 14-22, and 23 up. |
| <a id="add_cutscene_turn"></a>`game.add_cutscene_turn(position, value1, value2)` | A cue of kind 5 with the action 10, a turn. |
| <a id="add_cutscene_end_marker"></a>`game.add_cutscene_end_marker(position, kind)` | A cue with the value 0xFFFF: the end of something. *Not certain:* What each kind of end means is up to the scripts of the disc; only the game's own were looked at. |
| <a id="end_cutscene_cues"></a>`game.end_cutscene_cues()` | Ends the list. The port does not need it. |

<a id="t-nothing"></a>

### Commands that do nothing

Left over from the making of the game. They are called by translated scripts and may be ignored. To write into the log use Lua's `print`.

| Command | What it does |
|---|---|
| <a id="debug_print"></a>`game.debug_print(text...)` | *No effect.* Wrote text for the makers of the game. |
| <a id="debug_print_value"></a>`game.debug_print_value(text, value)` | *No effect.* Wrote text and a number. |
| <a id="no_operation_90"></a>`game.no_operation_90()` | *No effect.* Empty in the released game. *Not certain:* Its purpose is not known. |
| <a id="no_operation_109"></a>`game.no_operation_109(value)` | *No effect.* Empty in the released game. *Not certain:* Its purpose is not known. |
| <a id="no_operation_113"></a>`game.no_operation_113(a, b, c, d, e)` | *No effect.* Empty in the released game. *Not certain:* Its purpose is not known. |
| <a id="no_operation_114"></a>`game.no_operation_114()` | *No effect.* Empty in the released game. *Not certain:* Its purpose is not known. |
| <a id="no_operation_115"></a>`game.no_operation_115(value)` | *No effect.* Empty in the released game. *Not certain:* Its purpose is not known. |
| <a id="no_operation_442"></a>`game.no_operation_442(name)` | *No effect.* Named a colour in the description of a character. |
| <a id="no_operation_443"></a>`game.no_operation_443(name)` | *No effect.* Named an animation in the description of a character. |
| <a id="no_operation_444"></a>`game.no_operation_444()` | *No effect.* Ended the description of a character. |

## Events

`self:on_event(part.x, event.hit)` starts the part when the event reaches the object, once; with a third argument 1 every time ([Events and triggers](#t-events)). The argument of an event is in `s[-1]` of the script that starts.

Numbers up to 0xFFFF belong to one object; above that everybody hears them. Free for events of your own are numbers that are not in this list, for example 1000 and up.

### Something happened to it

| Event | Number | When | Argument |
|---|---|---|---|
| <a id="event-hit"></a>`event.hit` | 5 | Someone touched, shot or hurt it. | who did it |
| <a id="event-killed"></a>`event.killed` | 2 | Its health reached 0. On a level: a player came into it. On a group that stays: the last member left. | the attacker |
| <a id="event-used"></a>`event.used` | 10 | A player used it, got on or off, picked it up, or touched a harmless creature. | the player's actor |
| <a id="event-touched_ground"></a>`event.touched_ground` | 6 | It landed on something, or something landed on it. | the other actor, -1 for the level |
| <a id="event-touched_wall"></a>`event.touched_wall` | 7 | It ran into something, or something ran into it. | the other actor, -1 for the level |
| <a id="event-removed"></a>`event.removed` | 43 | It goes away for good, not when it comes back later. Comes through even when the triggers are paused. |  |
| <a id="event-too_far"></a>`event.too_far` | 29 | It is about to be taken out of the level because nobody is near. | 0 too far, 1 too high or low, or its level is gone |
| <a id="event-message_received"></a>`event.message_received` | 0 | A message for it has come. Take it with [`receive_message`](#receive_message). |  |
| <a id="event-model_loaded"></a>`event.model_loaded` | 1 | A model it asked for with [`request_model`](#request_model) is there. |  |
| <a id="event-level_left"></a>`event.level_left` | 3 | On a level: a player left it. |  |
| <a id="event-frozen"></a>`event.frozen` | 36 | On a player: a freezing shot hit him. |  |

### Senses

Come when a [sense](#t-senses) changes from no to yes or back. The sense has to be switched on.

| Event | Number | When | Argument |
|---|---|---|---|
| <a id="event-sees_player"></a>`event.sees_player` | 11 | It sees the player now (sense 1). |  |
| <a id="event-lost_sight"></a>`event.lost_sight` | 20 | It does not see him any more. |  |
| <a id="event-player_near"></a>`event.player_near` | 12 | The player is near, or a shot of his (sense 2). |  |
| <a id="event-player_not_near"></a>`event.player_not_near` | 21 | He is not near any more. |  |
| <a id="event-player_in_reach"></a>`event.player_in_reach` | 13 | The player can be reached (sense 4). |  |
| <a id="event-player_out_of_reach"></a>`event.player_out_of_reach` | 22 | He cannot be reached any more. |  |
| <a id="event-left_ground"></a>`event.left_ground` | 14 | There is no floor below it, or lava, a belt or steep ground (sense 8). |  |
| <a id="event-on_ground"></a>`event.on_ground` | 23 | There is good floor below it again. |  |
| <a id="event-turned_to_target"></a>`event.turned_to_target` | 15 | It looks at its target now (sense 0x10). |  |
| <a id="event-turning"></a>`event.turning` | 24 | It has to turn again. |  |
| <a id="event-looks_at_target"></a>`event.looks_at_target` | 16 | The look bone points at its target (sense 0x20). |  |
| <a id="event-look_moving"></a>`event.look_moving` | 25 | The look bone has to turn again. |  |
| <a id="event-second_looks_at_target"></a>`event.second_looks_at_target` | 17 | The second look bone points at its target (sense 0x40). |  |
| <a id="event-second_look_moving"></a>`event.second_look_moving` | 26 | The second look bone has to turn again. |  |
| <a id="event-entered_water"></a>`event.entered_water` | 18 | It got under water (sense 0x80); also on the player and the camera. |  |
| <a id="event-left_water"></a>`event.left_water` | 27 | It came out of the water; also on the player and the camera. |  |

### On the player

| Event | Number | When | Argument |
|---|---|---|---|
| <a id="event-dived"></a>`event.dived` | 19 | He dives. |  |
| <a id="event-at_water_surface"></a>`event.at_water_surface` | 28 | Swimming, he reached the surface. |  |
| <a id="event-speech_state"></a>`event.speech_state` | 41 | He begins or ends a line. | 20 when he begins, 0 when he ends |

### Between scripts

The game's scripts send these to each other, mostly as "now" or "done". Use them for your own objects as you like; on objects of the game look first what its scripts mean by them.

| Event | Number | When | Argument |
|---|---|---|---|
| <a id="event-deflected"></a>`event.deflected` | 30 | On a shot: it hit a player who cannot be hurt. On the jetpack: it was switched off in water. Everywhere else a script's "now": a door opens, a machine starts. | on a shot: the player |
| <a id="event-script_31"></a>`event.script_31` | 31 | Only from scripts. |  |
| <a id="event-jetpack_refueled"></a>`event.jetpack_refueled` | 32 | Only from scripts, on the jetpack. |  |
| <a id="event-script_33"></a>`event.script_33` | 33 | Only from scripts. |  |
| <a id="event-jetpack_lost"></a>`event.jetpack_lost` | 34 | Only from scripts, on the jetpack. |  |
| <a id="event-script_39"></a>`event.script_39` | 39 | Only from scripts. |  |
| <a id="event-script_40"></a>`event.script_40` | 40 | Only from scripts. |  |

### For everybody

These reach every trigger that waits for them, on whatever object it is.

| Event | Number | When | Argument |
|---|---|---|---|
| <a id="event-shared_value_changed"></a>`event.shared_value_changed` | 0x1002C | A [shared value](#t-values) was made or set, any of them. | the new value; none when it is 0 |
| <a id="event-cutscene_cue"></a>`event.cutscene_cue` | 0x1002D | A cue of the running [cut scene](#t-speech) was reached. | two: the kind in `s[-2]`, the value in `s[-1]` |
| <a id="event-reference_point_set"></a>`event.reference_point_set` | 0x1002B | [`mark_reference_point`](#mark_reference_point) was used. |  |

### Buttons

Also for everybody. The argument holds the [bits of the buttons](#buttons).

| Event | Number | When | Argument |
|---|---|---|---|
| <a id="event-button_pressed"></a>`event.button_pressed` | 0x10002 | Any button was pressed. | the buttons that were pressed |
| <a id="event-dpad_pressed"></a>`event.dpad_pressed` | 0x10003 | Any direction of the cross was pressed. | as above |
| <a id="event-left_pressed"></a>`event.left_pressed` | 0x10006 | Left on the cross was pressed. | as above |
| <a id="event-right_pressed"></a>`event.right_pressed` | 0x10007 | Right on the cross was pressed. | as above |
| <a id="event-up_pressed"></a>`event.up_pressed` | 0x10008 | Up on the cross was pressed. | as above |
| <a id="event-down_pressed"></a>`event.down_pressed` | 0x10009 | Down on the cross was pressed. | as above |
| <a id="event-square_pressed"></a>`event.square_pressed` | 0x1000A | Square was pressed. | as above |
| <a id="event-triangle_pressed"></a>`event.triangle_pressed` | 0x1000B | Triangle was pressed. | as above |
| <a id="event-circle_pressed"></a>`event.circle_pressed` | 0x1000C | Circle was pressed. | as above |
| <a id="event-cross_pressed"></a>`event.cross_pressed` | 0x1000D | Cross was pressed. | as above |
| <a id="event-select_pressed"></a>`event.select_pressed` | 0x1000E | Select was pressed. | as above |
| <a id="event-start_pressed"></a>`event.start_pressed` | 0x1000F | Start was pressed. | as above |
| <a id="event-l1_pressed"></a>`event.l1_pressed` | 0x10010 | L1 was pressed. | as above |
| <a id="event-l2_pressed"></a>`event.l2_pressed` | 0x10011 | L2 was pressed. | as above |
| <a id="event-r1_pressed"></a>`event.r1_pressed` | 0x10012 | R1 was pressed. | as above |
| <a id="event-r2_pressed"></a>`event.r2_pressed` | 0x10013 | R2 was pressed. | as above |
| <a id="event-button_released"></a>`event.button_released` | 0x10014 | Any button was let go. | the buttons that were **pressed** meanwhile, not those that were let go: a mistake of the original that is kept |
| <a id="event-dpad_released"></a>`event.dpad_released` | 0x10015 | Any direction of the cross was let go. | the buttons that were let go |
| <a id="event-left_released"></a>`event.left_released` | 0x10018 | Left on the cross was let go. | as above |
| <a id="event-right_released"></a>`event.right_released` | 0x10019 | Right on the cross was let go. | as above |
| <a id="event-up_released"></a>`event.up_released` | 0x1001A | Up on the cross was let go. | as above |
| <a id="event-down_released"></a>`event.down_released` | 0x1001B | Down on the cross was let go. | as above |
| <a id="event-square_released"></a>`event.square_released` | 0x1001C | Square was let go. | as above |
| <a id="event-triangle_released"></a>`event.triangle_released` | 0x1001D | Triangle was let go. | as above |
| <a id="event-circle_released"></a>`event.circle_released` | 0x1001E | Circle was let go. | as above |
| <a id="event-cross_released"></a>`event.cross_released` | 0x1001F | Cross was let go. | as above |
| <a id="event-select_released"></a>`event.select_released` | 0x10020 | Select was let go. | as above |
| <a id="event-start_released"></a>`event.start_released` | 0x10021 | Start was let go. | as above |
| <a id="event-l1_released"></a>`event.l1_released` | 0x10022 | L1 was let go. | as above |
| <a id="event-l2_released"></a>`event.l2_released` | 0x10023 | L2 was let go. | as above |
| <a id="event-r1_released"></a>`event.r1_released` | 0x10024 | R1 was let go. | as above |
| <a id="event-r2_released"></a>`event.r2_released` | 0x10025 | R2 was let go. | as above |

## Fields

`self.health` reads a field and `self.health = 100` writes it. A name that does not exist is an error, but a name another kind of object has reads as 0.

**Types.** *int* has 32 bits. *short* goes from -32768 to 32767, *byte* from 0 to 255; what does not fit is cut off. *vector* is three fields with `_x`, `_y`, `_z` behind the name: `pos` is `pos_x`, `pos_y`, `pos_z`. *list of n* is n fields from `_0` on. *object* is an object or 0. *text* is a name of up to 8 letters.

**Write.** *yes*: meant to be set by scripts. *no*: the game sets it, and a script only reads it. The game does not stop you there, but what you write is lost in the next frame or breaks something. Only a *text* cannot be written at all.

<a id="f-every"></a>

### Every object

All kinds of objects have these. A model has only `self`.

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-self"></a>`self` | object | no | The object itself. |
| <a id="actor-first_script"></a>`first_script` | int | no | Internal: list of the scripts that run on it. |
| <a id="actor-first_trigger"></a>`first_trigger` | int | no | Internal: list of its triggers. |
| <a id="actor-first_message"></a>`first_message` | int | no | Internal: list of the messages it has not taken yet. 0 when there is none. |

<a id="f-actor"></a>

### Actor

Everything that stands or moves: the player, enemies, babes, pickups, doors, shots, the camera.

#### Place, direction, size

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-pos"></a>`pos` | vector | yes | Where it is. y grows downwards. Of an attached actor: relative to the one it hangs on. |
| <a id="actor-rot"></a>`rot` | vector of short | yes | Pitch (x), yaw (y), roll (z). 4096 is a full turn. A positive pitch looks up. |
| <a id="actor-scale"></a>`scale` | vector of short | yes | Size along each axis, 4096 is 1.0. |
| <a id="actor-home_pos"></a>`home_pos` | vector | yes | Where it was placed, the point to come back to. y is 1234567890 while it is not set. |
| <a id="actor-hidden"></a>`hidden` | short | yes | 1 = not drawn. It still collides. |

#### Movement

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-vel"></a>`vel` | vector | yes | Velocity in units per frame. [`move_and_collide`](#move_and_collide) or the senses turn it into movement. |
| <a id="actor-local_vel"></a>`local_vel` | vector of short | yes | Velocity in the actor's own directions: z is forward. Is added to the movement in every frame. |
| <a id="actor-forward_speed"></a>`forward_speed` | short | yes | Speed forward, added to [`vel`](#actor-vel) in every frame. |
| <a id="actor-gravity"></a>`gravity` | short | yes | Added to the velocity in y in every frame, until 200 are reached. |
| <a id="actor-drag"></a>`drag` | vector | yes | What is kept of the velocity per frame, 4096 is all. |
| <a id="actor-move_speed"></a>`move_speed` | int | yes | How fast it walks. The steps of the animation are made longer or shorter to fit. For [`play_anim_frames`](#play_anim_frames) the usual speed value, 256. |
| <a id="actor-prev_pos"></a>`prev_pos` | vector | no | Where it was before the movement of this frame. |
| <a id="actor-moved"></a>`moved` | vector | no | How far it really came in the last frame. |
| <a id="actor-ceiling_bounce"></a>`ceiling_bounce` | short | yes | How much of the speed in y is left when it hits the ceiling or stands on a floor. *Not certain.* |

#### Collision

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-width"></a>`width` | short | yes | Half the width of the collision box. |
| <a id="actor-height"></a>`height` | short | yes | Height of the collision box. |
| <a id="actor-depth"></a>`depth` | short | yes | Half the depth of the collision box. |
| <a id="actor-bottom_offset"></a>`bottom_offset` | short | yes | From the position down to the feet. |
| <a id="actor-radius"></a>`radius` | short | yes | Radius of a ball around the actor: for drawing and tests of distance. |
| <a id="actor-collision_kind"></a>`collision_kind` | int | yes | What it is for others. Bits: 1 player, 2 enemy, 4 shot of the player, 8 shot of an enemy, 0x10 dead, 0x20 pickup, 0x40 hazard, 0x80 babe, 0x100 device, 0x200 blast, 0x400 solid thing, 0x800 target, 0x4000 mine. 0 = nobody notices it. |
| <a id="actor-collision_mask"></a>`collision_mask` | int | yes | What it collides with, by the [bits of the collision mask](#t-movement). |
| <a id="actor-contact_flags"></a>`contact_flags` | int | no | What it touches in this frame. Bits: 1 an actor, 2 something deadly, 8 it is pushed, 0x400 it stands on a floor, 0x800 something before it, 0x7000 something at its sides, 0xA0 it is crushed. |
| <a id="actor-ground_actor"></a>`ground_actor` | object | no | The actor it stands on. |
| <a id="actor-wall_actor"></a>`wall_actor` | object | no | The actor it runs into. |
| <a id="actor-ledge_actor"></a>`ledge_actor` | object | no | The actor whose edge it could hang on. |
| <a id="actor-platform"></a>`platform` | object | no | The actor that carries it, as of the last frame. |
| <a id="actor-ignore_platform"></a>`ignore_platform` | short | yes | 1 = nothing carries it along. |
| <a id="actor-no_object_collision"></a>`no_object_collision` | short | yes | 1 = goes through the polygons of other actors. |
| <a id="actor-collision_interval"></a>`collision_interval` | int | yes | Tests its collision only in every n-th frame. Saves time for things that hardly move. |
| <a id="actor-floor_y"></a>`floor_y` | int | no | Height of the floor below it. |
| <a id="actor-floor_found"></a>`floor_found` | int | no | 1 = there is a floor below it. |
| <a id="actor-water_y"></a>`water_y` | int | no | Height of the water where it is, 0xFFFFFF without water. |

#### Life

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-health"></a>`health` | short | yes | 0 or less is dead. The player has at most 6000, or 8000 after the upgrade. [`damage_self`](#damage_self) raises the events, writing does not. |
| <a id="actor-damage"></a>`damage` | short | yes | What someone loses who touches it. |
| <a id="actor-flags"></a>`flags` | int | yes | Bits: 1 weak shots bounce off, 2 no freezing and no burning to ashes, 0x20 dying or leaving, 0x40 outside of the level, 0x80 no shot into the head, 0x200 speaks, 0x400 has a sound of its own when hit, 0x800 fire does nothing, 0x1000 is a shot, 0x2000 comes back from death, 0x4000 a nuke only tells it, 0x8000 guns of enemies fail near it, 0x20000 a nuke does nothing. 0xC counts misses. |
| <a id="actor-being_removed"></a>`being_removed` | short | no | 1 = it is about to go. Leave it alone. |
| <a id="actor-shooter"></a>`shooter` | object | no | Of a shot: who fired it. |
| <a id="actor-shot_code"></a>`shot_code` | int | yes | Of a shot: weapon in the lowest byte, then its power, its level, and the stream of flames; or a colour in the upper three. Free for scripts of other actors. |
| <a id="actor-shot_parameter"></a>`shot_parameter` | int | yes | What it gives to the shots it fires: the player's weapon. |

#### Free for scripts

Keep here what your script has to know after a wait. The first four numbers and the parameters are filled from what the editor shows for a placed actor.

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-script_int_a"></a>`script_int_a` | int | yes | Free. From the placement. |
| <a id="actor-script_int_b"></a>`script_int_b` | int | yes | Free. From the placement. Of a shot: how long it lives. |
| <a id="actor-script_int_c"></a>`script_int_c` | int | yes | Free. From the placement. |
| <a id="actor-script_int_d"></a>`script_int_d` | int | yes | Free. From the placement. Of a shot: its speed. |
| <a id="actor-param_a"></a>`param_a` | int | yes | Free. From the placement. |
| <a id="actor-param_b"></a>`param_b` | int | yes | Free. From the placement. |
| <a id="actor-param_c"></a>`param_c` | int | yes | Free. From the placement. Of a babe: her number. |
| <a id="actor-script_int_e"></a>`script_int_e` | int | yes | Free. |
| <a id="actor-script_int_f"></a>`script_int_f` | int | yes | Free. |
| <a id="actor-script_int_g"></a>`script_int_g` | int | yes | Free. |
| <a id="actor-script_short_a"></a>`script_short_a` | short | yes | Free, small. Of the player: a clock of his state. Of the camera: its [mode](#t-camera). |
| <a id="actor-script_short_b"></a>`script_short_b` | short | yes | Free, small. Of the jetpack: the fuel. |
| <a id="actor-script_short_c"></a>`script_short_c` | short | yes | Free, small. |
| <a id="actor-script_short_d"></a>`script_short_d` | short | yes | Free, small. |
| <a id="actor-extra_param"></a>`extra_param` | short | yes | Free, small. From the placement. |
| <a id="actor-object_a"></a>`object_a` | object | yes | Free, for an object. Of a shot: its target. |
| <a id="actor-object_b"></a>`object_b` | object | yes | Free, for an object. |
| <a id="actor-object_c"></a>`object_c` | object | yes | Free, for an object. |
| <a id="actor-vector_a"></a>`vector_a` | vector | yes | Free, a vector. Result of [`rotate_offset`](#rotate_offset). |
| <a id="actor-vector_b"></a>`vector_b` | vector | yes | Free, a vector. |
| <a id="actor-vector_c"></a>`vector_c` | vector | yes | Free, a vector. |
| <a id="actor-vector_d"></a>`vector_d` | vector | yes | Free, a vector. |
| <a id="actor-work_vector"></a>`work_vector` | vector | yes | Free, a vector. [`rotate_vector`](#rotate_vector) turns it when it gets no other. |
| <a id="actor-script_value_194"></a>`script_value_194` | int | yes | Free. 50000000 at first. |

#### Placement and level

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-level"></a>`level` | object | no | The level it belongs to: `self.level.flags_12`. |
| <a id="actor-level_flag"></a>`level_flag` | short | yes | Number of a level flag from the placement. What for is up to the script. |
| <a id="actor-removed_flag"></a>`removed_flag` | short | yes | Number of the level flag that is set when it is removed for good. 0 = none. |
| <a id="actor-required_flag"></a>`required_flag` | short | yes | Number of the level flag that must be 1, or it is not there. 0 = always there. |
| <a id="actor-placement"></a>`placement` | int | no | Its place in the list of what stands in the level, counted from 1. 0 = a script made it. |
| <a id="actor-waypoint_ids"></a>`waypoint_ids` | list of 8 byte | yes | Its way: the points of up to 8 steps, `waypoint_ids_0` to `_7`. See [Waypoints](#t-waypoints). |
| <a id="actor-waypoint_actions"></a>`waypoint_actions` | list of 8 byte | yes | Its way: what to do at each step, `waypoint_actions_0` to `_7`. 252, 253 and 254 mean something special to the game's walking scripts. |
| <a id="actor-message_kind"></a>`message_kind` | int | yes | Four letters that name its party for [`broadcast_message`](#broadcast_message): `self.message_kind = "COPS"`. |

#### Family

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-creator"></a>`creator` | object | yes | Who made it with [`spawn_actor`](#spawn_actor). Of the camera: whom it follows. |
| <a id="actor-parent"></a>`parent` | object | no | The actor it hangs on, 0 = none. |
| <a id="actor-first_child"></a>`first_child` | object | no | The first actor that hangs on it. |
| <a id="actor-next_sibling"></a>`next_sibling` | object | no | The next one that hangs on the same actor. |
| <a id="actor-group"></a>`group` | object | no | Its group, set by [`join_group`](#join_group). |
| <a id="actor-next_in_group"></a>`next_in_group` | object | no | The next member of the group. |
| <a id="actor-next_actor"></a>`next_actor` | object | no | The next one of all actors: with [`all_actors`](#game-all_actors) a loop over all. |
| <a id="actor-gun"></a>`gun` | object | yes | The actor in its hand, set by [`attach_to_bone`](#attach_to_bone). |
| <a id="actor-jetpack"></a>`jetpack` | object | yes | The actor on its back, set by [`attach_to_bone`](#attach_to_bone). |
| <a id="actor-mount"></a>`mount` | object | yes | Of the player: what he rides, or the babe he carries. |
| <a id="actor-tagged_objects"></a>`tagged_objects` | object | no | The first part of its model that has a script of its own. |

#### Senses

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-sense_flags"></a>`sense_flags` | int | yes | Which senses work, by the [bits of the sense flags](#t-senses). Better change them with [`set_sense_flags`](#set_sense_flags). |
| <a id="actor-sense_results"></a>`sense_results` | int | no | What the senses found: the same bits for yes, times 256 for no. |
| <a id="actor-player_distance_squared"></a>`player_distance_squared` | int | no | Square of the distance to the nearest player. |
| <a id="actor-camera_distance_squared"></a>`camera_distance_squared` | int | no | Square of the distance to the nearest camera. |
| <a id="actor-turn_target"></a>`turn_target` | int | yes | What it turns to: 0 = the point below, 1 = the angles below, else an actor. The commands `turn_to_...` set it. |
| <a id="actor-turn_point"></a>`turn_point` | vector | yes | The point, or pitch and yaw, or a place beside the target actor. |
| <a id="actor-turn_divisor"></a>`turn_divisor` | int | yes | How slowly it turns, 0 means 8. |
| <a id="actor-look_bone"></a>`look_bone` | int | yes | The bone that looks, usually the head. -1 = none. |
| <a id="actor-look_target"></a>`look_target` | int | yes | What that bone looks at, as [`turn_target`](#actor-turn_target). |
| <a id="actor-look_point"></a>`look_point` | vector | yes | The same as [`turn_point`](#actor-turn_point) for looking. |
| <a id="actor-look_divisor"></a>`look_divisor` | int | yes | How slowly the bone turns. |
| <a id="actor-look_rot"></a>`look_rot` | vector of short | yes | How far the bone is turned. |
| <a id="actor-look_height_offset"></a>`look_height_offset` | short | yes | Height of the eyes above the position. |
| <a id="actor-second_look_bone"></a>`second_look_bone` | int | yes | A second bone that looks. -1 = none. |
| <a id="actor-second_look_target"></a>`second_look_target` | int | yes | What the second one looks at. |
| <a id="actor-second_look_point"></a>`second_look_point` | vector | yes | Point or angles for the second one. |
| <a id="actor-second_look_divisor"></a>`second_look_divisor` | int | yes | How slowly the second one turns. |
| <a id="actor-second_look_rot"></a>`second_look_rot` | vector of short | yes | How far the second one is turned. |
| <a id="actor-view_pitch_offset"></a>`view_pitch_offset` | int | yes | Added to the pitch when it looks for the player: it looks higher or lower than its body. |
| <a id="actor-sight_range_squared_bonus"></a>`sight_range_squared_bonus` | int | yes | Added to the square of how far it sees. |
| <a id="actor-near_range_squared_bonus"></a>`near_range_squared_bonus` | int | yes | Added to the square of what is near. |

#### Animation

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-anim_id"></a>`anim_id` | int | no | The animation that plays, -1 = none. Change it with [`set_anim`](#set_anim). |
| <a id="actor-anim_status"></a>`anim_status` | int | yes | -1 just set, 0 blending in, 1 started, 2 playing, 3 finished. |
| <a id="actor-anim_frame"></a>`anim_frame` | int | yes | The present frame, times 256. |
| <a id="actor-anim_next_frame"></a>`anim_next_frame` | int | no | The frame it goes over into, times 256. |
| <a id="actor-anim_running"></a>`anim_running` | short | yes | 0 = the animation stands still. |
| <a id="actor-anim_once"></a>`anim_once` | short | yes | 1 = holds the last frame instead of beginning again. |
| <a id="actor-no_frame_blend"></a>`no_frame_blend` | short | yes | 1 = jumps from frame to frame, without a smooth transition. |
| <a id="actor-vertical_root_motion"></a>`vertical_root_motion` | int | yes | 1 = the animation also moves the actor up and down. |
| <a id="actor-upper_body_bone_limit"></a>`upper_body_bone_limit` | int | yes | Bones below this number follow the upper animation. 0 = it has none. |
| <a id="actor-upper_anim_id"></a>`upper_anim_id` | int | yes | The animation of the upper body. |
| <a id="actor-upper_anim_status"></a>`upper_anim_status` | int | yes | As [`anim_status`](#actor-anim_status), for the upper body. |
| <a id="actor-upper_anim_frame"></a>`upper_anim_frame` | int | yes | As [`anim_frame`](#actor-anim_frame), for the upper body. |
| <a id="actor-upper_anim_next_frame"></a>`upper_anim_next_frame` | int | no | As [`anim_next_frame`](#actor-anim_next_frame), for the upper body. |
| <a id="actor-active_anim_set"></a>`active_anim_set` | int | no | Of the player: the set of animations in use, plus its number times 65536. See [The player](#t-player). |
| <a id="actor-requested_anim_set"></a>`requested_anim_set` | int | no | Of the player: the set that is asked for, -1 = none. |
| <a id="actor-anim_set_is_scripted"></a>`anim_set_is_scripted` | int | no | Of the player: 1 = a script is in charge of his animations. |
| <a id="actor-character_id"></a>`character_id` | int | yes | Number of its [character](#t-characters), -1 = none. |
| <a id="actor-torso_bone"></a>`torso_bone` | int | yes | The bone that [`torso_rot`](#actor-torso_rot) turns, -1 = none. |
| <a id="actor-torso_rot"></a>`torso_rot` | vector of short | yes | Extra turn of the upper body. |
| <a id="actor-scaled_bone"></a>`scaled_bone` | int | yes | A bone that is drawn larger or smaller. |
| <a id="actor-bone_scale"></a>`bone_scale` | vector of short | yes | Size of that bone, 4096 is 1.0. 0 makes it disappear with all that hangs on it. |
| <a id="actor-gun_bone"></a>`gun_bone` | int | yes | The bone that carries the gun, plus 1. The shots leave there too. 0 = none. |
| <a id="actor-jetpack_bone"></a>`jetpack_bone` | int | yes | The bone that carries the jetpack, plus 1. |

#### Appearance

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-model"></a>`model` | object | no | Its model: `self.model.name`. |
| <a id="actor-skin_model"></a>`skin_model` | object | no | Whose shape it has taken, set by [`set_skin_model`](#set_skin_model). |
| <a id="actor-tint_color"></a>`tint_color` | int | yes | Colour that is multiplied: red + green * 256 + blue * 65536, 0x808080 is neutral. Plus 0x2000000 for translucent. [`set_tint`](#set_tint) sets it. |
| <a id="actor-light_color"></a>`light_color` | list of 3 byte | yes | Colour of its light, `light_color_0` red, `_1` green, `_2` blue. 128 is neutral. |
| <a id="actor-light_dir"></a>`light_dir` | vector of short | yes | Direction of its own light. |
| <a id="actor-shadow"></a>`shadow` | int | yes | Its shadow: a billboard, 0 = none, 0x29A = wanted. |
| <a id="actor-shadow_size"></a>`shadow_size` | int | yes | Size of the shadow. |
| <a id="actor-billboards"></a>`billboards` | int | yes | Up to four billboards, one handle per byte. They go away with the actor. |
| <a id="actor-clip_top_y"></a>`clip_top_y` | int | yes | Only what is between this height and the next is drawn: for beaming. Both the same = off (all of it is drawn). |
| <a id="actor-clip_bottom_y"></a>`clip_bottom_y` | int | yes | The lower end of that range. |
| <a id="actor-clip_at_height"></a>`clip_at_height` | short | yes | 1 = cut off at [`clip_height`](#actor-clip_height). *Not certain.* |
| <a id="actor-clip_height"></a>`clip_height` | int | yes | Where it is cut off. |
| <a id="actor-draw_depth_offset"></a>`draw_depth_offset` | int | yes | Draws it before or behind what is at the same place. *Not certain.* |
| <a id="actor-screen_space"></a>`screen_space` | short | yes | 1 = stands in front of the camera and does not move with the world. |
| <a id="actor-rotation_order_xyz"></a>`rotation_order_xyz` | short | yes | 1 = the three angles are applied in another order. |
| <a id="actor-tint_active"></a>`tint_active` | short | yes | 1 = the colour of [`set_vertex_tint`](#set_vertex_tint) is on. |
| <a id="actor-vertex_tint"></a>`vertex_tint` | vector of short | yes | That colour: x red, y green, z blue. |
| <a id="actor-vertex_tint_blend"></a>`vertex_tint_blend` | short | yes | 1 = with that colour it is translucent. |
| <a id="actor-vertex_tint_amount"></a>`vertex_tint_amount` | int | yes | How much of that colour, 0 to 256. |
| <a id="actor-on_screen"></a>`on_screen` | short | no | Not 0 = it was drawn in the last frame. |
| <a id="actor-not_drawn"></a>`not_drawn` | short | no | 1 = it is not drawn in this frame, for whatever reason. |
| <a id="actor-beam_step"></a>`beam_step` | vector | yes | Of a shot: one piece of the drawn bolt. |
| <a id="actor-step_surface"></a>`step_surface` | short | no | The ground of its last step, for the sound. -1 = the usual one. |
| <a id="actor-face_texture_a"></a>`face_texture_a` | short | yes | Where on the picture its mouth and eyes are while it speaks and blinks. *Not certain.* |
| <a id="actor-face_texture_b"></a>`face_texture_b` | short | yes | See `face_texture_a`. *Not certain.* |
| <a id="actor-face_texture_c"></a>`face_texture_c` | short | yes | See `face_texture_a`. *Not certain.* |
| <a id="actor-face_texture_d"></a>`face_texture_d` | short | yes | See `face_texture_a`. *Not certain.* |

#### Inner workings

The game keeps its own notes here. A script has no use for them, and changing them can break the actor.

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="actor-prev_sibling"></a>`prev_sibling` | object | no | List of the attached actors. |
| <a id="actor-prev_actor"></a>`prev_actor` | object | no | List of all actors. |
| <a id="actor-prev_in_group"></a>`prev_in_group` | object | no | List of the group. |
| <a id="actor-update_kind"></a>`update_kind` | int | no | Which routine of the game works for the actor in every frame. |
| <a id="actor-ground_triangle"></a>`ground_triangle` | int | no | The polygon under its feet. |
| <a id="actor-wall_triangle"></a>`wall_triangle` | int | no | The polygon it runs into. |
| <a id="actor-ledge_triangle"></a>`ledge_triangle` | int | no | The polygon it could hang on. |
| <a id="actor-floor_triangle"></a>`floor_triangle` | int | no | The polygon below it. |
| <a id="actor-ground_cell_x"></a>`ground_cell_x` | short | no | Where that polygon is in the grid of the level. |
| <a id="actor-ground_cell_z"></a>`ground_cell_z` | short | no | The same. |
| <a id="actor-wall_cell_x"></a>`wall_cell_x` | short | no | The same for the wall. |
| <a id="actor-wall_cell_z"></a>`wall_cell_z` | short | no | The same for the wall. |
| <a id="actor-ledge_cell_x"></a>`ledge_cell_x` | short | no | The same for the ledge. |
| <a id="actor-ledge_cell_z"></a>`ledge_cell_z` | short | no | The same for the ledge. |
| <a id="actor-ground_level"></a>`ground_level` | object | no | The level of the ground. |
| <a id="actor-wall_level"></a>`wall_level` | object | no | The level of the wall. |
| <a id="actor-ledge_level"></a>`ledge_level` | object | no | The level of the ledge. |
| <a id="actor-collision_wait"></a>`collision_wait` | int | no | Frames until the next full test of collision. |
| <a id="actor-last_checked_pos"></a>`last_checked_pos` | vector | no | Where the last test was. |
| <a id="actor-previous_checked_pos"></a>`previous_checked_pos` | vector | no | Where the test before was. |
| <a id="actor-prev_camera_distance_squared"></a>`prev_camera_distance_squared` | int | no | [`camera_distance_squared`](#actor-camera_distance_squared) of the frame before. |
| <a id="actor-platform_pos"></a>`platform_pos` | vector | no | Where the platform was. |
| <a id="actor-platform_offset"></a>`platform_offset` | vector of short | no | Where the actor stands on it. |
| <a id="actor-platform_rot"></a>`platform_rot` | vector of short | no | How the platform was turned. |
| <a id="actor-root_bone"></a>`root_bone` | int | no | The bone that makes the steps of the animation. |
| <a id="actor-root_motion"></a>`root_motion` | vector | no | The step of this frame. |
| <a id="actor-prev_root_pos"></a>`prev_root_pos` | vector | no | The bone's place in the last frame. |
| <a id="actor-prev_root_pitch"></a>`prev_root_pitch` | int | no | The bone's pitch in the last frame. |
| <a id="actor-prev_root_yaw"></a>`prev_root_yaw` | int | no | The bone's yaw in the last frame. |
| <a id="actor-upper_anim_set"></a>`upper_anim_set` | int | no | The set of the upper animation. *Not certain.* |
| <a id="actor-anim_set_slot"></a>`anim_set_slot` | int | no | The place of the set in memory. *Not certain.* |
| <a id="actor-upper_character_id"></a>`upper_character_id` | int | no | The character whose animations the upper body uses. *Not certain.* |
| <a id="actor-has_own_matrix"></a>`has_own_matrix` | short | no | It hangs on a bone. *Not certain.* |
| <a id="actor-new_flags"></a>`new_flags` | short | no | Set while it is new: not drawn yet, no last position yet. |
| <a id="actor-removal_counter"></a>`removal_counter` | int | no | Counts the frames of its removal. |
| <a id="actor-angular_vel"></a>`angular_vel` | vector of short | no | Not used by the port. |
| <a id="actor-drag_w"></a>`drag_w` | int | no | Not used by the port. |
| <a id="actor-extra_bone"></a>`extra_bone` | int | no | Not used by the port. |
| <a id="actor-extra_bone_rot"></a>`extra_bone_rot` | vector of short | no | Not used by the port. |
| <a id="actor-unknown_474"></a>`unknown_474` | short | no | Not used by the port. *Not certain.* |

<a id="f-taggedobject"></a>

### Part of a level or model (TAGGED)

What `self` is in a script of the kind `TAGGED`. The commands for it are in [Parts of a level](#t-surfaces).

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="taggedobject-id"></a>`id` | int | no | Its number. Objects of the same name and another number are separate. The game's scripts use it as a parameter, for example as the number of a flag. |
| <a id="taggedobject-tag"></a>`tag` | int | no | Number of its name in the level or model, from 1. |
| <a id="taggedobject-polygon_count"></a>`polygon_count` | int | no | How many polygons it has. |
| <a id="taggedobject-pos"></a>`pos` | vector | no | Place of its first corner. |
| <a id="taggedobject-level"></a>`level` | object | no | The level it belongs to. |
| <a id="taggedobject-actor"></a>`actor` | object | no | The actor whose model it is a part of. 0 = part of the level. |
| <a id="taggedobject-active"></a>`active` | int | yes | 1 = awake. Write 0 when there is nothing to do for now: when its piece of the level is loaded again it becomes 1, and the object gets the message 2. |
| <a id="taggedobject-script_int_a"></a>`script_int_a` | int | yes | Free for scripts. |
| <a id="taggedobject-script_int_b"></a>`script_int_b` | int | yes | Free for scripts. |
| <a id="taggedobject-script_int_c"></a>`script_int_c` | int | yes | Free for scripts. |
| <a id="taggedobject-script_int_d"></a>`script_int_d` | int | yes | Free for scripts. |
| <a id="taggedobject-object_a"></a>`object_a` | object | yes | Free, for an object. Usually who touched it. |
| <a id="taggedobject-vector_a"></a>`vector_a` | vector | yes | Free, a vector. |
| <a id="taggedobject-vector_b"></a>`vector_b` | vector | yes | Free, a vector. |
| <a id="taggedobject-vector_c"></a>`vector_c` | vector | yes | Free, a vector. |
| <a id="taggedobject-vector_d"></a>`vector_d` | vector | yes | Free, a vector. |
| <a id="taggedobject-billboards"></a>`billboards` | int | yes | Up to four billboards that go away with it, one handle per byte. |
| <a id="taggedobject-billboards_2"></a>`billboards_2` | int | yes | Four more. |
| <a id="taggedobject-next"></a>`next` | object | no | List of all of them. |
| <a id="taggedobject-prev"></a>`prev` | object | no | List of all of them. |
| <a id="taggedobject-next_of_owner"></a>`next_of_owner` | object | no | The next one of the same actor. |
| <a id="taggedobject-prev_of_owner"></a>`prev_of_owner` | object | no | The one before. |
| <a id="taggedobject-cell"></a>`cell` | int | no | Internal: the cell of the level it was made for. |

<a id="f-level"></a>

### Level

What `self` is in a script of the kind `LEVEL`; for others `self.level` or `game.player_level`.

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="level-level_id"></a>`level_id` | int | no | Number of the level. |
| <a id="level-flags"></a>`flags` | list of 512 byte | yes | The level's flags, `flags_1` to `flags_511`. [`set_level_flag`](#set_level_flag) sets them. |
| <a id="level-shared_values"></a>`shared_values` | list of 128 short | yes | Numbers the level brings along, `shared_values_0` to `shared_values_127`. See [`get_level_value`](#get_level_value). |
| <a id="level-script_int_a"></a>`script_int_a` | int | yes | Free for scripts. |
| <a id="level-object_a"></a>`object_a` | object | yes | Free, for an object. |
| <a id="level-visible"></a>`visible` | int | yes | 0 = not drawn. |
| <a id="level-state"></a>`state` | int | no | 0 loading, 1 active, 2 going away. |
| <a id="level-enemy_count"></a>`enemy_count` | int | no | How many enemies the level has. |
| <a id="level-view_distance"></a>`view_distance` | int | yes | How far one sees in it, 3500 at first. |
| <a id="level-background_red"></a>`background_red` | int | yes | Colour of the background. |
| <a id="level-background_green"></a>`background_green` | int | yes | The same. |
| <a id="level-background_blue"></a>`background_blue` | int | yes | The same. |
| <a id="level-sky_id"></a>`sky_id` | int | yes | Its sky, as [`sky_id`](#game-sky_id). |
| <a id="level-start_pos"></a>`start_pos` | vector | yes | Where the player starts. |
| <a id="level-has_start"></a>`has_start` | int | no | 1 = a level of its own, 0 = a piece that connects others. |
| <a id="level-offset"></a>`offset` | vector | no | Where the level was moved to: place in the world = place in the file - offset. |
| <a id="level-next"></a>`next` | object | no | The next loaded level. |
| <a id="level-prev"></a>`prev` | object | no | The one before. |

#### Inner workings

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="level-stream_cursor"></a>`stream_cursor` | int | no | Which placed actor is looked at next. |
| <a id="level-serial"></a>`serial` | int | no | Number of this load. |
| <a id="level-load_frame"></a>`load_frame` | int | no | When it was loaded. |
| <a id="level-unload_frame"></a>`unload_frame` | int | no | When it was given up. |
| <a id="level-enemy_scan"></a>`enemy_scan` | int | no | Counts the living enemies. |

<a id="f-group"></a>

### Group (COMMON)

Actors that act together: a pack of animals, the guards of a hall. Actors join with [`join_group`](#join_group). A script of the kind `COMMON` runs on the group. When the last member goes, the group goes too.

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="group-name"></a>`name` | text | no | Its name. |
| <a id="group-number"></a>`number` | int | no | Its number. Groups with the same name and another number are separate. |
| <a id="group-first_member"></a>`first_member` | object | no | The first member. The next is in [`next_in_group`](#actor-next_in_group). |
| <a id="group-persistent"></a>`persistent` | short | yes | 1 = it stays when the last member goes, and gets [`event.killed`](#event-killed) instead. |
| <a id="group-object_a"></a>`object_a` | object | yes | Free, for an object. |
| <a id="group-object_b"></a>`object_b` | object | yes | Free, for an object. |
| <a id="group-object_c"></a>`object_c` | object | yes | Free, for an object. |
| <a id="group-script_int_a"></a>`script_int_a` | int | yes | Free for scripts. |
| <a id="group-script_int_b"></a>`script_int_b` | int | yes | Free for scripts. |
| <a id="group-next"></a>`next` | object | no | The next group. |
| <a id="group-prev"></a>`prev` | object | no | The one before. |

<a id="f-model"></a>

### Model

The model of an actor. It is shared by all actors that look like it.

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="model-name"></a>`name` | text | no | Its name, a text: `if self.model.name == "COP" then`. |
| <a id="model-unknown_40"></a>`unknown_40` | int | no | Number of its bones, 0 = it is stiff. The odd name is a leftover. |
| <a id="model-level"></a>`level` | object | no | The level it is a part of, 0 = it has a file of its own. |
| <a id="model-use_count"></a>`use_count` | short | no | How many actors have it. |
| <a id="model-last_used_time"></a>`last_used_time` | int | no | When the last one let go of it. |

<a id="f-game"></a>

### The game

There is one, `game`. It is the same for all players.

#### Time and state

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-frame"></a>`frame` | int | no | Frames since the level began, 30 a second. Counts in the pause too. |
| <a id="game-game_time"></a>`game_time` | int | no | Frames without the pauses. The clock to measure with. |
| <a id="game-paused"></a>`paused` | short | no | 1 = a menu is open. |
| <a id="game-level_id"></a>`level_id` | int | no | Number of the present level. |
| <a id="game-next_level"></a>`next_level` | int | yes | Where to go: number of the level + 64 * number of the start (0 to 2). -1 stay, -2 leave to the menu, -3 the game is won, -4 begin the level again. |
| <a id="game-level_ending"></a>`level_ending` | int | yes | 1 = the level is being left. The player cannot be hurt. |
| <a id="game-continues"></a>`continues` | int | yes | How often one may continue, 3 at first. |
| <a id="game-cheat_flags"></a>`cheat_flags` | int | yes | What the player has won or switched on. Bits: 1 small player, 4 the best shots, 0x40 always full charge, 0x80 more health, 0x100 no drowning, 0x2000 laser, 0x4000 disco, 0x8000 everything upside down. 0x400, 0x800 and 0x1000 are notes of the scripts for the start and the end of levels. |
| <a id="game-cheats_enabled"></a>`cheats_enabled` | int | yes | 1 = the original's cheats for its makers: flying with L2 + R2, open doors. |
| <a id="game-script_object"></a>`script_object` | object | yes | Free, for an object of scripts of the kind `GLOBAL`. *Not certain.* |
| <a id="game-reference_point"></a>`reference_point` | vector | yes | The point [`mark_reference_point`](#mark_reference_point) keeps. |
| <a id="game-title_state"></a>`title_state` | short | no | Which title or table is shown, 0 = none. |
| <a id="game-map_level"></a>`map_level` | short | yes | Number of the level + 1 while its map is open, 0 = closed. |

#### Counters

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-babes_saved"></a>`babes_saved` | short | no | Babes saved in this level. |
| <a id="game-babes_remaining"></a>`babes_remaining` | short | no | Babes left in this level. |
| <a id="game-enemies_killed"></a>`enemies_killed` | short | no | Enemies killed in this level. |
| <a id="game-enemies_remaining"></a>`enemies_remaining` | short | no | Enemies left in this level. |
| <a id="game-babe_states"></a>`babe_states` | list of 64 byte | yes | By the number of the babe, `babe_states_0` to `_63`: 1 = saved. Use [`set_babe_saved`](#set_babe_saved). |
| <a id="game-chicken_count"></a>`chicken_count` | short | yes | Chickens and eggs alive. Their scripts count them. |

#### All objects

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-all_actors"></a>`all_actors` | object | no | The first of all actors, the newest one. The next is in [`next_actor`](#actor-next_actor). |
| <a id="game-root_actors"></a>`root_actors` | object | no | The first actor that hangs on no other one. |
| <a id="game-groups"></a>`groups` | object | no | The first group. |

#### Light, fog, sky, water

A level sets these when it begins. What has a target moves there slowly: change the target.

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-draw_distance_target"></a>`draw_distance_target` | int | yes | How far one sees. |
| <a id="game-draw_distance"></a>`draw_distance` | int | yes | How far one sees now. |
| <a id="game-draw_distance_step"></a>`draw_distance_step` | int | yes | By how much it changes in a frame, 10 at first. |
| <a id="game-far_distance"></a>`far_distance` | int | no | Up to where the level is kept ready: the distance + 7000. |
| <a id="game-target_background_red"></a>`target_background_red` | int | yes | Colour of the fog and the background. |
| <a id="game-target_background_green"></a>`target_background_green` | int | yes | The same. |
| <a id="game-target_background_blue"></a>`target_background_blue` | int | yes | The same. |
| <a id="game-background_red"></a>`background_red` | short | yes | That colour now. |
| <a id="game-background_green"></a>`background_green` | short | yes | The same. |
| <a id="game-background_blue"></a>`background_blue` | short | yes | The same. |
| <a id="game-light1_dir"></a>`light1_dir` | vector of short | yes | Direction of the first light. |
| <a id="game-light1_color"></a>`light1_color` | list of 3 short | yes | Its colour, `light1_color_0` red, `_1` green, `_2` blue. |
| <a id="game-light2_dir"></a>`light2_dir` | vector of short | yes | Direction of the second light. |
| <a id="game-light2_color"></a>`light2_color` | list of 3 short | yes | Its colour. |
| <a id="game-sky_id"></a>`sky_id` | int | yes | The sky: 0 black, 1 to 3 SPORT1 to SPORT3, 4 DESERT, 5 SPIRE, 6 CITY. |
| <a id="game-sky_brightness_target"></a>`sky_brightness_target` | int | yes | Brightness of the sky, 0 to 128. |
| <a id="game-sky_brightness"></a>`sky_brightness` | int | yes | That brightness now. |
| <a id="game-sky_column_shift"></a>`sky_column_shift` | int | yes | Moves the sky sideways. |
| <a id="game-white_flash"></a>`white_flash` | short | yes | Darkens the whole picture, in spite of its name: 0 normal, 64 black. |
| <a id="game-shadows_enabled"></a>`shadows_enabled` | short | yes | 1 = actors have shadows. |
| <a id="game-water_enabled"></a>`water_enabled` | short | yes | 1 = the level has water. |
| <a id="game-water_red"></a>`water_red` | short | yes | Colour of the water. |
| <a id="game-water_green"></a>`water_green` | short | yes | The same. |
| <a id="game-water_blue"></a>`water_blue` | short | yes | The same. |
| <a id="game-water_semi_transparent"></a>`water_semi_transparent` | short | yes | 1 = one sees through the water. |
| <a id="game-water_blend_mode"></a>`water_blend_mode` | short | yes | How the water is mixed with what is behind it: 0 half and half, 1 added, 2 subtracted, 3 a quarter added. |
| <a id="game-water_anim_shift"></a>`water_anim_shift` | short | yes | How slowly the water moves: each step more is half as fast. |
| <a id="game-water_tint_red"></a>`water_tint_red` | short | yes | Colour over the picture under water. |
| <a id="game-water_tint_green"></a>`water_tint_green` | short | yes | The same. |
| <a id="game-water_tint_blue"></a>`water_tint_blue` | short | yes | The same. |
| <a id="game-water_tint_blend_mode"></a>`water_tint_blend_mode` | short | yes | How that colour is mixed, as [`water_blend_mode`](#game-water_blend_mode). |
| <a id="game-level_tag12"></a>`level_tag12` | short | yes | Height of the plane at the horizon. *Not certain.* |
| <a id="game-sky_param_a"></a>`sky_param_a` | int | yes | Limits which parts of the level are drawn. *Not certain.* |

#### Sound

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-hearing_range"></a>`hearing_range` | int | yes | Up to this distance a sound is at its full volume, 3800 at first. |
| <a id="game-danger_distance_min"></a>`danger_distance_min` | int | yes | Enemies nearer than this make the music wildest, 1800 at first. |
| <a id="game-danger_distance_max"></a>`danger_distance_max` | int | yes | Enemies farther away than this do not count, 11500 at first. |
| <a id="game-danger_enemy_count"></a>`danger_enemy_count` | int | yes | So many enemies are the greatest danger, 4 at first. |
| <a id="game-sound_update_disabled"></a>`sound_update_disabled` | int | yes | 1 = the music does not follow the danger. |

#### Loading levels

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-seamless_level_change"></a>`seamless_level_change` | int | yes | 1 = the next level is loaded beside the present one, without a break. |
| <a id="game-level_to_unload"></a>`level_to_unload` | int | yes | Number of the level to let go of, -1 = none. |
| <a id="game-level_change_ready"></a>`level_change_ready` | int | no | 1 = the next level is there. |
| <a id="game-keep_levels_loaded"></a>`keep_levels_loaded` | int | yes | 1 = the old level stays. |
| <a id="game-level_streaming_enabled"></a>`level_streaming_enabled` | int | yes | 1 = only what is near is kept ready. |
| <a id="game-actors_ignore_push"></a>`actors_ignore_push` | int | yes | 1 = the player is not held inside of the level: for scenes. |
| <a id="game-ignore_required_flags"></a>`ignore_required_flags` | int | yes | 1 = placed actors are there whatever their [`required_flag`](#actor-required_flag) says. |
| <a id="game-start_pos"></a>`start_pos` | vector | yes | The first start of the level, or the last checkpoint. |
| <a id="game-start_pos_1"></a>`start_pos_1` | vector | yes | The second start. |
| <a id="game-start_pos_2"></a>`start_pos_2` | vector | yes | The third start. |
| <a id="game-start_yaws"></a>`start_yaws` | list of 3 int | yes | Direction at the three starts, `start_yaws_0` to `_2`. |
| <a id="game-grid_start_pos"></a>`grid_start_pos` | vector | no | A start for levels that have none. |

#### Inner workings

Notes of the game, and switches of its makers that nothing in the port reads. The game's own scripts still set some.

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-current_character"></a>`current_character` | int | no | Which character [`begin_character`](#begin_character) has opened. |
| <a id="game-prev_sky_id"></a>`prev_sky_id` | int | no | The sky before. |
| <a id="game-blasto_nude"></a>`blasto_nude` | int | no | A reward that also changes the end of the game. |
| <a id="game-reloading"></a>`reloading` | int | no | Not 0 = a player is being set back. No script runs then. |
| <a id="game-spawn_all_test"></a>`spawn_all_test` | int | no | A test of the makers: starts scripts with the name SPNTEST. |
| <a id="game-draw_models_enabled"></a>`draw_models_enabled` | int | no | 0 = models are not drawn. |
| <a id="game-pickups_blocked"></a>`pickups_blocked` | short | no | One script of the game asks for it. *Not certain.* |
| <a id="game-scripts_blocked"></a>`scripts_blocked` | int | no | Scripts of the game ask for 0 before they start something. The port never sets it. *Not certain.* |
| <a id="game-unknown_120"></a>`unknown_120` | short | no | Not used by the port. *Not certain.* |
| <a id="game-unknown_128"></a>`unknown_128` | short | no | Not used by the port. Scripts of the game ask for it before sounds and effects. *Not certain.* |
| <a id="game-level_tag4"></a>`level_tag4` | int | no | Not used by the port. *Not certain.* |
| <a id="game-level_tag20"></a>`level_tag20` | short | no | A value of the level's file. *Not certain.* |
| <a id="game-level_tag21"></a>`level_tag21` | short | no | A value of the level's file. *Not certain.* |
| <a id="game-light3_dir"></a>`light3_dir` | vector of short | no | Direction of a third light. Not used by the port. |
| <a id="game-light3_color"></a>`light3_color` | list of 3 short | no | Its colour. Not used by the port. |
| <a id="game-sky_param_b"></a>`sky_param_b` | int | no | Not used by the port. *Not certain.* |
| <a id="game-water_wave_amplitude"></a>`water_wave_amplitude` | int | no | Not used by the port. *Not certain.* |
| <a id="game-model_clip_distance"></a>`model_clip_distance` | int | no | Not used by the port. |
| <a id="game-messages_suppressed"></a>`messages_suppressed` | short | no | Not used by the port. |
| <a id="game-error_flag"></a>`error_flag` | short | no | Not used by the port. |
| <a id="game-draw_level_enabled"></a>`draw_level_enabled` | int | no | Not used by the port. |
| <a id="game-draw_actors_flag"></a>`draw_actors_flag` | short | no | Not used by the port. |
| <a id="game-draw_static_models"></a>`draw_static_models` | short | no | Not used by the port. |
| <a id="game-always_draw_level"></a>`always_draw_level` | int | no | Not used by the port. |
| <a id="game-draw_all_cells"></a>`draw_all_cells` | int | no | Not used by the port. |
| <a id="game-debug_flags"></a>`debug_flags` | int | no | Not used by the port. |
| <a id="game-debug_88"></a>`debug_88` | int | no | Not used by the port. |
| <a id="game-debug_1b0"></a>`debug_1b0` | int | no | Not used by the port. |
| <a id="game-debug_1b4"></a>`debug_1b4` | int | no | Not used by the port. |
| <a id="game-debug_1b8"></a>`debug_1b8` | int | no | Not used by the port. |
| <a id="game-debug_1bc"></a>`debug_1bc` | int | no | Not used by the port. |
| <a id="game-debug_1dc"></a>`debug_1dc` | int | no | Not used by the port. |
| <a id="game-debug_22c"></a>`debug_22c` | int | no | Not used by the port. |
| <a id="game-debug_230"></a>`debug_230` | int | no | Not used by the port. |
| <a id="game-debug_244"></a>`debug_244` | int | no | Not used by the port. |
| <a id="game-debug_24c"></a>`debug_24c` | int | no | Not used by the port. |
| <a id="game-debug_250"></a>`debug_250` | int | no | Not used by the port. |
| <a id="game-debug_25c"></a>`debug_25c` | int | no | Not used by the port. |

<a id="f-player"></a>

### The player, as fields of the game

Each player has these for himself. A script reads and writes them with `game.` as well; then they are those of the player it is about: who touched, shot or used the object, or whose own script it is, else the nearest one.

#### The player

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-player"></a>`player` | object | no | Blasto's actor. |
| <a id="game-player_level"></a>`player_level` | object | no | The level he is in. |
| <a id="game-lives"></a>`lives` | short | yes | Lives, 5 at first. Below 0 the game is over. |
| <a id="game-air"></a>`air` | short | yes | Air under water, 2000 is full. |
| <a id="game-invulnerable"></a>`invulnerable` | short | yes | Nothing hurts him: 1 god mode or shield, 2 just after he came back. |
| <a id="game-invisible"></a>`invisible` | short | yes | 1 = enemies aim badly at him. |
| <a id="game-controls_locked"></a>`controls_locked` | int | yes | 1 = he cannot do anything: for scenes. Set it back to 0 yourself. |
| <a id="game-no_fall_damage"></a>`no_fall_damage` | int | yes | 1 = the next landing does not hurt, then it is 0 again. |
| <a id="game-movement_mode"></a>`movement_mode` | int | no | 0 on the ground, 2 wading, 3 jetpack, 4 under water, 5 hanging on a ledge. |
| <a id="game-max_speed"></a>`max_speed` | int | yes | How fast he can run or fly now: 281 on foot, 308 in water, with the jetpack or with a babe. |
| <a id="game-edge_guard_mode"></a>`edge_guard_mode` | int | yes | Keeps him from falling off edges: 0 never, 1 when he walks, 2 always. |
| <a id="game-edge_guard_disabled"></a>`edge_guard_disabled` | int | yes | 1 = not now. |
| <a id="game-controls_mirrored"></a>`controls_mirrored` | int | yes | 1 = left and right are swapped, in the picture too. |
| <a id="game-connected"></a>`connected` | int | no | 1 = this player takes part. |

#### Controls

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-buttons"></a>`buttons` | int | no | The buttons he holds, by the [bits of the buttons](#buttons). |
| <a id="game-prev_buttons"></a>`prev_buttons` | int | no | Those of the frame before. `game.buttons & ~game.prev_buttons` are the new ones. |
| <a id="game-left_stick_x"></a>`left_stick_x` | int | no | Left stick, -127 to 127. Right is positive. |
| <a id="game-left_stick_y"></a>`left_stick_y` | int | no | Up is positive. |
| <a id="game-right_stick_x"></a>`right_stick_x` | int | no | Right stick, the same. |
| <a id="game-right_stick_y"></a>`right_stick_y` | int | no | The same. |
| <a id="game-circle_when_locked"></a>`circle_when_locked` | int | no | Not used by the port. |

#### Camera

See [Camera](#t-camera).

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-camera"></a>`camera` | object | no | The camera, an actor. Its mode is in `game.camera.script_short_a`. |
| <a id="game-camera_pos"></a>`camera_pos` | vector | no | Where the eye is. |
| <a id="game-camera_rot"></a>`camera_rot` | vector of short | no | Where it looks. |
| <a id="game-camera_pitch"></a>`camera_pitch` | int | yes | Wanted place of the camera: angle up and down. |
| <a id="game-camera_yaw"></a>`camera_yaw` | int | yes | Wanted angle around the player, from behind him. |
| <a id="game-camera_height"></a>`camera_height` | int | yes | Wanted height above him, negative is up. |
| <a id="game-camera_distance"></a>`camera_distance` | int | yes | Wanted distance, negative is behind him. |
| <a id="game-default_camera_pitch"></a>`default_camera_pitch` | int | yes | What [`reset_camera_offsets`](#reset_camera_offsets) goes back to: 80 at first. |
| <a id="game-default_camera_yaw"></a>`default_camera_yaw` | int | yes | The same for the angle around: 0. |
| <a id="game-default_camera_height"></a>`default_camera_height` | int | yes | The same for the height: -1000. |
| <a id="game-default_camera_distance"></a>`default_camera_distance` | int | yes | The same for the distance: -1610. |
| <a id="game-camera_turn_speed"></a>`camera_turn_speed` | int | yes | How quickly it turns, 4096 is at once. 1024 at first. |
| <a id="game-camera_tilt_speed"></a>`camera_tilt_speed` | int | yes | How quickly it tilts, 3072 at first. |
| <a id="game-camera_follow_speed"></a>`camera_follow_speed` | int | yes | How quickly it follows, 1024 at first. |
| <a id="game-camera_offset_speed"></a>`camera_offset_speed` | int | yes | How quickly it takes a new place, 256 at first. |
| <a id="game-camera_use_target_yaw"></a>`camera_use_target_yaw` | int | yes | 1 = it begins behind the player. |
| <a id="game-camera_jitter_filter"></a>`camera_jitter_filter` | int | yes | Movements up to this size are ignored, 2 at first. |
| <a id="game-camera_above_water"></a>`camera_above_water` | int | yes | 1 = it does not dive with the player. |
| <a id="game-camera_under_water"></a>`camera_under_water` | short | no | 1 = it is under water. |
| <a id="game-camera_offset"></a>`camera_offset` | vector of short | no | The present place, relative to the player. |
| <a id="game-view_scale"></a>`view_scale` | vector | yes | Stretches the picture along each axis, 4096 is 1.0. |
| <a id="game-projection_distance"></a>`projection_distance` | int | yes | How narrow the view is: larger is a zoom. 0 = the usual 240. |
| <a id="game-water_tint_forced"></a>`water_tint_forced` | short | yes | 1 = the colour of the water lies over the picture, also on land. |
| <a id="game-water_tint_active"></a>`water_tint_active` | short | no | 1 = that colour is drawn in this frame. |

#### Inner workings

| Field | Type | Write | Meaning |
|---|---|---|---|
| <a id="game-safe_position_index"></a>`safe_position_index` | int | no | Which of the last safe places is the newest. See [`reset_safe_positions`](#reset_safe_positions). |
| <a id="game-safe_positions"></a>`safe_positions` | internal | no | Those places. Not readable in a useful way. |

## Buttons

What [`get_buttons`](#get_buttons), [`buttons`](#game-buttons) and the button events give is a sum of these. The names are those of the PlayStation; what they do is that of the usual controls, whatever keys the player has chosen.

| Bit | Button | Bit | Button |
|---|---|---|---|
| 0x1 | L2 | 0x100 | Select |
| 0x2 | R2 | 0x200 | left stick pressed |
| 0x4 | L1 | 0x400 | right stick pressed |
| 0x8 | R1 | 0x800 | Start |
| 0x10 | triangle | 0x1000 | up |
| 0x20 | circle | 0x2000 | right |
| 0x40 | cross | 0x4000 | down |
| 0x80 | square | 0x8000 | left |

## All commands by name

**A** [add_character_anim_sound](#add_character_anim_sound) · [add_character_animation](#add_character_animation) · [add_character_body_part](#add_character_body_part) · [add_cutscene_action](#add_cutscene_action) · [add_cutscene_end_marker](#add_cutscene_end_marker) · [add_cutscene_event](#add_cutscene_event) · [add_cutscene_negative_event](#add_cutscene_negative_event) · [add_cutscene_turn](#add_cutscene_turn) · [add_velocity_along](#add_velocity_along) · [allocate_shot_id](#allocate_shot_id) · [angle_from_point](#angle_from_point) · [angle_to](#angle_to) · [animate_liquid_surface](#animate_liquid_surface) · [apply_character_defaults](#apply_character_defaults) · [apply_pending_health](#apply_pending_health) · [approach](#approach) · [attach_shadow](#attach_shadow) · [attach_to_bone](#attach_to_bone)

**B** [begin_character](#begin_character) · [begin_cutscene_cues](#begin_cutscene_cues) · [blend_light_colors](#blend_light_colors) · [broadcast_message](#broadcast_message)

**C** [claim_shot_textures](#claim_shot_textures) · [claim_texture](#claim_texture) · [clear_level_flag](#clear_level_flag) · [clear_safe_positions](#clear_safe_positions) · [clear_sense_flags](#clear_sense_flags) · [clear_surface_level_flag](#clear_surface_level_flag) · [collect_powerup](#collect_powerup) · [copy_camera_transform](#copy_camera_transform) · [create_array](#create_array) · [create_billboard](#create_billboard) · [create_emitter](#create_emitter) · [create_shared_value](#create_shared_value) · [create_surface_shared_value](#create_surface_shared_value) · [create_vortex_sprite](#create_vortex_sprite)

**D** [damage_self](#damage_self) · [debug_print](#debug_print) · [debug_print_value](#debug_print_value) · [destroy_billboard](#destroy_billboard) · [destroy_billboards](#destroy_billboards) · [destroy_screen_sprite](#destroy_screen_sprite) · [detach_from_parent](#detach_from_parent) · [distance_squared_to_actor](#distance_squared_to_actor) · [distance_squared_to_player](#distance_squared_to_player) · [distance_squared_to_point](#distance_squared_to_point) · [distance_squared_to_waypoint](#distance_squared_to_waypoint) · [draw_babe_count](#draw_babe_count) · [draw_energy_ring](#draw_energy_ring) · [draw_glow_disc](#draw_glow_disc) · [draw_jet_flame](#draw_jet_flame) · [draw_jetpack_flames](#draw_jetpack_flames) · [draw_screen_color](#draw_screen_color) · [draw_steam_jet](#draw_steam_jet) · [draw_text](#draw_text) · [draw_weapon_banner](#draw_weapon_banner)

**E** [enable_sense_update](#enable_sense_update) · [end_cutscene_cues](#end_cutscene_cues) · [end_game_over](#end_game_over) · [exchange_character_anim_speed](#exchange_character_anim_speed) · [explode_shot](#explode_shot)

**F** [face_velocity](#face_velocity) · [fade_in_music](#fade_in_music) · [fade_out_music](#fade_out_music) · [fade_sound_volume](#fade_sound_volume) · [find_actor_by_model](#find_actor_by_model) · [find_actor_by_model_prefix](#find_actor_by_model_prefix) · [find_nearest_special_powerup](#find_nearest_special_powerup) · [find_next_waypoint_with_action](#find_next_waypoint_with_action) · [find_nuke_shot](#find_nuke_shot) · [find_shot_target](#find_shot_target) · [find_waypoint_with_action](#find_waypoint_with_action) · [fire_shot](#fire_shot) · [fire_shot_from_bone](#fire_shot_from_bone) · [fire_shot_from_bone_offset](#fire_shot_from_bone_offset) · [fire_shot_from_bone_point](#fire_shot_from_bone_point) · [free_array](#free_array) · [freeze_pose](#freeze_pose)

**G** [get_actor_flags](#get_actor_flags) · [get_ambient_sound_bank](#get_ambient_sound_bank) · [get_array](#get_array) · [get_attached_sound](#get_attached_sound) · [get_babe_count](#get_babe_count) · [get_babe_saved](#get_babe_saved) · [get_billboard_pos](#get_billboard_pos) · [get_billboard_size](#get_billboard_size) · [get_body_part_color](#get_body_part_color) · [get_buttons](#get_buttons) · [get_character_muzzle](#get_character_muzzle) · [get_character_weapon](#get_character_weapon) · [get_cutscene_actor](#get_cutscene_actor) · [get_enemy_sound_bank](#get_enemy_sound_bank) · [get_far_distance](#get_far_distance) · [get_game](#get_game) · [get_ground_height](#get_ground_height) · [get_last_anim_frame](#get_last_anim_frame) · [get_level_value](#get_level_value) · [get_loop_sound](#get_loop_sound) · [get_main_sound_bank](#get_main_sound_bank) · [get_mark_count_of_model](#get_mark_count_of_model) · [get_mark_of_model](#get_mark_of_model) · [get_model_number](#get_model_number) · [get_part_center](#get_part_center) · [get_part_color](#get_part_color) · [get_part_polygon_center](#get_part_polygon_center) · [get_part_polygon_normal](#get_part_polygon_normal) · [get_player_distance_squared](#get_player_distance_squared) · [get_player_x](#get_player_x) · [get_player_y](#get_player_y) · [get_player_yaw](#get_player_yaw) · [get_player_z](#get_player_z) · [get_self](#get_self) · [get_shared_value](#get_shared_value) · [get_shared_value_of_self](#get_shared_value_of_self) · [get_sound_pitch](#get_sound_pitch) · [get_sound_volume](#get_sound_volume) · [get_surface_shared_value](#get_surface_shared_value) · [get_surface_type](#get_surface_type) · [get_waypoint_id](#get_waypoint_id) · [get_waypoint_id_of](#get_waypoint_id_of) · [get_waypoint_value](#get_waypoint_value) · [get_waypoint_x](#get_waypoint_x) · [get_waypoint_y](#get_waypoint_y) · [get_waypoint_z](#get_waypoint_z)

**H** [hold_texture](#hold_texture) · [home_distance_squared_to_point](#home_distance_squared_to_point)

**I** [interpolate_vector](#interpolate_vector) · [is_billboard_ended](#is_billboard_ended) · [is_disc_busy](#is_disc_busy) · [is_model_named](#is_model_named) · [is_player_anim_set_loaded](#is_player_anim_set_loaded) · [is_player_firing](#is_player_firing) · [is_script_loaded](#is_script_loaded)

**J** [join_group](#join_group)

**K** [kill_player](#kill_player)

**L** [load_effect_textures](#load_effect_textures) · [load_level_sounds](#load_level_sounds) · [load_module_item](#load_module_item) · [load_powerup_weapon_textures](#load_powerup_weapon_textures) · [load_weapon_textures](#load_weapon_textures) · [local_to_world](#local_to_world) · [lock_player_anim_set](#lock_player_anim_set) · [look_at_player](#look_at_player) · [look_at_yaw](#look_at_yaw)

**M** [mark_reference_point](#mark_reference_point) · [move_and_collide](#move_and_collide) · [move_attached_sound](#move_attached_sound) · [move_to_mark_of_model](#move_to_mark_of_model) · [move_to_position](#move_to_position)

**N** [no_operation_109](#no_operation_109) · [no_operation_113](#no_operation_113) · [no_operation_114](#no_operation_114) · [no_operation_115](#no_operation_115) · [no_operation_442](#no_operation_442) · [no_operation_443](#no_operation_443) · [no_operation_444](#no_operation_444) · [no_operation_90](#no_operation_90)

**O** [on_event](#on_event) · [on_event_while_running](#on_event_while_running)

**P** [pause_script](#pause_script) · [pause_scripts](#pause_scripts) · [pause_triggers](#pause_triggers) · [place_vortex_sprite](#place_vortex_sprite) · [play_anim_frames](#play_anim_frames) · [play_ant_wizard_voice](#play_ant_wizard_voice) · [play_babe_comment](#play_babe_comment) · [play_babe_voice](#play_babe_voice) · [play_beam_grunt](#play_beam_grunt) · [play_crystal_boss_voice](#play_crystal_boss_voice) · [play_cutscene](#play_cutscene) · [play_enemy_voice](#play_enemy_voice) · [play_event_line](#play_event_line) · [play_first_teleport_line](#play_first_teleport_line) · [play_global_sound](#play_global_sound) · [play_music](#play_music) · [play_player_hurt_voice](#play_player_hurt_voice) · [play_sound](#play_sound) · [play_sound_at](#play_sound_at) · [play_sound_with_volume](#play_sound_with_volume) · [play_tiny_boss_voice](#play_tiny_boss_voice) · [pop_anim](#pop_anim) · [pop_turn_target](#pop_turn_target) · [push_anim](#push_anim) · [push_toward_point](#push_toward_point) · [push_turn_target](#push_turn_target)

**R** [raise_event](#raise_event) · [random](#random) · [receive_message](#receive_message) · [refill_player](#refill_player) · [release_camera](#release_camera) · [remove_actors_without_flag](#remove_actors_without_flag) · [remove_all_triggers](#remove_all_triggers) · [remove_self](#remove_self) · [remove_self_with_respawn](#remove_self_with_respawn) · [remove_special_weapon](#remove_special_weapon) · [remove_trigger](#remove_trigger) · [replace_sense_flags](#replace_sense_flags) · [request_game_exit](#request_game_exit) · [request_model](#request_model) · [reset_camera_offsets](#reset_camera_offsets) · [reset_camera_speeds](#reset_camera_speeds) · [reset_player_trail](#reset_player_trail) · [reset_safe_positions](#reset_safe_positions) · [restart_anim](#restart_anim) · [restore_model](#restore_model) · [resume_script](#resume_script) · [resume_scripts](#resume_scripts) · [resume_triggers](#resume_triggers) · [reveal_map_section](#reveal_map_section) · [ring_difference](#ring_difference) · [rotate_offset](#rotate_offset) · [rotate_vector](#rotate_vector)

**S** [save_game](#save_game) · [scroll_part_texture](#scroll_part_texture) · [second_look_at_player](#second_look_at_player) · [select_player_anim_set](#select_player_anim_set) · [send_message](#send_message) · [set_actor_flags](#set_actor_flags) · [set_anim](#set_anim) · [set_anim_now](#set_anim_now) · [set_array](#set_array) · [set_babe_saved](#set_babe_saved) · [set_billboard_color](#set_billboard_color) · [set_billboard_depth_bias](#set_billboard_depth_bias) · [set_billboard_hidden](#set_billboard_hidden) · [set_billboard_pos](#set_billboard_pos) · [set_billboard_size](#set_billboard_size) · [set_billboards_hidden](#set_billboards_hidden) · [set_body_size](#set_body_size) · [set_camera_offsets](#set_camera_offsets) · [set_camera_speeds](#set_camera_speeds) · [set_character_active_range](#set_character_active_range) · [set_character_anim_speed](#set_character_anim_speed) · [set_character_attack_frames](#set_character_attack_frames) · [set_character_blend_speed](#set_character_blend_speed) · [set_character_drag](#set_character_drag) · [set_character_gravity](#set_character_gravity) · [set_character_health](#set_character_health) · [set_character_shot_damage](#set_character_shot_damage) · [set_character_shot_spread](#set_character_shot_spread) · [set_character_size](#set_character_size) · [set_character_touch_damage](#set_character_touch_damage) · [set_character_touch_range](#set_character_touch_range) · [set_character_view_angle](#set_character_view_angle) · [set_character_view_range](#set_character_view_range) · [set_character_weapon](#set_character_weapon) · [set_cheat_flags](#set_cheat_flags) · [set_cutscene_actor](#set_cutscene_actor) · [set_drag](#set_drag) · [set_emitter_color](#set_emitter_color) · [set_emitter_frames_left](#set_emitter_frames_left) · [set_emitter_pos](#set_emitter_pos) · [set_epod_seen](#set_epod_seen) · [set_flag_800100ac](#set_flag_800100ac) · [set_gravity](#set_gravity) · [set_level_flag](#set_level_flag) · [set_level_visible](#set_level_visible) · [set_light_color](#set_light_color) · [set_look_bone](#set_look_bone) · [set_look_divisor](#set_look_divisor) · [set_loop_sound_pitch](#set_loop_sound_pitch) · [set_loop_sound_volume](#set_loop_sound_volume) · [set_music_variable](#set_music_variable) · [set_next_load_priority](#set_next_load_priority) · [set_part_color](#set_part_color) · [set_part_color_trail](#set_part_color_trail) · [set_part_solid](#set_part_solid) · [set_player_yaw](#set_player_yaw) · [set_respawn_delay](#set_respawn_delay) · [set_rumble](#set_rumble) · [set_script_name](#set_script_name) · [set_second_look_bone](#set_second_look_bone) · [set_sense_flags](#set_sense_flags) · [set_shared_value](#set_shared_value) · [set_shared_value_of_self](#set_shared_value_of_self) · [set_shots_muted](#set_shots_muted) · [set_skin_model](#set_skin_model) · [set_story_flag_once](#set_story_flag_once) · [set_surface_level_flag](#set_surface_level_flag) · [set_surface_shared_value](#set_surface_shared_value) · [set_tint](#set_tint) · [set_turn_divisor](#set_turn_divisor) · [set_vertex_tint](#set_vertex_tint) · [set_waypoint_id](#set_waypoint_id) · [shake_camera](#shake_camera) · [shatter_model](#shatter_model) · [show_air_bar](#show_air_bar) · [show_boss_health](#show_boss_health) · [show_lives](#show_lives) · [signal_parent_script](#signal_parent_script) · [signal_script](#signal_script) · [sine](#sine) · [slide_sound_pitch](#slide_sound_pitch) · [spawn](#spawn) · [spawn_actor](#spawn_actor) · [spawn_attached_actor](#spawn_attached_actor) · [spawn_child](#spawn_child) · [spawn_sibling](#spawn_sibling) · [start_attached_sound](#start_attached_sound) · [start_loop_sound](#start_loop_sound) · [start_music](#start_music) · [stop_all_loop_sounds](#stop_all_loop_sounds) · [stop_all_sound_voices](#stop_all_sound_voices) · [stop_attached_sound](#stop_attached_sound) · [stop_billboard_animation](#stop_billboard_animation) · [stop_loop_sound](#stop_loop_sound) · [stop_other_scripts](#stop_other_scripts) · [stop_parent](#stop_parent) · [stop_script](#stop_script) · [stop_sound](#stop_sound) · [swap](#swap)

**T** [take_over_camera](#take_over_camera) · [take_signal](#take_signal) · [test_cheat_flags](#test_cheat_flags) · [tint_model](#tint_model) · [transform_bone_point](#transform_bone_point) · [turn_angle_toward](#turn_angle_toward) · [turn_to_actor](#turn_to_actor) · [turn_to_home](#turn_to_home) · [turn_to_player](#turn_to_player) · [turn_to_point](#turn_to_point) · [turn_to_waypoint](#turn_to_waypoint) · [turn_to_yaw](#turn_to_yaw)

**U** [unload_module](#unload_module) · [unload_module_item](#unload_module_item) · [unload_unused_models](#unload_unused_models) · [unlock_player_anim_set](#unlock_player_anim_set) · [update_fan](#update_fan) · [update_shot_trail](#update_shot_trail) · [use_bonus_switch](#use_bonus_switch)

**V** [vector_to_angles](#vector_to_angles)

**W** [wait](#wait) · [wait_anim_finished](#wait_anim_finished) · [wait_anim_started](#wait_anim_started) · [wait_message](#wait_message) · [wait_near_waypoint](#wait_near_waypoint) · [wait_signal](#wait_signal) · [wait_use_anim_set](#wait_use_anim_set)
