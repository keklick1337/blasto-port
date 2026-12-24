#!/usr/bin/env python3
"""Whole levels in the original and in the port, tick by tick, with somebody who presses buttons at random.

    python3 tests/lockstep/levels.py BUILD_DIR ALL|LEVEL[,LEVEL...] [SEED] [TICKS]
    python3 tests/lockstep/levels.py BUILD_DIR LEVEL --input FILE [TICKS]

The original writes down what the disc brings when (tools/oracle/load_plan.py) and the port waits for the same.
Everything a trace holds has to be equal: the seed of rand(), the game, the player, his camera and all actors with
their fields, in the same order. Files go to .tmp/lockstep. Without a disc (BLASTO_DISC) or game data (BUILD_DIR/gamedata,
or the folder above BLASTO_DATA) nothing is tested and the exit code is 77.
"""
import json
import os
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/oracle"))
SKIPPED = 77
# Without the gallery (BABES.EXE) and the two test levels, which are not on the disc.
LEVELS = ("SPORT1,SPORT2,SPORT3,DESERT1,DESRTANT,DESRTSWM,CITY1,CITY3,SPIRE1,FORT1,FORT5,FORT7,FORT8,DES2ANT1,DES2ANT2,"
          "DES2SWM1,DES2SWM2,DES2SWM3,SWP2DES1,FRT7TO1,SPR2FRT,JET2CIT,CIT2JET,CIT2SEWR,SEW2SPIR,FRT2RCV,FRT2LCV,FRT2THN,"
          "SP3TOSWP,DES2CIT,SWPTOEND")
UP, RIGHT, DOWN, LEFT = 0x1000, 0x2000, 0x4000, 0x8000
L2, R2, L1, R1, TRIANGLE, CIRCLE, CROSS, SQUARE = 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80
WAYS = [UP, UP | LEFT, UP | RIGHT, LEFT, RIGHT, DOWN, 0], [8, 3, 3, 2, 2, 2, 2]
CHANCES = {CROSS: .25, SQUARE: .4, CIRCLE: .15, TRIANGLE: .1, L1: .08, R1: .12, L2: .08, R2: .1}
# Addresses of the original mean nothing in the port. Only one side notes sounds the same way.
NOT_COMPARED = {"addr", "parent", "sound", "levels", "nested"}


def keys(seed, ticks):
    rng, lines, tick = random.Random(seed), [], 0
    while tick < ticks:
        buttons = rng.choices(*WAYS)[0]
        for button, chance in CHANCES.items():
            if rng.random() < chance:
                buttons |= button
        tapped = rng.choice([CROSS, SQUARE, CIRCLE, TRIANGLE]) if rng.random() < .4 else 0
        for i in range(rng.randint(3, 50)):
            lines.append(f"{tick} {buttons ^ (tapped if i % 6 < 3 else 0):04x}")
            tick += 1
    return "\n".join(lines[:ticks]) + "\n"


def differences(theirs, ours, where=""):
    """The names of all values that are not equal, with both of them."""
    if isinstance(theirs, dict) and isinstance(ours, dict):
        found = []
        for key in theirs:
            if key == "camera":  # an address or none
                found += [] if bool(theirs[key]) == bool(ours.get(key)) else [f"{where}camera: only one has it"]
            elif key not in NOT_COMPARED:
                found += differences(theirs[key], ours.get(key), f"{where}.{key}" if where else key)
        return found
    if isinstance(theirs, list) and isinstance(ours, list) and theirs and isinstance(theirs[0], dict):
        if len(theirs) != len(ours):
            return [f"{where}: {len(theirs)} and not {len(ours)}"]
        return [d for i, (a, b) in enumerate(zip(theirs, ours))
                for d in differences(a, b, f"{where}[{i} {a.get('name')}]")]
    return [] if theirs == ours else [f"{where}: {theirs} and not {ours}"]


def original(level, script, ticks, plan):
    from load_plan import Recorder
    from oracle import Oracle, OracleError
    lines = []
    with Oracle() as o:
        o.start_level(level)
        recorder = Recorder(o)
        o.input_script(script)
        for _ in range(ticks):
            try:
                o.run()
            except OracleError as fault:  # there are ways to crash the original
                print(f"{level}: the original stops in tick {len(lines) + 1}: {str(fault).splitlines()[0]}")
                break
            if o.exe != "BLASTO":  # back to the title or on to the gallery, another program
                break
            lines.append(o.trace())
            recorder.ticked()
        else:
            recorder.look()
        plan.write_text("\n".join(recorder.lines) + "\n")
    return lines


def compare(build, gamedata, level, name, script, ticks):
    folder = ROOT / ".tmp/lockstep"
    folder.mkdir(parents=True, exist_ok=True)
    files = {kind: folder / f"{level}_{name}.{kind}" for kind in ("txt", "loads", "original", "port")}
    files["txt"].write_text(script)
    theirs = original(level, script, ticks, files["loads"])
    files["original"].write_text("".join(json.dumps(line) + "\n" for line in theirs))
    run = subprocess.run([build / "tests/lockstep/play_level", gamedata, level, str(ticks), files["port"],
                          files["txt"], files["loads"]], capture_output=True, text=True)
    if run.returncode != 0:
        return f"{level} {name}: the port gave up: {run.stderr.strip()[-300:]}", False
    ours = {line["tick"]: line for line in map(json.loads, files["port"].open())}
    # A tick in which a menu or a scene ran a loop of its own is not in the port's trace.
    ticks_compared = [line for line in theirs if not line.get("nested") and line["tick"] in ours]
    waits = {line["tick"] for line in theirs if line.get("nested")}
    for line in ticks_compared:
        if line["tick"] + 1 in waits:  # the original is already in the loop that waits or shows the map
            line.pop("frame")
            line.pop("paused")
        if found := differences(line, ours[line["tick"]]):
            return f"{level} {name}: differs from tick {line['tick']}: " + "; ".join(found[:6]), False
    return f"{level} {name}: {len(ticks_compared)} of {ticks} ticks compared, all equal", len(ticks_compared) > 0


def main():
    options = sys.argv[1:]
    script = None
    if "--input" in options:
        at = options.index("--input")
        script = Path(options[at + 1])
        del options[at:at + 2]
        options.insert(2, script.stem)
    if len(options) > 1 and options[1] == "ALL":
        options[1] = LEVELS
    if len(options) < 2 or (script and "," in options[1]):
        sys.exit(__doc__)
    build, levels = Path(options[0]).resolve(), options[1].split(",")
    seed = options[2] if len(options) > 2 else "1"
    ticks = int(options[3]) if len(options) > 3 else 600
    gamedata = Path(os.environ["BLASTO_DATA"]).parent if "BLASTO_DATA" in os.environ else build / "gamedata"
    if not os.environ.get("BLASTO_DISC") or not (gamedata / "convert/version.json").exists():
        print("skipped: no BLASTO_DISC or no imported game data")
        return SKIPPED
    if len(levels) > 1:
        # A process each: the machine of the original is not made for threads.
        runs = [[sys.executable, __file__, str(build), level, *options[2:]] for level in levels]
        with ThreadPoolExecutor(os.cpu_count()) as pool:
            done = list(pool.map(lambda run: subprocess.run(run, capture_output=True, text=True), runs))
        print("".join(run.stdout + run.stderr[-500:] for run in done), end="")
        return max(run.returncode for run in done)
    text = script.read_text() if script else keys(f"{seed}-{levels[0]}", ticks)
    message, equal = compare(build, gamedata, levels[0], seed, text, ticks)
    print(message)
    return 0 if equal else 1


if __name__ == "__main__":
    sys.exit(main())
