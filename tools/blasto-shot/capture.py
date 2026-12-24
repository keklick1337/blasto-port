#!/usr/bin/env python3
"""Takes moments out of the original (tools/oracle) for a comparison of the port's picture with it.

    python3 tools/blasto-shot/capture.py --level SPORT1 --ticks 1,60,200 .tmp/render/SPORT1
    python3 tools/blasto-shot/capture.py --from X.snap --input walk.txt --ticks 100 OUT

For each tick two files: NNNNN.json, everything the level's picture was drawn from (camera, colours, polygons changed by
scripts, actors with their corners), and NNNNN.ref.png, the original's picture without effects and heads-up display.
"""

import argparse
import json
import pathlib
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/oracle"))
from oracle import Oracle, s32  # noqa: E402

RAW = next((p for p in (ROOT / "gamedata/convert/raw", ROOT / ".tmp/conv/raw") if p.exists()), None)
# Drawing of effects, weapons, lens flares and the heads-up display.
OTHERS = ("func_8008B76C", "func_80084794", "func_8008552C", "func_80088B58", "func_8008BECC")


class LevelFile:
    """The cells of a BLF file, for what the loader has changed in memory."""

    def __init__(self, name):
        self.data = (RAW / f"LEVEL1/BLF/{name}.BLF").read_bytes()
        self.columns, _, self.rows = struct.unpack_from("<3i", self.data, 0)
        self.offsets = {}  # texture -> place of the picture on its page

    def cell(self, x, z):
        at = struct.unpack_from("<i", self.data, 0x6C + (z * self.columns + x) * 0x60)[0]
        return self.data[at:]


def layout(record):
    """(type, visible, offset, size) of the polygons that follow a cell record."""
    total, visible = struct.unpack_from("<20h", record, 4), struct.unpack_from("<20h", record, 0x2C)
    at, out = 0x60, []
    for kind in (1, 3, 17):
        size = 44 if kind == 1 else 56
        for i in range(total[kind]):
            seen = i < visible[kind]
            out.append((kind, seen, at, size if seen else 32))
            at += size if seen else 32
    return out, at


def level_state(o, g, address):
    name = o._lib.oracle_level_name(o.s32(address + 0x78)).decode()
    file = LevelFile(name)
    changed = []
    cells = []
    for z in range(file.rows):
        for x in range(file.columns):
            c = o.call("func_8006CA64", x, z, address) & 0xFFFFFFFF
            if not c or o.s16(c + 0x24) != x or o.s16(c + 0x28) != z or not o.u32(c):
                continue
            source = file.cell(x, z)
            polygons, size = layout(source)
            cells.append((x, z, source, polygons, o.read(o.u32(c), size)))
    for final in (False, True):
        for x, z, source, polygons, memory in cells:
            for index, (kind, seen, at, _) in enumerate(polygons):
                effect = struct.unpack_from("<h", source, at + 0xE)[0] >> 10
                if not seen or (effect != 0) != final:
                    continue
                if kind != 1:
                    texture = struct.unpack_from("<h", source, at + 0x36)[0]
                    a = [source[at + k] for k in (0x2C, 0x2D, 0x30, 0x31, 0x34, 0x35)]
                    b = [memory[at + k] for k in (0x2C, 0x2D, 0x30, 0x31, 0x34, 0x35)]
                if not final:
                    if kind != 1:
                        file.offsets[texture] = (b[0] - a[0], b[1] - a[1])
                    continue
                entry = {"cell": [x, z], "index": index, "translucent": memory[at + 0x23] >> 1 & 1,
                         "colors": [memory[at + k + i] for k in (0x20, 0x24, 0x28) for i in range(3)]}  # fmt: skip
                if kind != 1 and texture in file.offsets:
                    u, v = file.offsets[texture]
                    entry["uv"] = [b[i] - (v if i & 1 else u) for i in range(6)]
                changed.append(entry)
    return {"name": name, "offset": list(o.unpack(address + 0x68, "3i")), "visible": o.s32(address + 0x88),
            "height": o.s32(address + 0x90), "changed": changed}  # fmt: skip


def matrix(o, address):
    m = o.unpack(address, "9h2x3i")
    return list(m)


