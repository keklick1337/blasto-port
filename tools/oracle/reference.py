#!/usr/bin/env python3
"""Writes the reference material of the levels and the front end to .tmp/reference/<level>/ (see docs/ORACLE.md).

    python3 tools/oracle/reference.py [--out DIR] [--jobs N] [LEVEL...]

Everything is derived from the player's disc and must stay out of the repository.
"""

import argparse
import json
import multiprocessing
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from oracle import ROOT, Oracle, OracleError, levels  # noqa: E402

UP, RIGHT, DOWN, LEFT = 0x1000, 0x2000, 0x4000, 0x8000
CROSS, SQUARE, TRIANGLE, CIRCLE, L1, R1, L2, R2 = 0x40, 0x80, 0x10, 0x20, 0x04, 0x08, 0x01, 0x02
START, SELECT = 0x800, 0x100

# (ticks, buttons) from the tick at which the player can be controlled.
WALK = [
    (15, 0), (60, UP), (15, 0),                           # run and stop
    (4, CROSS), (40, 0),                                  # jump on the spot
    (30, UP), (6, UP | CROSS), (40, UP), (15, 0),         # jump while running
    (3, SQUARE), (12, 0), (3, SQUARE), (12, 0), (30, SQUARE), (30, 0),
    (25, RIGHT), (10, 0), (50, LEFT), (10, 0), (25, RIGHT), (10, 0),
    (40, DOWN), (15, 0), (40, UP | RIGHT), (40, UP | LEFT), (15, 0),
    (40, UP | SQUARE), (60, 0),
]
SWIM = [
    (15, 0), (30, CROSS), (20, 0), (30, UP), (40, UP | CROSS), (30, DOWN), (40, CROSS), (30, 0), (30, L2), (30, R2),
    (30, RIGHT), (20, 0), (30, LEFT), (20, 0), (3, SQUARE), (12, 0), (30, SQUARE), (60, 0),
]
# Pause screen, back, map screen (its own loop, left with cross), back.
SCREENS = [(40, 0), (2, START), (60, 0), (2, START), (60, 0), (2, SELECT), (90, 0), (3, CROSS), (60, 0)]
GALLERY = [
    (30, 0), (2, CROSS), (60, 0), (2, CIRCLE), (60, 0), (2, R1), (90, 0), (2, L1), (90, 0), (60, LEFT), (60, RIGHT),
    (2, TRIANGLE), (120, 0),
]
IDLE_TICKS = 600
SHOT_EVERY = 30


def moves(o, buttons, ticks):
    """How far `buttons` take the player horizontally from where he goes without them."""
    ends = []
    for pressed in (0, buttons):
        o.mark()
        o.input(pressed)
        o.run(ticks)
        ends.append(o.unpack(o.player + 0x1F4, "3i"))
        o.input(0)
        o.rewind()
    return max(abs(ends[0][0] - ends[1][0]), abs(ends[0][2] - ends[1][2]))


def control_tick(o, limit=600, step=10):
    """(first tick at which the player obeys the pad, "walk" or "swim"), or (None, "walk").

    A level begins with a few free ticks, then the episode card stops the world for about 160: the player must still
    obey 30 ticks later.
    """
    history = {}
    while o.ticks < limit:
        o.run(step)
        if not o.player:
            continue
        in_water = o.u32(o.player + 0x380) & 0x80
        # A swimmer turns at once but gains speed slowly.
        obeys = moves(o, R2, 20) > 100 if in_water else max(moves(o, UP, 10), moves(o, DOWN, 10)) > 60
        history[o.ticks] = ("swim" if in_water else "walk") if obeys else None
        if obeys and all(history.get(o.ticks - i * step) for i in range(4)):
            return o.ticks - 3 * step, history[o.ticks]
    return None, "walk"


def script_text(start, steps):
    lines, t = ["# frame buttons_hex lx ly rx ry"], 0
    for n, buttons in steps:
        lines += [f"{start + t + i} {buttons:04x} 128 128 128 128" for i in range(n)]
        t += n
    return "\n".join([lines[0]] + [f"{i} 0000 128 128 128 128" for i in range(start)] + lines[1:]) + "\n", start + t


