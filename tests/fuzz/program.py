#!/usr/bin/env python3
"""Drives the whole program at random without a window and looks for crashes, reports of sanitizers and failed scripts.

    python3 tests/fuzz/program.py <build folder with imported data> [--seeds 1:20] [--frames 6000] [--jobs 4]

Keys, mouse, levels, screens, saves and settings come from a file of console lines (.tmp/fuzz/<seed>.txt), so a run that
failed can be made again: BlastoPC --exec "exec <file>" --frames N. Best with a build with sanitizers.
"""
import argparse
import concurrent.futures
import os
import pathlib
import random
import re
import subprocess

LEVELS = ("SPORT1 SPORT2 SPORT3 BABES DESERT1 DESRTANT DESRTSWM CITY1 CITY3 SPIRE1 FORT1 FORT5 FORT7 FORT8 DES2ANT1 DES2ANT2 "
          "DES2SWM1 DES2SWM2 DES2SWM3 SWP2DES1 FRT7TO1 SPR2FRT JET2CIT CIT2JET CIT2SEWR SEW2SPIR FRT2RCV FRT2LCV FRT2THN "
          "SP3TOSWP DES2CIT SWPTOEND").split()
KEYS = ("W W W W A D S Space Space Q E F R C Mouse1 Mouse1 Mouse1 Mouse2 Mouse3 Tab Escape Return Up Down Left Right "
        "'Left Shift' 'Left Ctrl' Backspace Delete M P pad:a pad:b pad:x pad:y pad:start pad:back").split(" ")
KEYS = re.findall(r"'[^']+'|\S+", " ".join(KEYS))
SCREENS = "boot title options sound speech controls load credits setup".split()
SETTINGS = {
    "aspect": ["auto", "4:3", "16:9", "21:9", "1:9", "9:1", "0:0", "x"],
    "render_height": ["0", "240", "1", "480", "1080"],
    "render_scale": ["0.25", "0.5", "1", "2"],
    "msaa": ["0", "2", "3", "4", "8"],
    "hdr": ["0", "1"],
    "texture_filtering": ["nearest", "bilinear", "trilinear", "anisotropic"],
    "anisotropy": ["1", "4", "16"],
    "smooth_scaling": ["0", "1"],
    "smooth_text": ["0", "1"],
    "draw_distance": ["1", "2.5", "10"],
    "distance_fade": ["0", "1"],
    "clear_glass": ["0", "1"],
    "look": ["none", "crt", "scanlines", "vignette", "grade", "grain", "sharpen", "retro", "cinematic"],
    "tonemap": ["none", "reinhard", "aces", "filmic"],
    "fxaa": ["0", "1"],
    "bloom": ["0", "1.5"],
    "gamma": ["0.4", "1", "2.5"],
    "mono": ["0", "1"],
    "language": ["en", "ru", "xx"],
    "show_fps": ["0", "1", "2", "3"],
    "console_scale": ["0", "1", "8"],
    "control_style": ["modern", "original"],
    "invert_look": ["0", "1"],
    "invert_swim": ["0", "1"],
    "autosave": ["0", "1"],
    "health_display": ["0", "1"],
    "verbosity": ["0", "5", "10"],
    "volume_music": ["0", "50", "100"],
    "volume_effects": ["0", "100"],
    "vsync": ["on", "off", "adaptive"],
}
WEAPONS = "rapid flame seeker aliens ice nuke mega".split()


def quoted(key):
    return '"' + key.strip("'") + '"'