class Capture:
    def __init__(self, o):
        self.o = o
        self.scene = None

    def model_name(self, model):
        return self.o.read(model + 0x1C, 8).split(b"\0")[0].decode("latin1")

    def actor(self, a):
        """Fields both kinds share. a: Actor."""
        o = self.o
        return {"address": a, "root": int(not o.u32(a + 0x24) and not o.s16(a + 0x47A)), "depth_offset": o.s32(a + 0x284), "screen_space": o.s16(a + 0x488), "matrix": matrix(o, a + 0x80)}

    def clip_height(self, o, a):
        """[8004FE88] The surface that cuts an actor, or None."""
        if o.s16(a + 0x48A):
            return o.s32(a + 0x464)
        water = o.s32(a + 0x27C)
        return water if o.s32(o.game + 0x484) and o.s32(a + 0x37C) & 0x80 and water <= 100000 else None

    def on_skin(self, o):
        a = o.arg(0) & 0xFFFFFFFF
        if self.actors and self.actors[-1]["address"] == a:
            return
        model = o.u32(a + 0x64)
        base = o.u32(o.address("D_800CDE90"))
        # The routines before have put every corner on the screen.
        bones, vertices = struct.unpack("<i", o.read(base + 4, 4))[0], o.u32(base + 0x94)
        count, at = 0, base + vertices
        for _ in range(bones):
            n = o.s32(at)
            count, at = count + n, at + 4 + n * 12
        xy, z = o.unpack(0x1F800040, f"{count * 2}h"), o.unpack(o.address("D_80034080"), f"{count}i")
        entry = self.actor(a) | {
            "kind": "skin", "model": self.model_name(model),
            "skin": self.model_name(o.u32(a + 0xA4)) if o.u32(a + 0xA4) else self.model_name(model),
            "points": [v for i in range(count) for v in (xy[2 * i], xy[2 * i + 1], z[i])],
            "light_directions": list(o.unpack(o.address("D_800D4148"), "9h")),
            "light_colors": list(o.unpack(o.address("D_801F85D8"), "9h")),
            "tinted": o.s16(a + 0x478),
            "face": list(o.unpack(a + 0x468, "4h")),
            "clip": self.clip_height(o, a),
            "clip_color": o.s32(a + 0x280),
            "rotation": list(o.unpack(a + 0x23C, "3h")),
        }  # fmt: skip
        entry["pos"] = list(o.unpack(a + 0x1F4, "3i"))
        if o.u32(o.address("D_800CDDA4")):
            entry["outline_floor"] = o.s32(a + 0xD0)
        elif o.s32(a + 0xCC) not in (0, 0x29A) and o.s32(a + 0xDC):
            entry["shadow_floor"], entry["shadow_radius"] = o.s32(a + 0xD0), o.s32(a + 0xD4) * 3 // 2
        if entry["tinted"]:
            at = o.u32(a + 0x78)
            entry["tint_colors"] = o.u32(at + 0x20)
        self.actors.append(entry)

    def on_rigid(self, o):
        a = o.arg(0) & 0xFFFFFFFF
        model = o.u32(a + 0x64)
        data, own = o.u32(model + 0x58), o.u32(a + 0x74)
        entry = self.actor(a) | {"kind": "rigid", "model": self.model_name(model), "own": own != 0,
                                 "wipe": [o.s32(a + 0xE8) - o.s32(a + 0x1F8), o.s32(a + 0xEC) - o.s32(a + 0x1F8)]}  # fmt: skip
        entry["matrix"] = matrix(o, o.arg(1) & 0xFFFFFFFF)
        level = o.u32(a + 0x48)
        entry["level"] = o._lib.oracle_level_name(o.s32(level + 0x78)).decode() if level else ""
        data = own or data
        at, polygons = data + o.s32(data + 0x74), []
        for kind, count in ((1, o.s32(data + 0x20)), (3, o.s32(data + 0x28))):
            for _ in range(count):
                r = o.read(at, 44)
                polygons.append([r[k + i] for k in (0x20, 0x24, 0x28) for i in range(3)] + [r[0x23] >> 1 & 1])
                at += 44 if kind == 1 else 56
        entry["polygons"] = polygons
        self.actors.append(entry)

    def on_level(self, o):
        g = o.game
        s16, i32 = o.s16, o.s32
        self.scene = {
            "camera": {"pos": list(o.unpack(g + 0x14, "3i")), "angles": list(o.unpack(g + 0x3C, "3h")),
                       "scale": list(o.unpack(g + 0x24, "3i"))},
            "frame": i32(g + 0x60), "game_time": i32(g + 0x170),
            "draw_distance": i32(g + 0xA4), "far_distance": i32(g + 0xA8),
            "background": [s16(g + 0x12C), s16(g + 0x12E), s16(g + 0x130)],
            "sky": {"id": i32(g + 0x1C0), "brightness": i32(g + 0x2FC), "column_shift": i32(g + 0x1E0)},
            "horizon": {"enabled": s16(g + 0x142), "y": s16(g + 0x134), "color": [s16(g + 0x136), s16(g + 0x138), s16(g + 0x13A)],
                        "translucent": s16(g + 0x13C), "blend": s16(g + 0x13E), "shift": s16(g + 0x140)},
            "under_water": s16(g + 0x14E), "tint": s16(g + 0x14C) if not s16(g + 0x15A) else 0,
            "tint_color": [s16(g + 0x144), s16(g + 0x146), s16(g + 0x148)], "tint_blend": s16(g + 0x14A),
            "white_flash": s16(g + 0x174),
        }  # fmt: skip

    def take(self, picture):
        """One pass of the main loop, taken back afterwards."""
        o = self.o
        o.mark(3)
        self.actors, self.scene = [], None
        hooks = [o.on_call("func_8007CC2C", lambda o: self.on_skin(o)), o.on_call("func_8007D608", lambda o: self.on_skin(o)),
                 o.on_call("func_8007D0EC", lambda o: self.on_skin(o)), o.on_call("func_80085AE4", lambda o: self.on_rigid(o)),
                 o.on_call("func_8006B7A0", lambda o: self.on_level(o))]  # fmt: skip
        hooks += [o.on_call(f, lambda o: 0) for f in OTHERS + ("func_80058D3C",)]
        o.run(1)
        for h in hooks:
            o.remove_hook(h)
        o.picture(picture)
        if self.scene:
            g = o.game
            self.scene["actors"] = self.actors
            self.scene["levels"], level = [], o.u32(o.address("D_800CDC6C"))
            while level:
                if o.s32(level + 0x84) == 1:
                    self.scene["levels"].append(level_state(o, g, level))
                level = o.u32(level + 0x14)
        o.rewind(3)
        return self.scene