def record(level, exe, out, name, script, ticks, keep=()):
    folder = out / name
    folder.mkdir(parents=True, exist_ok=True)
    for old in folder.glob("*.png"):
        old.unlink()
    with Oracle(draw=True) as o, open(out / f"{name}.jsonl", "w") as trace:
        o.start_level(level, exe)
        if script:
            o.input_script(script)
        while o.ticks < ticks:
            o.run()
            trace.write(json.dumps(o.trace(), separators=(",", ":")) + "\n")
            if o.ticks % SHOT_EVERY == 0:
                o.picture(folder / f"{o.ticks:05}.png")
            if o.ticks in keep:
                o.save(out / keep[o.ticks])
        o.save(out / f"{name}_end.snap")
        return o.s32(o.player + 0x228)


# Names of the front end's screens and the buttons that lead to them from the title screen.
MENUS = {
    "title": [], "title_options": [UP], "options": [UP, CROSS],
    "controller": [UP, CROSS, LEFT, LEFT, CROSS], "controller_back": [UP, CROSS, LEFT, LEFT, CROSS, RIGHT, RIGHT, DOWN],
    "sound": [UP, CROSS, LEFT, CROSS], "sound_effects": [UP, CROSS, LEFT, CROSS, DOWN],
    "load": [UP, CROSS, RIGHT, RIGHT, CROSS], "autosave": [UP, CROSS, RIGHT, RIGHT, CROSS, DOWN],
    "credits": [UP, CROSS, CROSS], "start": [CROSS],
}


def make_front_end(root):
    """From power on: the cards shown before the title, then every screen of the front end. Movies are skipped."""
    out = root / "FRONTEND"
    out.mkdir(parents=True, exist_ok=True)
    info = {"level": "FRONTEND", "exe": "SCUS_944.12"}
    try:
        with Oracle(draw=True) as o:
            o.boot("SCUS_944.12")
            for tick in (60, 180, 330, 470):
                o.run(tick - o.ticks)
                o.picture(out / f"boot_{tick:03}.png")
            o.run(600 - o.ticks)
            o.save(out / "title.snap")
            o.mark()
            for name, buttons in MENUS.items():
                script = script_text(o.ticks, [step for b in buttons for step in ((3, b), (40, 0))] + [(80, 0)])
                (out / f"{name}.txt").write_text(script[0])
                o.input_script(script[0])
                o.run(script[1] - o.ticks)
                o.picture(out / f"{name}.png")
                info[name] = o.ticks
                o.rewind()
                o.mark()
    except OracleError as e:
        info["error"] = str(e)
    (out / "info.json").write_text(json.dumps(info, indent=1) + "\n")
    return info


def make(job):
    level, root = job
    if level == "FRONTEND":
        return make_front_end(root)
    exe = "BABES" if level == "BABES" else "BLASTO"
    out = root / level
    out.mkdir(parents=True, exist_ok=True)
    info = {"level": level, "exe": exe}
    try:
        with Oracle(draw=False) as o:
            o.start_level(level, exe)
            start, kind = (60, "gallery") if exe == "BABES" else control_tick(o)
        info.update(control_tick=start, kind=kind)
        first = start or 300
        idle = max(IDLE_TICKS, first + 300)
        # The connecting levels have no start point: the player falls for ever.
        info["start_point"] = record(level, exe, out, "idle", None, idle, {first: "start.snap"}) < 190
        text, end = script_text(first, {"walk": WALK, "swim": SWIM, "gallery": GALLERY}[kind])
        (out / "walk.txt").write_text(text)
        record(level, exe, out, "walk", text, end)
        if exe != "BABES":
            text, last = script_text(first, SCREENS)
            (out / "screens.txt").write_text(text)
            record(level, exe, out, "screens", text, last)
        info.update(idle_ticks=idle, walk_ticks=end)
    except OracleError as e:
        info["error"] = str(e)
    (out / "info.json").write_text(json.dumps(info, indent=1) + "\n")
    return info


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--out", type=pathlib.Path, default=ROOT / ".tmp/reference")
    p.add_argument("--jobs", type=int, default=8)
    p.add_argument("levels", nargs="*")
    a = p.parse_args()
    # TEST1 and TEST2 are in the level table, but their files are not on the disc.
    names = a.levels or [n for n in levels().values() if not n.startswith("TEST")] + ["FRONTEND"]
    failed = 0
    with multiprocessing.Pool(a.jobs) as pool:
        for info in pool.imap_unordered(make, [(n.upper(), a.out) for n in names]):
            failed += "error" in info
            print(json.dumps(info), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
