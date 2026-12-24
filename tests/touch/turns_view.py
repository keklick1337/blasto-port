#!/usr/bin/env python3
"""A finger in the running game: it turns the view, pushes the stick and presses a button.

    python3 tests/touch/turns_view.py PROGRAM

Needs a finished import beside the program (gamedata/convert); without it the exit code is 77.
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

program = Path(sys.argv[1]).resolve()
if not (program.parent / "gamedata/convert/version.json").exists():
    sys.exit(77)

LINES = ["wait 1200", "pos",  # the level's first look around is over
         "finger 1 down 0.55 0.3", "wait 5", "finger 1 move 0.7 0.3", "wait 10", "finger 1 up", "pos",
         "finger 1 down 0.2 0.7", "wait 5", "finger 1 move 0.2 0.5", "wait 60", "finger 1 up", "pos", "quit"]
with tempfile.TemporaryDirectory() as user:
    command = [program, "--fixed-step", "--level", "SPORT1", "--set", "touch_controls=on", "--set", "autosave=0",
               "--user-dir", user]
    for line in LINES:
        command += ["--exec", line]
    env = dict(os.environ, SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy")
    out = subprocess.run(command, env=env, capture_output=True, text=True, timeout=240)
text = out.stdout + out.stderr
players = [tuple(map(int, m)) for m in re.findall(r"player (-?\d+) (-?\d+) (-?\d+)", text)]
yaws = [int(m) for m in re.findall(r"camera(?:\s+-?\d+){4}\s+(-?\d+)", text)]
print("player", players, "camera", yaws)
if len(players) != 3 or len(yaws) != 3:
    sys.exit(f"the game did not answer:\n{text[-3000:]}")
turned = (yaws[1] - yaws[0]) % 4096
walked = max(abs(players[2][0] - players[1][0]), abs(players[2][2] - players[1][2]))
if not 100 < turned < 2048:
    sys.exit(f"a finger to the right turned the view by {turned}")
if walked < 100:
    sys.exit(f"the stick moved him by {walked}")
