#!/usr/bin/env python3
"""A level that no disc has: the example mod training_yard, made by its own script and played from start to exit.

    new_level.py BUILD WORK        needs BLASTO_DATA (an import); 77 = skipped

The program runs without a window. Checked: --level by the name of the mod's level, its lift and its exit, the console's
`level`, a save made in it with and without the mod, and that a mod with a wrong list takes no levels away.
"""
import json
import os
import pathlib
import shutil
import subprocess
import sys

SOURCE = pathlib.Path(__file__).resolve().parents[2]
SKIPPED = 77
UP = "1000"
WALK_FROM, TICKS = 200, 480  # the title stands for about 170 ticks


def main():
    build, work = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve()
    data = pathlib.Path(os.environ.get("BLASTO_DATA", SOURCE / ".tmp/conv")).resolve()
    if not (data / "levels.json").is_file():
        print("no imported data (BLASTO_DATA)")
        return SKIPPED
    shutil.rmtree(work, ignore_errors=True)
    user = work / "user"
    (user / "mods").mkdir(parents=True)
    program = work / build.joinpath("BlastoPC").name
    shutil.copy2(build / "BlastoPC", program)
    (work / "assets").symlink_to(build / "assets")
    (work / "gamedata").mkdir()
    (work / "gamedata/text").symlink_to(build / "gamedata/text")
    (work / "gamedata/scripts").symlink_to(SOURCE / "gamedata/scripts")
    (work / "gamedata/convert").symlink_to(data)

    yard = user / "mods/training_yard"
    shutil.copytree(SOURCE / "examples/mods/training_yard", yard, ignore=shutil.ignore_patterns("*.glb", "*.png"))
    subprocess.run([sys.executable, yard / "make_level.py"], check=True, stdout=subprocess.DEVNULL)
    convert = build / "tools/blasto-convert/blasto-convert"
    told = subprocess.run([convert, "check", yard / "convert/levels/YARD.glb"], capture_output=True, text=True)
    wrong = user / "mods/wrong_list"
    (wrong / "convert").mkdir(parents=True)
    (wrong / "mod.json").write_text('{"id": "wrong_list", "name": "Wrong", "version": "1.0.0"}')
    (wrong / "convert/levels.json").write_text('{"levels": [{"number": 0, "name": "MINE"}]}')  # SPORT1 has 0

    def switch(*ids):
        mods = [{"id": id, "enabled": id in ids} for id in ("training_yard", "wrong_list")]
        (user / "load_order.json").write_text(json.dumps({"format": 1, "mods": mods}))

    walk = work / "walk.txt"
    walk.write_text(f"0 0000\n{WALK_FROM} {UP}\n")

    def play(*options, ticks=30):
        trace, log = work / "trace.jsonl", work / "log.txt"
        trace.unlink(missing_ok=True)
        environment = dict(os.environ, SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy")
        run = subprocess.run(
            [program, "--user-dir", user, "--fixed-step", "--ticks", str(ticks), "--trace", trace, "--log-file", log,
             "--input", walk, *options], env=environment, capture_output=True, text=True, timeout=300)
        text = log.read_text() if log.exists() else run.stderr
        lines = [json.loads(line) for line in trace.read_text().splitlines()] if trace.exists() else []
        return lines, text, run.returncode

    failures = []

    def check(what, good):
        print(("ok    " if good else "FAIL  ") + what)
        if not good:
            failures.append(what)

    def heights(lines, name):
        return [a["pos"][1] for line in lines for a in line["actors"] if a["name"] == name and line["level_id"] == 30]

    check("blasto-convert finds nothing wrong with it",
          told.returncode == 0 and "LIFT (YARDLIFT)" in told.stdout and "note" not in told.stdout)
    switch("training_yard", "wrong_list")
    lines, log, _ = play("--level", "yard", ticks=TICKS)
    check("the level is there by its name", bool(lines) and lines[0]["level_id"] == 30)
    lift = heights(lines, "LIFT")
    check("its lift moves up and down", bool(lift) and max(lift) - min(lift) > 1000)
    check("its enemy is there", bool(heights(lines, "COP")))
    walked = [line["player"]["pos"] for line in lines if line["level_id"] == 30]
    check("he stands on its floor", bool(walked) and abs(walked[WALK_FROM - 10][1] + 27) < 8)
    check("he walks up its ramp", bool(walked) and min(p[1] for p in walked) < -640)
    check("its exit leads to SPORT1", bool(lines) and lines[-1]["level_id"] == 0 and lines[-1]["player"]["health"] > 0)
    check("the wrong list is named in the log", "wrong_list" in log and "is left out" in log)

    lines, log, _ = play("--level", "SPORT1", "--exec", "level YARD", "--exec", "save", ticks=60)
    check("the console leads into it", bool(lines) and lines[-1]["level_id"] == 30)
    saves = sorted((user / "saves").glob("*")) if (user / "saves").is_dir() else []
    check("it can be saved", bool(saves))
    if saves:
        lines, _, _ = play("--level", "SPORT1", "--exec", "load")
        check("the save is loaded", bool(lines) and lines[-1]["level_id"] == 30)
        switch()
        lines, log, code = play("--level", "SPORT1", "--exec", "load")
        check("without the mod it is refused and the game goes on",
              code == 0 and bool(lines) and lines[-1]["level_id"] == 0 and "YARD" in log)
    return 1 if failures else 0


sys.exit(main())
