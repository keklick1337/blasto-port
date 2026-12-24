#!/usr/bin/env bash
# Pack examples/mods into one archive a player unpacks into the folder of the program: mods/<id>/... Every mod.json is
# read first, and its "id" has to be the name of the folder. Pictures the repository does not keep are drawn here.
#
# Usage: tools/ci/package_mods.sh [<out-dir>]       writes <out-dir>/BlastoPC-<version>-example-mods.zip
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:-$ROOT/.tmp/release/dist}"
VERSION="$(head -n 1 "$ROOT/VERSION" | tr -d '[:space:]')"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

# What git tracks, so that nothing a mod drew or copied into its folder comes along.
git -C "$ROOT" ls-files -z -- examples/mods | (cd "$ROOT" && xargs -0 cp --parents -t "$STAGE")
mv "$STAGE/examples/mods" "$STAGE/mods"
rm -rf "$STAGE/examples" "$STAGE/mods/README.md"
while IFS= read -r script; do
    python3 -I "$script" >/dev/null
    rm "$script"
done < <(find "$STAGE/mods" -name 'make_*.py')
cp "$ROOT/tools/ci/notices/example-mods.txt" "$STAGE/mods/EXAMPLES.txt"

python3 -I - "$STAGE/mods" "$STAGE/mods/EXAMPLES.txt" <<'PY'
import json, pathlib, sys
root, listed = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]).read_text(encoding="utf-8")
problems, count = [], 0
for path in sorted(root.rglob("*.json")):
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except ValueError as error:
        problems.append(f"{path.relative_to(root)}: {error}")
        continue
    if path.name == "mod.json" and data.get("id") != path.parent.name:
        problems.append(f"{path.relative_to(root)}: the id is {data.get('id')!r}, the folder {path.parent.name!r}")
for folder in sorted(p for p in root.iterdir() if p.is_dir()):
    count += 1
    if not (folder / "mod.json").is_file():
        problems.append(f"{folder.name}: no mod.json")
    if not any(p.is_file() and p.name != "mod.json" for p in folder.rglob("*")):
        problems.append(f"{folder.name}: nothing but its mod.json")
    if folder.name not in listed:
        problems.append(f"{folder.name}: not in tools/ci/notices/example-mods.txt")
for problem in problems:
    print("package_mods: " + problem, file=sys.stderr)
sys.exit(1 if problems or not count else 0)
PY

mkdir -p "$OUT"
ARCHIVE="$(cd "$OUT" && pwd)/BlastoPC-$VERSION-example-mods.zip"
rm -f "$ARCHIVE"
STAMP="$(git -C "$ROOT" log -1 --format=%ct)"
find "$STAGE/mods" -exec touch -h -d "@$STAMP" {} +
(cd "$STAGE" && find mods | LC_ALL=C sort | TZ=UTC zip -q9X "$ARCHIVE" -@)
echo "package_mods: $ARCHIVE ($(du -h "$ARCHIVE" | cut -f1))"
