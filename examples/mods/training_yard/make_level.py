#!/usr/bin/env python3
"""Makes the level of this mod from nothing: convert/levels/YARD.glb and its pictures.

It writes what a modeller like Blender would: triangles with texture coordinates, vertex colours and materials whose
names tell what a surface is (docs/FORMATS.md, "Names of materials"). The game computes the rest when it loads it.
What stands in the level is in convert/levels/YARD.json, its number and title in convert/levels.json: both are written
by hand. Needs nothing but Python.

Metres: x to the right, h up, f forward from where the player starts. In the file that is x, y and -z.
"""
import json
import math
import pathlib
import random
import struct
import zlib

HERE = pathlib.Path(__file__).parent
LEVEL = HERE / "convert/levels/YARD.glb"
PICTURES = HERE / "convert/textures/LEVEL1/BLF/YARD"
FROM_LEVEL = "../textures/LEVEL1/BLF/YARD/"
TILE = 2.0  # metres that a picture covers
PIECE = 4.0  # the largest side of a polygon: a picture may repeat four times on one, and light is per corner


# ---- Pictures: 64 x 64 --------------------------------------------------------------------------------------------

def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def save_picture(name, color_at):
    size, grain, rows = 64, random.Random(name), bytearray()
    for y in range(size):
        rows.append(0)  # no filter
        for x in range(size):
            shade = grain.randint(-7, 7)
            rows += bytes(min(max(int(c) + shade, 0), 255) for c in color_at(x, y))
    header = struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0)
    PICTURES.mkdir(parents=True, exist_ok=True)
    (PICTURES / (name + ".png")).write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def floor(x, y):
    if x % 32 in (0, 31) or y % 32 in (0, 31):
        return 70, 66, 74
    return (150, 140, 132) if (x // 32 + y // 32) % 2 else (134, 126, 122)


def panel(x, y):
    if y < 6:
        return 170, 120, 60
    if x in (0, 63) or y in (6, 63):
        return 48, 52, 70
    if (x - 8) % 48 < 3 and (y - 14) % 40 < 3:
        return 190, 190, 200  # rivets
    return 96, 104, 136


def metal(x, y):
    return (250, 200, 20) if (x + y) // 8 % 2 and not 8 <= y < 56 else (120, 124, 128) if (x ^ y) & 7 else (90, 94, 98)


def gate(x, y):
    up = (y + abs(x - 32)) % 32 < 12
    return (90, 255, 140) if up else (10, 70, 50)


def water(x, y):
    wave = math.sin((x + 6 * math.sin(y / 64 * 2 * math.pi)) / 64 * 4 * math.pi)
    return 20 + 20 * wave, 80 + 40 * wave, 120 + 50 * wave


# ---- The level ----------------------------------------------------------------------------------------------------

class Mesh:
    """Triangles by material. A quad is given counter-clockwise as seen from its visible side."""

    def __init__(self, name):
        self.name = name
        self.materials = {}

    def triangle(self, material, corners):
        vertices = self.materials.setdefault(material, [])
        for (x, h, f), uv, light in corners:
            vertices.append(((x, h, -f), uv, light))

    def quad(self, material, corners, uvs, lights):
        for order in ((0, 1, 2), (0, 2, 3)):
            self.triangle(material, [(corners[i], uvs[i], lights[i]) for i in order])

    def sheet(self, material, origin, along, up, light=lambda x, h, f: 1.0):
        """A rectangle from a corner along two sides, in pieces."""
        def parts(side):
            length = math.sqrt(sum(c * c for c in side))
            count = max(1, math.ceil(length / PIECE - 1e-6))
            return count, length / count / TILE

        (columns, tile_u), (rows, tile_v) = parts(along), parts(up)

        def at(column, row):
            return tuple(o + a * column / columns + u * row / rows for o, a, u in zip(origin, along, up))

        for row in range(rows):
            for column in range(columns):
                corners = [at(column, row), at(column + 1, row), at(column + 1, row + 1), at(column, row + 1)]
                uvs = [(0, tile_v), (tile_u, tile_v), (tile_u, 0), (0, 0)]
                self.quad(material, corners, uvs, [light(*c) for c in corners])

    def box(self, sides, top, low, high, light=lambda x, h, f: 1.0):
        """Four sides and a top."""
        (x0, h0, f0), (x1, h1, f1) = low, high
        width, height, depth = x1 - x0, h1 - h0, f1 - f0
        self.sheet(sides, (x0, h0, f0), (width, 0, 0), (0, height, 0), light)
        self.sheet(sides, (x1, h0, f0), (0, 0, depth), (0, height, 0), light)
        self.sheet(sides, (x1, h0, f1), (-width, 0, 0), (0, height, 0), light)
        self.sheet(sides, (x0, h0, f1), (0, 0, -depth), (0, height, 0), light)
        self.sheet(top, (x0, h1, f0), (width, 0, 0), (0, 0, depth), light)


WIDE = 12.0  # half of the yard
BACK, CHANNEL, SHORE, RAMP, STAGE, END = -10.0, 14.0, 22.0, 30.0, 36.0, 46.0
BOTTOM, LOW, HIGH, TOP = -4.0, 0.0, 2.5, 10.0
ROAD = 1.5  # half of the bridge


def ground_light(x, h, f):
    edge = min(WIDE - abs(x), 4) / 4
    return 0.6 + 0.4 * edge


def wall_light(x, h, f):
    return 0.45 + 0.5 * min(max(h, 0), TOP) / TOP


def deep_light(x, h, f):
    return 0.35 + 0.35 * (h - BOTTOM) / -BOTTOM


def yard():
    mesh = Mesh("geometry")
    full = 2 * WIDE
    # Floors, one behind the other.
    mesh.sheet("floor", (-WIDE, LOW, BACK), (full, 0, 0), (0, 0, CHANNEL - BACK), ground_light)
    mesh.sheet("floor", (-WIDE, LOW, SHORE), (full, 0, 0), (0, 0, RAMP - SHORE), ground_light)
    for x0, x1 in ((-WIDE, -4.0), (4.0, WIDE)):
        mesh.sheet("floor", (x0, LOW, RAMP), (x1 - x0, 0, 0), (0, 0, STAGE - RAMP), ground_light)
        mesh.sheet("panel", (x0, LOW, STAGE), (x1 - x0, 0, 0), (0, HIGH, 0), wall_light)
    mesh.sheet("floor", (-WIDE, HIGH, STAGE), (full, 0, 0), (0, 0, END - STAGE), ground_light)
    # The ramp to the stage and its two sides.
    mesh.sheet("metal metal", (-4, LOW, RAMP), (8, 0, 0), (0, HIGH, STAGE - RAMP))
    for x, first, last in ((4.0, RAMP, STAGE), (-4.0, STAGE, RAMP)):
        corners = [(x, LOW, first), (x, LOW, last), (x, HIGH, STAGE)]
        uvs = [(0, 1.25), ((STAGE - RAMP) / TILE, 1.25), ((STAGE - RAMP) / TILE if first == RAMP else 0, 0)]
        mesh.triangle("panel", [(c, uv, 0.6) for c, uv in zip(corners, uvs)])
    # The channel: a bottom, two walls, and a ramp on the left by which one gets out of the water.
    mesh.sheet("floor", (-WIDE + 4, BOTTOM, CHANNEL), (full - 4, 0, 0), (0, 0, SHORE - CHANNEL), deep_light)
    mesh.sheet("panel", (-WIDE + 4, BOTTOM, SHORE), (full - 4, 0, 0), (0, -BOTTOM, 0), deep_light)
    mesh.sheet("panel", (WIDE, BOTTOM, CHANNEL), (-full, 0, 0), (0, -BOTTOM, 0), deep_light)
    mesh.sheet("floor", (-WIDE, BOTTOM, CHANNEL), (4, 0, 0), (0, -BOTTOM, SHORE - CHANNEL), deep_light)
    mesh.triangle("panel", [((-WIDE + 4, BOTTOM, CHANNEL), (0, 2), 0.4), ((-WIDE + 4, BOTTOM, SHORE), (4, 2), 0.4),
                           ((-WIDE + 4, LOW, SHORE), (4, 0), 0.7)])
    # The bridge, and stones beside it for those who would rather jump.
    mesh.box("metal metal", "metal metal", (-ROAD, -0.8, CHANNEL), (ROAD, LOW, SHORE))
    for x, h, f in ((5, 0.5, 15.5), (8, 1.2, 18), (5, 2.0, 20)):
        mesh.box("panel", "metal metal", (x - 1, BOTTOM, f - 1), (x + 1, h, f + 1), wall_light)
    mesh.box("panel", "metal metal", (-9, LOW, 16), (-7, HIGH, 18), wall_light)
    # The balcony on the right, reached by the lift.
    mesh.box("panel", "metal metal", (9, LOW, RAMP), (WIDE, 5, END), wall_light)
    # The walls of the yard.
    long = END - BACK
    mesh.sheet("panel", (-WIDE, BOTTOM, BACK), (0, 0, long), (0, TOP - BOTTOM, 0), wall_light)
    mesh.sheet("panel", (WIDE, BOTTOM, END), (0, 0, -long), (0, TOP - BOTTOM, 0), wall_light)
    mesh.sheet("panel", (WIDE, LOW, BACK), (-full, 0, 0), (0, TOP, 0), wall_light)
    mesh.sheet("panel", (-WIDE, HIGH, END), (full, 0, 0), (0, TOP - HIGH, 0), wall_light)
    # The way out: a pad in front of a gate. "fx:ENDLEV:<number of the level + 1>" on a floor: who stands on it for a
    # moment goes on to that level, here to 0, SPORT1.
    mesh.sheet("gate metal fx:ENDLEV:1:0", (-2, HIGH + 0.05, END - 5), (4, 0, 0), (0, 0, 4))
    mesh.sheet("gate metal", (-2, HIGH, END - 0.5), (4, 0, 0), (0, 5, 0))
    mesh.sheet("metal metal", (-3, HIGH, END - 0.5), (1, 0, 0), (0, 6, 0))
    mesh.sheet("metal metal", (2, HIGH, END - 0.5), (1, 0, 0), (0, 6, 0))
    mesh.sheet("metal metal", (-2, HIGH + 5, END - 0.5), (4, 0, 0), (0, 1, 0))
    return mesh


def water_surface():
    mesh = Mesh("water")
    mesh.sheet("water water surface3 no_collision add", (-WIDE, -0.8, CHANNEL), (2 * WIDE, 0, 0),
               (0, 0, SHORE - CHANNEL), lambda x, h, f: 0.8)
    return mesh


def lift():
    """Around its own middle: the node says where it is."""
    mesh = Mesh("lift")
    mesh.box("metal metal", "metal metal", (-1.5, -0.2, -1.5), (1.5, 0.2, 1.5))
    mesh.sheet("metal metal", (-1.5, -0.2, 1.5), (3, 0, 0), (0, 0, -3), lambda x, h, f: 0.4)
    return mesh


# ---- glTF -----------------------------------------------------------------------------------------------------------

class File:
    def __init__(self):
        self.numbers = bytearray()
        self.json = {
            "asset": {"version": "2.0", "generator": "make_level.py"}, "scene": 0, "scenes": [{"name": "YARD"}],
            "nodes": [], "meshes": [], "materials": [], "textures": [], "images": [],
            "samplers": [{"magFilter": 9728, "minFilter": 9728}], "accessors": [], "bufferViews": []}
        self.known = {}

    def material(self, name):
        if name not in self.known:
            picture = name.split()[0]
            self.known[name] = len(self.json["materials"])
            self.json["materials"].append({"name": name, "pbrMetallicRoughness": {
                "baseColorTexture": {"index": len(self.json["textures"])}, "metallicFactor": 0, "roughnessFactor": 1}})
            self.json["textures"].append({"sampler": 0, "source": len(self.json["images"])})
            self.json["images"].append({"uri": FROM_LEVEL + picture + ".png"})
        return self.known[name]

    def accessor(self, rows, **more):
        flat = [float(value) for row in rows for value in row]
        self.json["bufferViews"].append({"buffer": 0, "byteOffset": len(self.numbers), "byteLength": len(flat) * 4})
        self.numbers += struct.pack("<%df" % len(flat), *flat)
        self.json["accessors"].append({"bufferView": len(self.json["bufferViews"]) - 1, "componentType": 5126,
                                       "count": len(rows), "type": "VEC%d" % len(rows[0]), **more})
        return len(self.json["accessors"]) - 1

    def mesh(self, mesh):
        primitives = []
        for material, vertices in mesh.materials.items():
            places = [v[0] for v in vertices]
            primitives.append({"material": self.material(material), "attributes": {
                "POSITION": self.accessor(places, min=[min(c) for c in zip(*places)], max=[max(c) for c in zip(*places)]),
                "TEXCOORD_0": self.accessor([v[1] for v in vertices]),
                "COLOR_0": self.accessor([(v[2] ** 2.2,) * 3 for v in vertices])}})  # light, not the number of a screen
        self.json["meshes"].append({"name": mesh.name, "primitives": primitives})
        return len(self.json["meshes"]) - 1

    def node(self, root=True, **node):
        self.json["nodes"].append(node)
        number = len(self.json["nodes"]) - 1
        if root:
            self.json["scenes"][0].setdefault("nodes", []).append(number)
        return number

    def save(self, path):
        self.json["buffers"] = [{"byteLength": len(self.numbers)}]
        text = json.dumps(self.json, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(self.numbers)) +
                         struct.pack("<I4s", len(text), b"JSON") + text +
                         struct.pack("<I4s", len(self.numbers), b"BIN\0") + self.numbers)


def main():
    for name, color_at in (("floor", floor), ("panel", panel), ("metal", metal), ("gate", gate), ("water", water)):
        save_picture(name, color_at)
    file = File()
    file.node(name="geometry", mesh=file.mesh(yard()))
    file.node(name="water", mesh=file.mesh(water_surface()))
    # At f 33.5, between the ramp and the balcony. Its top lies flush with the balcony when it is up.
    file.node(name="object 00 LIFT script:YARDLIFT", mesh=file.mesh(lift()), translation=[7.4, -0.2 + 0.05, -33.5])
    file.save(LEVEL)
    print(LEVEL)


main()
