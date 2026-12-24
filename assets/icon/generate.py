#!/usr/bin/env python3
"""Draws the program's icon (an own picture, nothing of the game's) and writes app_<N>.png beside this file."""
import math
import pathlib

from PIL import Image, ImageDraw, ImageFilter

S = 1024
here = pathlib.Path(__file__).parent


def star(cx, cy, points, outer, inner, turn=0.0):
    out = []
    for i in range(points * 2):
        r = inner if i % 2 else outer
        a = turn + math.pi * i / points
        out.append((cx + r * math.sin(a), cy - r * math.cos(a)))
    return out


base = Image.new("RGBA", (S, S))
sky = Image.new("RGB", (1, S))
for y in range(S):
    k = y / S
    sky.putpixel((0, y), (int(26 + 60 * k), int(18 + 20 * k), int(74 + 70 * k)))
sky = sky.resize((S, S)).convert("RGBA")
mask = Image.new("L", (S, S))
ImageDraw.Draw(mask).rounded_rectangle((24, 24, S - 24, S - 24), 200, fill=255)
base.paste(sky, (0, 0), mask)

d = ImageDraw.Draw(base)
for x, y, r in ((170, 190, 9), (330, 110, 6), (840, 820, 8), (120, 560, 6), (690, 900, 6), (250, 850, 9), (520, 170, 6)):
    d.ellipse((x - r, y - r, x + r, y + r), fill=(255, 255, 255, 230))

glow = Image.new("RGBA", (S, S))
ImageDraw.Draw(glow).ellipse((470, 60, 1010, 600), fill=(255, 150, 40, 150))
glow = glow.filter(ImageFilter.GaussianBlur(60))
base.paste(Image.alpha_composite(base, glow), (0, 0), mask)

d = ImageDraw.Draw(base)
d.polygon(star(730, 330, 11, 290, 150, 0.1), fill=(236, 78, 32, 255))
d.polygon(star(730, 330, 11, 215, 110, 0.35), fill=(255, 176, 32, 255))
d.polygon(star(730, 330, 9, 130, 70, 0.0), fill=(255, 246, 200, 255))

gun = Image.new("RGBA", (S, S))
g = ImageDraw.Draw(gun)
edge, body, light, trim = (24, 20, 48, 255), (196, 38, 48, 255), (240, 96, 88, 255), (250, 204, 64, 255)
g.polygon([(250, 560), (430, 560), (400, 860), (230, 860)], fill=edge)
g.polygon([(272, 580), (408, 580), (382, 838), (254, 838)], fill=trim)
g.rounded_rectangle((120, 400, 620, 620), 100, fill=edge)
g.rounded_rectangle((144, 424, 596, 596), 78, fill=body)
g.rounded_rectangle((190, 446, 540, 486), 20, fill=light)
for x in (610, 680, 750):
    g.rounded_rectangle((x, 430, x + 44, 590), 20, fill=edge)
    g.rounded_rectangle((x + 10, 444, x + 34, 576), 12, fill=trim)
g.rounded_rectangle((600, 478, 850, 542), 24, fill=edge)
g.rounded_rectangle((612, 492, 836, 528), 16, fill=(150, 170, 200, 255))
g.arc((400, 590, 520, 730), 20, 200, fill=edge, width=26)
g.polygon([(150, 410), (260, 300), (330, 400)], fill=edge)
g.polygon([(186, 408), (256, 336), (300, 402)], fill=trim)
gun = gun.rotate(38, resample=Image.BICUBIC, center=(480, 560), translate=(-50, 40))
base.paste(Image.alpha_composite(base, gun), (0, 0), mask)

for size in (16, 24, 32, 48, 64, 128, 256):
    base.resize((size, size), Image.LANCZOS).save(here / f"app_{size}.png")
base.save(here / "app.ico", sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)])