def lines(rng, frames):
    out, used = [], 0
    out.append(f"level {rng.choice(LEVELS)}" if rng.random() < 0.8 else f"screen {rng.choice(SCREENS)}")
    while used < frames:
        what = rng.random()
        if what < 0.62:
            for _ in range(rng.randint(1, 3)):
                out.append(f"key {quoted(rng.choice(KEYS))} {rng.choice([1, 2, 5, 20, 60, 90])}")
        elif what < 0.74:
            out.append(f"mouse {rng.randint(-600, 600)} {rng.randint(-300, 300)}")
        elif what < 0.80:
            name = rng.choice(list(SETTINGS))
            out.append(f"set {name} {rng.choice(SETTINGS[name])}")
        elif what < 0.83:
            out.append(f"level {rng.choice(LEVELS)}")
        elif what < 0.845:
            out.append(f"screen {rng.choice(SCREENS)}")
        elif what < 0.875:
            out.append("save")
        elif what < 0.90:
            out.append(rng.choice(["load", "load auto", "load 0001", "load 0002"]))
        elif what < 0.92:
            out.append(f"window {rng.choice([1, 64, 320, 640, 853, 1280, 1920])} {rng.choice([1, 48, 240, 480, 720, 1080])}")
        elif what < 0.94:
            out.append(f"give {rng.choice(WEAPONS)}")
        elif what < 0.955:
            out.append(f"go {rng.randint(-60000, 60000)} {rng.randint(-8000, 8000)} {rng.randint(-60000, 60000)}")
        elif what < 0.965:
            out.append(rng.choice(["noclip", "god", "fly", "pause", "pause", "panels", "wireframe 1", "wireframe 0", "console"]))
        elif what < 0.975:
            out.append(rng.choice(["preset original", "preset enhanced", "preset cinematic", "preset crt", "fullscreen"]))
        elif what < 0.98:
            out.append(f"speed {rng.choice([0.05, 1, 1, 4, 20])}")
        elif what < 0.985:
            out.append(rng.choice(["lua game.player.health = 1", "lua game.player.health = 0", "lua game.air = 0",
                                   "lua error('x')", "lua while true do end", "lua return self.nothing"]))
        wait = rng.choice([0, 1, 2, 3, 10, 30, 60])
        if wait:
            out.append(f"wait {wait}")
        used += max(wait, 0) + 0.2
    return out


# What a run may say: the errors above are asked for.
HARMLESS = re.compile(r"lua (error|while|return)|not a |no saved game|no such|nothing to save|no game is running|no camera|"
                      r"not 1 of|a value of|screen |fullscreen:")
BAD = re.compile(r"AddressSanitizer|runtime error|Assertion|terminate called|E script|script .* is stopped|Segmentation|"
                 r"LeakSanitizer")


def run(build, work, seed, frames, extra):
    rng = random.Random(seed)
    script = work / f"{seed}.txt"
    script.write_text("\n".join(lines(rng, frames)) + "\n")
    user = work / f"user{seed}"
    environment = dict(os.environ, SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy")
    # The graphics driver keeps some memory of its own.
    environment.setdefault("ASAN_OPTIONS", "detect_leaks=0")
    environment.setdefault("UBSAN_OPTIONS", "print_stacktrace=1")
    command = [str(build / "BlastoPC"), "--user-dir", str(user), "--exec", f"exec {script}", "--frames", str(frames), *extra]
    try:
        done = subprocess.run(command, env=environment, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=1800)
        code, text = done.returncode, done.stdout.decode(errors="replace")
    except subprocess.TimeoutExpired as error:
        code, text = "timeout", (error.stdout or b"").decode(errors="replace")
    (work / f"{seed}.log").write_text(text)
    bad = [line for line in text.splitlines() if BAD.search(line) and not HARMLESS.search(line)]
    return seed, code, bad


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("build", type=pathlib.Path)
    parser.add_argument("--seeds", default="1:8", help="first:last")
    parser.add_argument("--frames", type=int, default=6000)
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--work", type=pathlib.Path, default=pathlib.Path(".tmp/fuzz"))
    parser.add_argument("extra", nargs="*", help="more options for BlastoPC, after --")
    options = parser.parse_args()
    options.work = options.work.absolute()
    options.work.mkdir(parents=True, exist_ok=True)
    first, last = map(int, options.seeds.split(":"))
    failures = 0
    with concurrent.futures.ThreadPoolExecutor(options.jobs) as pool:
        jobs = [pool.submit(run, options.build.absolute(), options.work, seed, options.frames, options.extra)
                for seed in range(first, last + 1)]
        for job in concurrent.futures.as_completed(jobs):
            seed, code, bad = job.result()
            if code == 0 and not bad:
                continue
            failures += 1
            print(f"seed {seed}: exit {code}", *bad[:4], sep="\n    ", flush=True)
    print(f"{last - first + 1} runs of {options.frames} frames, {failures} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
