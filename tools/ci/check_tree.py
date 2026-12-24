#!/usr/bin/env python3
"""Check the files git tracks: nothing of a game disc, nothing that belongs elsewhere, versions and links that agree.

  check_tree.py [--data gamedata/convert]     with an import, no tracked file may be one of its files
"""

import hashlib
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# Formats of the disc and of what is made of it, wherever they lie.
GAME_SUFFIX = re.compile(
    r"\.(bin|cue|iso|img|chd|blf|bof|gp|tim|tms|str|xa|vab|vag|vh|vb|seq|sep|exe|psx|key|snap|wav|ogg|mp3|flac|mp4|glb|gltf"
    r"|lfs|dds|sav|mcr|mcd|zip|7z|rar|gz|xz)$", re.IGNORECASE)
GAME_PATH = re.compile(r"^(data|disks?|\.tmp|build[^/]*|gamedata/(convert|raw))/")
# Pictures and fonts are named one by one: a screenshot of the game shows Sony's work, and only the owner adds one.
BINARY = re.compile(r"^(assets/icon/(app_\d+\.png|app\.ico)|docs/images/(space-port|teleporter|dunes|depths|spire|fortress|alienville|controls)\.jpg|third_party/fonts/[\w-]+/[\w-]+\.(ttf|otf))$")
# Names of the game the engine was written for do not belong here, except where its origin is told.
FOREIGN = re.compile(rb"konami|silent.?hill|harry mason|cybil|SL[UPE]S-?00707", re.IGNORECASE)
FOREIGN_OK = {"AGENTS.md", "README.md", "COPYRIGHT.md", "CMakeLists.txt", "docs/ARCHITECTURE.md", "docs/ENGINE.md",
              "docs/PORTING.md", "docs/EDITOR.md", "docs/EDITOR-PANELS.md", "CHANGELOG.md",
              "tools/ci/check_tree.py"}
MACHINE = re.compile(rb"/home/(?!runner\b)[a-z][\w-]*/|C:\\Users\\", re.IGNORECASE)
MACHINE_OK = {"AGENTS.md"}
LARGEST = 1_000_000


def git(*arguments):
    return subprocess.run(["git", "-C", ROOT, *arguments], capture_output=True, check=True).stdout


def imported_hashes(data):
    found = {}
    for directory, _, files in os.walk(data):
        for name in files:
            path = os.path.join(directory, name)
            size = os.path.getsize(path)
            if 64 <= size <= 4 * LARGEST:
                found.setdefault(size, []).append(path)
    return found


def main(argv):
    data = argv[2] if len(argv) == 3 and argv[1] == "--data" else None
    if len(argv) > 1 and data is None:
        sys.exit(__doc__)
    problems = []
    imported = imported_hashes(data) if data else {}
    names = [n for n in git("ls-files", "-z").decode().split("\0") if n]
    texts = {}
    for name in names:
        path = os.path.join(ROOT, name)
        if not os.path.isfile(path):
            continue  # being removed
        with open(path, "rb") as f:
            content = f.read()
        ours = not name.startswith("third_party/")
        if GAME_SUFFIX.search(name) or GAME_PATH.match(name):
            problems.append(f"{name}: a kind of file that is not kept here")
        if b"\0" in content[:8000] and not BINARY.match(name):
            problems.append(f"{name}: a binary file")
        if ours and len(content) > LARGEST:
            problems.append(f"{name}: {len(content)} bytes")
        for other in imported.get(len(content), []):
            with open(other, "rb") as f:
                if hashlib.sha256(f.read()).digest() == hashlib.sha256(content).digest():
                    problems.append(f"{name}: is {other} of the import")
        if not ours:
            continue
        if name not in FOREIGN_OK and (found := FOREIGN.search(content)):
            problems.append(f"{name}: names \"{found.group().decode()}\"")
        if name not in MACHINE_OK and (found := MACHINE.search(content)):
            problems.append(f"{name}: a path of somebody's machine, {found.group().decode()}")
        if name.endswith(".md"):
            texts[name] = content.decode()

    # Links between the documents.
    for name, text in texts.items():
        for target in re.findall(r"\]\(([^)#\s]+)(?:#[^)]*)?\)", text):
            if "://" in target or target.startswith("mailto:"):
                continue
            if not os.path.exists(os.path.join(ROOT, os.path.dirname(name), target)):
                problems.append(f"{name}: the link {target} leads nowhere")

    with open(os.path.join(ROOT, "VERSION"), encoding="utf-8") as f:
        version = f.read().strip()
    if f"\n## {version}\n" not in texts.get("CHANGELOG.md", ""):
        problems.append(f"CHANGELOG.md has no heading for {version}")
    if version not in texts.get("README.md", ""):
        problems.append(f"README.md does not name {version}")

    for problem in problems:
        print("check_tree: " + problem, file=sys.stderr)
    if problems:
        sys.exit(1)
    print(f"check_tree: {len(names)} files, {version}")


main(sys.argv)
