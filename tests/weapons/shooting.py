#!/usr/bin/env python3
"""A level with somebody who walks about and shoots at random, in the original and in the port, tick by tick.

    python3 tests/weapons/shooting.py BUILD_DIR LEVEL SEED [TICKS] [--pistol]

The original writes down what the disc brings when (tools/oracle/load_plan.py) and the port waits for the same. Every
250 ticks the player gets another special weapon in both, unless --pistol. Compared are the seed of rand(), the
player's place, health and weapons, and of all actors, shots among them, name, place, speed and health. Files go to
.tmp/shooting.
"""
import json
import random
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/oracle"))
from load_plan import Recorder  # noqa: E402
from oracle import Oracle  # noqa: E402

FIRST, EVERY = 200, 250
STATE = [0x800CD432, 0x800CD434, 0x800CD436, 0x800CD51C, 0x800CD51E]  # as play_weapons.cpp writes them


def keys(rng, ticks, special):
    triggers = [0, 0x80, 0x80, 0x20, 0x20, 0x20] if special else [0, 0x80, 0x80, 0x80]
    lines, way, trigger, way_left, trigger_left, last = ["0 0000"], 0, 0, 0, 0, 0
    for tick in range(FIRST, ticks):
        if way_left <= 0:
            way = rng.choice([0, 0, 0x1000, 0x1000, 0x1000, 0x2000, 0x8000, 0x3000, 0x9000, 0x4000])
            way_left = rng.randint(5, 40)
        if trigger_left <= 0:
            trigger = 0 if trigger and rng.random() < 0.7 else rng.choice(triggers)
            trigger_left = rng.choice([rng.randint(1, 4), rng.randint(5, 40)])
        way_left, trigger_left = way_left - 1, trigger_left - 1
        buttons = way | trigger | (0x40 if rng.random() < 0.02 else 0)
        if buttons != last:
            lines.append(f"{tick} {buttons:04x}")
            last = buttons
    return "\n".join(lines) + "\n"


def parts(line):
    player = line["player"]
    return {"seed": line["rng"], "player": (player["pos"], player["vel"], player["anim_id"]), "health": player["health"],
            "weapons": line["weapons"],
            "actors": [(a["name"], a["pos"], a["vel"], a["health"]) for a in line["actors"]]}


def main():
    options = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(options) < 3:
        sys.exit(__doc__)
    build, level, seed = Path(options[0]), options[1], options[2]
    ticks = int(options[3]) if len(options) > 3 else 1500
    rng = random.Random(level + seed)
    special = "--pistol" not in sys.argv
    script = keys(rng, ticks, special)
    gifts = {}
    if special:
        order = list(range(2, 9))
        rng.shuffle(order)
        gifts = {FIRST + EVERY * i: weapon for i, weapon in enumerate(order) if FIRST + EVERY * i < ticks}
    name = ROOT / ".tmp/shooting" / f"{level}_{seed}"
    name.parent.mkdir(parents=True, exist_ok=True)
    name.with_suffix(".txt").write_text(script)

    original = []
    with Oracle() as o:
        o.start_level(level)
        recorder = Recorder(o)
        o.input_script(script)
        for tick in range(1, ticks + 1):
            o.run()
            if o.exe != "BLASTO":  # no life left, back to the title
                break
            recorder.ticked()
            original.append(o.trace() | {"weapons": [o.s16(a) for a in STATE]})
            if tick in gifts:
                o.call("func_800942EC", gifts[tick], 0, 2)
        else:
            recorder.look()
        name.with_suffix(".loads").write_text("\n".join(recorder.lines) + "\n")
    name.with_suffix(".original").write_text("".join(json.dumps(line) + "\n" for line in original))

    subprocess.run([build / "tests/weapons/play_weapons", build / "gamedata", level, str(ticks),
                    name.with_suffix(".port"), name.with_suffix(".txt"), name.with_suffix(".loads"),
                    *(f"{tick}:{weapon}" for tick, weapon in gifts.items())], check=True, stderr=subprocess.DEVNULL)
    port = {line["tick"]: line for line in map(json.loads, name.with_suffix(".port").open())}

    first, shots, kinds = {}, 0, set()
    for theirs in original:
        ours = port.get(theirs["tick"])
        if ours is None or theirs.get("nested"):
            continue
        a, b = parts(theirs), parts(ours)
        if len(a["actors"]) == len(b["actors"]):  # the model of a weapon comes later from the disc, and has no name till then
            b["actors"] = [(x[0] and y[0], *y[1:]) for x, y in zip(a["actors"], b["actors"])]
        for part in a:
            if a[part] != b[part]:
                first.setdefault(part, theirs["tick"])
        if not first:
            shots += len([x for x in theirs["actors"] if x["name"] is None])
            kinds.add(theirs["weapons"][0])
    print(f"{level} {seed}: {len(original)} ticks,", "equal" if not first else f"first differences {first}",
          f"(until then {shots} places of nameless actors, special weapons {sorted(kinds - {0})})")
    return 1 if first else 0


if __name__ == "__main__":
    sys.exit(main())
