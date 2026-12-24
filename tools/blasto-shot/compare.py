#!/usr/bin/env python3
"""Puts the original's pictures (NNNNN.ref.png of capture.py) and the port's (NNNNN.png of blasto-shot) side by side.

    python3 tools/blasto-shot/compare.py DIR... [--sheet OUT.png]

Prints for each the mean difference of a pixel (0..255) at the original's size, after a blur that hides the edges, and
the mean colours. The port's picture must have 4:3.
"""

import argparse
import pathlib

import numpy
from PIL import Image, ImageFilter


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("dirs", nargs="+", type=pathlib.Path)
    p.add_argument("--suffix", default="", help="of the port's pictures")
    p.add_argument("--sheet", type=pathlib.Path)
    p.add_argument("--worse-than", type=float, default=0.0, help="only pairs with a larger difference go on the sheet")
    a = p.parse_args()
    rows, total = [], []
    for folder in a.dirs:
        for ref in sorted(folder.glob("*.ref.png")):
            port = folder / (ref.name.removesuffix(".ref.png") + a.suffix + ".png")
            if not port.exists():
                continue
            x = Image.open(ref).convert("RGB")
            y = Image.open(port).convert("RGB")
            blur = ImageFilter.GaussianBlur(2)
            small = y.resize(x.size, Image.Resampling.BOX)
            m, n = (numpy.asarray(i.filter(blur), dtype=float) for i in (x, small))
            difference = numpy.abs(m - n).mean()
            total.append(difference)
            mean = [tuple(int(v) for v in k.mean(axis=(0, 1))) for k in (m, n)]
            print(f"{folder.name}/{ref.name.split('.')[0]}: {difference:6.2f}   {mean[0]} {mean[1]}")
            if difference >= a.worse_than:
                delta = Image.fromarray(numpy.clip(numpy.abs(m - n) * 3, 0, 255).astype("uint8"))
                rows.append([i.resize((640, 480), Image.Resampling.BICUBIC) for i in (x, y, delta)])
    if total:
        print(f"mean {sum(total) / len(total):.2f} of {len(total)}")
    if a.sheet and rows:
        sheet = Image.new("RGB", (1920, 480 * len(rows)))
        for r, row in enumerate(rows):
            for c, i in enumerate(row):
                sheet.paste(i, (c * 640, r * 480))
        sheet.save(a.sheet)


if __name__ == "__main__":
    main()