def placements(level):
    """Positions of the things in a placement file (type 5 of docs/FORMATS.md, NMC)."""
    data, at, out = (RAW / f"LEVEL1/NMC/{level}.NMC").read_bytes(), 0, []
    while at + 8 <= len(data):
        kind, words = struct.unpack_from("<2i", data, at)
        if kind == 5:
            count, p = struct.unpack_from("<i", data, at + 8)[0], at + 8 + 0x11B0
            for _ in range(count):
                present, p = int.from_bytes(data[p + 16 : p + 21], "little"), p + 24
                values = {}
                for i in range(36):
                    if present >> i & 1 and not 23 <= i <= 30:
                        values[i], p = struct.unpack_from("<i", data, p)[0], p + 4
                out.append(tuple(values.get(i, 0) for i in range(3)))
        if kind == 255 or words <= 0:
            break
        at += words * 4
    return [v for v in out if any(v)]


def visit(o, capture, a):
    places = placements(a.level)
    o.run(200)
    for i in range(a.visit):
        o.mark(2)
        x, y, z = places[i * len(places) // a.visit]
        name = f"v{i:03d}"
        try:
            o.pack(o.player + 0x23E, "h", i * 1365 & 4095)
            for _ in range(60):  # the cells around him are loaded one after another
                o.pack(o.player + 0x1E4, "3i", x + 120, y - 250, z + 120)
                o.pack(o.player + 0x1F4, "3i", x + 120, y - 250, z + 120)
                o.run(1)
            o.run(3)
            scene = capture.take(a.out / f"{name}.ref.png")
        except Exception as e:  # noqa: BLE001 - some places are not made for a visit
            scene = None
            print(name, str(e).splitlines()[0])
        if scene:
            (a.out / f"{name}.json").write_text(json.dumps(scene))
        else:
            (a.out / f"{name}.ref.png").unlink(missing_ok=True)
        o.rewind(2)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--level")
    p.add_argument("--from", dest="snapshot")
    p.add_argument("--input", help="input file; default: walk.txt of the level's reference")
    p.add_argument("--ticks", help="passes after the snapshot, separated by commas")
    p.add_argument("--visit", type=int, help="instead: put the player beside so many of the level's things, one after another")
    p.add_argument("out", type=pathlib.Path)
    a = p.parse_args()
    folder = ROOT / ".tmp/reference" / (a.level or "")
    a.out.mkdir(parents=True, exist_ok=True)
    o = Oracle(draw=True)
    o.load(a.snapshot or folder / "start.snap")
    script = pathlib.Path(a.input) if a.input else folder / "walk.txt"
    if (a.input or a.level) and not a.visit:
        o.input_script(script.read_text())
    start, capture = o.ticks, Capture(o)
    if a.visit:
        visit(o, capture, a)
        return
    for tick in sorted(int(t) for t in a.ticks.split(",")):
        while o.ticks - start < tick - 1:
            o.run(1)
        name = f"{o.ticks + 1:05d}"
        scene = capture.take(a.out / f"{name}.ref.png")
        if not scene:
            print(f"{name}: the level is not drawn")
            continue
        (a.out / f"{name}.json").write_text(json.dumps(scene))
        print(f"{name}: {len(scene['actors'])} actors, levels", ", ".join(f"{x['name']}" for x in scene["levels"]))


if __name__ == "__main__":
    main()
