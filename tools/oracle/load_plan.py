#!/usr/bin/env python3
"""Writes down when the original has what it loads from the disc, for runs of the port that wait for the same things.

    python3 tools/oracle/load_plan.py SPORT3 .tmp/reference/SPORT3/walk.txt 875 .tmp/reference/SPORT3/walk.loads
    python3 tools/oracle/load_plan.py SPORT3 a.input 875 a.loads --pokes a.pokes --trace a.jsonl

--pokes changes fields on the way, lines "tick set player.pos_x 100" (player, game, body) as the scripts of
tests/playthrough record them; --trace writes the state after every tick with all fields of every actor.

The port has a level at once; the original gets map cells and models over many ticks, and what the disc is slow with
appears later. A line of the plan is "tick phase what ...": the tick of the trace whose pass it is (0 = before the
first), the phase of World::tick at whose beginning it is there, and

    model NAME           a model can be used from now on by what stands in the level
    gone NAME            it was thrown away: it has to be loaded again
    place LEVEL INDEX NAME  an object of the level was loaded, and with that its placement (Actor::placement - 1) appears
    made NAME            it is in the list of models: a script that asks for it has it at once
    unmade NAME          it is not any more
    asked NAME           a model that a script asked for is there: event model_loaded
    level LEVEL          the file of a level that began beside the first one was read
    loaded LEVEL X Z     a cell of the map is in memory: floors, walls, water
    cell LEVEL X Z       it was made ready: the objects made of its polygons exist
    drawn LEVEL X Z      its textures are there too: what stands in it may appear
    nocell LEVEL X Z     it was thrown away
    busy                 the disc was at work while a player who was set back waited for it
    unsaid               something should be said, but the disc was at work
    bare N               the texture of particle emitter N was asked for and is not there yet
    unread ITEM          a script waits for the scripts of a module item, and they are not there yet
    late                 the map was to open and did not, as only every other picture lets it
    shut                 the map closed: the original looks at the buttons in every third picture there, not in every second
    wait                 no pass of the main loop: the original stood still in this tick and loaded
    mute                 there is no speech: a start at a way between two levels does not open its files
    open                 now they were opened, with the first main level

Holds nothing but names, numbers and times, but comes from the disc: it stays in .tmp/.
"""
import argparse
import pathlib
import re

from oracle import ROOT, Oracle, level_id

TEXTURES, PICTURE = 0x800CCC70, 0x800CDC18
ASSETS, ASSET_COUNT, SYMBOLS, MODELS = 0x801F7400, 0x800CDCEC, 0x801FC458, 0x800CCC74
FIRST_LEVEL = 0x800CDC6C
RELOADING, READS = 0x800CCD0C, 0x800CCE34
SPEECH_FILES = 0x801F5930
ITEM_NAME = 0x1F800028  # second argument of a script's command
MAP_LEVEL = 0x6E  # in the state of the game: not 0 while the map is open
READY = 2  # state of a model
UNPREPARED, USABLE, LOADED = 6, 4, {4, 6, 7, 8, 9}  # states of a cell
# The function that begins a stretch of the main loop, and the phase of the port after that stretch: what the disc
# brought in the stretch is there from that phase on.
PHASES = [("func_8003A5F0", "portals"), ("func_80058024", "placements"), ("func_80062E80", "animation"),
          ("func_8003F114", "effects"), ("func_8008B76C", "picture"), ("func_8006B7A0", "picture"),
          ("func_80058D3C", "levelchange")]


