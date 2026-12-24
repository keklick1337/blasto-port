#!/usr/bin/env python3
"""Draws the picture of this mod: black and yellow stripes between two grey edges, 128 x 128 pixels.

A mod you make yourself needs no such script: paint a PNG and save it under the same path. Here the picture is drawn
because this repository keeps no pictures. Needs nothing but Python.
"""
import pathlib
import random
import struct
import zlib

SIZE, EDGE, STRIPE = 128, 6, 32
TARGET = pathlib.Path(__file__).parent / "convert/textures/LEVEL1/BLF/SPORT1/l_rivets.png"


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def main():
    grain = random.Random(1)
    rows = bytearray()
    for y in range(SIZE):
        rows.append(0)  # no filter
        for x in range(SIZE):
            if y < EDGE or y >= SIZE - EDGE:
                color = (130, 130, 130)
            elif (x + y) // STRIPE % 2 == 0:
                color = (250, 200, 10)
            else:
                color = (35, 35, 35)
            shade = grain.randint(-8, 8)
            rows += bytes(min(max(c + shade, 0), 255) for c in color)
    header = struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0)
    TARGET.parent.mkdir(parents=True, exist_ok=True)
    TARGET.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) +
                       chunk(b"IEND", b""))
    print(TARGET)


main()