class Recorder:
    def __init__(self, oracle):
        self.o, self.lines, self.phase, self.ready, self.prepared, self.asked = oracle, [], "portals", set(), [], ""
        self.made, self.items, self.map_open = set(), {}, False
        self.cells, self.levels = {}, set()
        self.mute = oracle.u32(SPEECH_FILES) == 0
        if self.mute:
            self.lines.append("0 portals mute")
        for function, phase in PHASES:
            oracle.on_call(function, lambda _, p=phase: self.begin(p))
        oracle.on_call("func_8006A110", self.cell_prepared)
        oracle.on_call("func_80053F34", self.placed)
        oracle.on_call("func_80052DB4", self.request_done)
        oracle.on_call("func_80063528", self.event)
        oracle.on_call("func_8003AE68", self.waiting)
        oracle.on_call("func_800513F0", self.asked_for_speech)
        oracle.on_call("func_80083890", self.emitter_waits)
        oracle.on_call("func_80092DF0", self.map_opens)
        oracle.on_call("func_80051B88", self.item_asked)
        oracle.on_call("func_80066AF0", self.item_waited_for)

    def line(self, *what):
        self.lines.append(" ".join(str(w) for w in (self.o.ticks, self.phase, *what)))

    # What changed since the last look belongs to the phase that ran until now.
    def look(self):
        o = self.o
        now = set()
        for i in range(o.u32(ASSET_COUNT)):
            if o.u8(ASSETS + 12 * i + 9) == READY:
                now.add(o.string(ASSETS + 12 * i, 8))
        for name in sorted(self.ready - now):
            self.line("gone", name)
        for name in sorted(now - self.ready):
            self.line("model", name)
        self.ready = now
        made, model = set(), o.u32(MODELS)
        while model:
            made.add(o.string(model + 0x1C, 8))
            model = o.u32(model + 0x14)
        for name in sorted(self.made - made):
            self.line("unmade", name)
        for name in sorted(made - self.made):
            self.line("made", name)
        self.made = made
        before, self.cells = self.cells, {}
        level = o.u32(FIRST_LEVEL)
        while level:
            if o.s32(level + 0x84) == 1 and level not in self.levels and self.levels:
                self.line("level", o.s32(level + 0x78))
            if o.s32(level + 0x84) == 1:
                self.levels.add(level)
            elif o.s32(level + 0x84) == 0:
                self.levels.discard(level)
            grid, number = o.u32(level + 0x20), o.s32(level + 0x78)
            width, depth = o.s32(grid), o.s32(grid + 8)
            flags = o.read(o.u32(level + 0x24), 4 * width * depth)[3::4] if grid and o.u32(level + 0x24) else b""
            for i, state in enumerate(flags):
                if state in LOADED:
                    self.cells[(number, i % width, i // width)] = state
            level = o.u32(level + 0x14)
        for cell in before.keys() - self.cells.keys():
            self.line("nocell", *cell)
        for cell in sorted(self.cells.keys() - before.keys()):
            self.line("loaded", *cell)
        made = [c for c in self.cells if self.cells[c] != UNPREPARED and before.get(c, UNPREPARED) == UNPREPARED]
        for cell in sorted(made, key=lambda c: self.prepared.index(c) if c in self.prepared else -1):
            self.line("cell", *cell)
        for cell, state in self.cells.items():
            if state == USABLE and before.get(cell) != USABLE:
                self.line("drawn", *cell)
        self.prepared = []

    def begin(self, phase):
        self.look()
        self.phase = phase

    # After every tick.
    def ticked(self):
        o = self.o
        if o.trace().get("nested"):
            is_open, was_open = o.u16(o.game + MAP_LEVEL) != 0, self.map_open
            self.map_open = is_open
            if was_open and not is_open:
                self.lines.append(f"{o.ticks - 1} levelchange shut")
            if not is_open:
                self.lines.append(f"{o.ticks} portals wait")
        if self.mute and o.u32(SPEECH_FILES):
            self.mute = False
            self.lines.append(f"{o.ticks} levelchange open")

    def cell_prepared(self, o):
        cell = (o.s32(o.arg(0) + 0x78), o.arg(1), o.arg(2))
        if cell in self.prepared:  # the first calls may only have asked for textures
            self.prepared.remove(cell)
        self.prepared.append(cell)

    def inside(self, first, last):
        return self.o.address(first) <= self.o.registers[31] <= self.o.address(last)

    def placed(self, o):
        self.look()
        if not self.inside("func_80053C3C", "func_80053E4C"):
            return
        handle, level = o.arg(0) & 0xFFFFFFFF, o.arg(2)
        placements = o.u32(level + 0x3C)
        at, position, count = o.u32(placements + 4), 0, 0
        while at:
            if at == handle:
                position = count
            count += 1
            at = o.u32(at)
        self.line("place", o.s32(level + 0x78), count - 1 - position, o.string(SYMBOLS + 9 * o.u8(handle + 8), 8))

    def request_done(self, o):
        self.look()
        request = o.arg(1)
        self.asked = o.string(o.u32(request + 8), 12) if request else ""

    def waiting(self, o):
        if o.u32(RELOADING) and o.u32(READS):
            self.lines.append(f"{o.ticks} portals busy")

    def asked_for_speech(self, o):
        if o.u32(READS) and self.inside("func_800730C8", "func_80073360"):
            self.lines.append(f"{o.ticks} {self.phase} unsaid")
        elif o.u32(READS) and self.inside("func_80098190", "func_8009836C"):  # the next line of a queue
            self.lines += [f"{o.ticks + n} portals unsaid" for n in (0, 1)]

    def emitter_waits(self, o):
        name, texture = o.string(o.u32((o.arg(2) & 0xFFFFFFFF) + 0x18), 8), o.u32(TEXTURES)
        while texture and o.string(texture + 8, 8) != name:
            texture = o.u32(texture)
        if not texture or o.s32(texture + 0x28):
            self.lines.append(f"{o.ticks} effects bare {o.arg(0)}")

    def item_asked(self, o):
        if o.arg(3) & 0xFFFFFFFF == o.address("func_800620D4"):
            self.items[o.string(ITEM_NAME, 8)] = o.u32(o.registers[29] + 0x14)

    def item_waited_for(self, o):
        name = o.string(ITEM_NAME, 8)
        if name in self.items and not o.u32(self.items[name] + 0x44) & 1:
            self.lines.append(f"{o.ticks} portals unread {name}")

    def map_opens(self, o):
        if o.u32(PICTURE) == 1:
            self.lines.append(f"{o.ticks} levelchange late")

    def event(self, o):
        if self.asked and o.arg(1) == 1 and self.inside("func_80052DB4", "func_80052F70"):
            self.line("asked", self.asked)


class Pokes:
    def __init__(self, path):
        lines = pathlib.Path(path).read_text(encoding="utf-8").splitlines() if path else []
        self.lines = [(int(t), where, int(value)) for t, _, where, value in map(str.split, lines)]
        text = (ROOT / "src/game/player/body_fields.def").read_text(encoding="utf-8")
        self.body = {name: int(at, 16) for at, name in re.findall(r"^BL_BODY\((0x\w+), s32, (\w+)", text, re.M)}

    def apply(self, o):
        while self.lines and self.lines[0][0] <= o.ticks:
            _, where, value = self.lines.pop(0)
            what, field = where.split(".")
            if what == "body":
                o.pack(self.body[field], "i", value)
                continue
            view = o.actor(o.player) if what == "player" else o.view("GameState", o.game)
            if what == "game" and field not in view._layout:
                view = o.view("PlayerState", o.game)
            axis = "xyz".find(field[-1]) if field[-2] == "_" and field not in view._layout else -1
            if axis < 0:
                setattr(view, field, value)
                continue
            vector = list(getattr(view, field[:-2]))
            vector[axis] = value
            setattr(view, field[:-2], vector)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("level")
    p.add_argument("input")
    p.add_argument("ticks", type=int)
    p.add_argument("out")
    p.add_argument("--start", type=int, default=0, help="where in the level")
    p.add_argument("--pokes")
    p.add_argument("--trace")
    a = p.parse_args()
    with Oracle() as o:
        o.start_level(level_id(a.level) | a.start << 6)
        recorder, pokes = Recorder(o), Pokes(a.pokes)
        trace = open(a.trace, "w", encoding="utf-8") if a.trace else None
        with open(a.input, encoding="utf-8") as f:
            o.input_script(f.read())
        for _ in range(a.ticks):
            pokes.apply(o)
            o.run()
            recorder.ticked()
            if trace:
                trace.write(o.trace_line(full=True) + "\n")
        recorder.look()
        with open(a.out, "w", encoding="utf-8") as f:
            f.write("\n".join(recorder.lines) + "\n")


if __name__ == "__main__":
    main()
