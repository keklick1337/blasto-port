#!/usr/bin/env bash
# Fetch what a release build links and the repository does not carry: the sources of SDL3, at a pinned version, into
# third_party/SDL3 (ignored by git). The build then compiles SDL3 into the program (docs/BUILDING.md), so a package
# needs no library of it beside the program and none from the player's system.
#
# The tag must resolve to the commit named here: a moved release fails instead of silently building something else.
#
# Usage: tools/deps/fetch.sh [folder]        (default third_party/SDL3; give it to CMake with -DSH_SDL3_SOURCE=)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEST="${1:-$ROOT/third_party/SDL3}"
REPO=https://github.com/libsdl-org/SDL.git
TAG=release-3.4.18
COMMIT=829a65d769d935c4852f8159e964312c0957260a

if [[ "$(cat "$DEST/.fetched" 2>/dev/null)" == "$TAG $COMMIT" ]]; then
    echo "fetch: SDL3 $TAG is there"
    exit 0
fi
if [[ -e "$DEST" && ! -e "$DEST/.fetched" ]]; then
    echo "fetch: $DEST exists and was not made by this script; remove it or name another folder" >&2
    exit 1
fi
rm -rf "$DEST" "$DEST.new"
mkdir -p "$(dirname "$DEST")"
echo "fetch: SDL3 $TAG"
git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$TAG" "$REPO" "$DEST.new"
got="$(git -C "$DEST.new" rev-parse HEAD)"
if [[ "$got" != "$COMMIT" ]]; then
    echo "fetch: SDL3: the tag $TAG is $got, expected $COMMIT" >&2
    rm -rf "$DEST.new"
    exit 1
fi
rm -rf "$DEST.new/.git"
echo "$TAG $COMMIT" >"$DEST.new/.fetched"
mv "$DEST.new" "$DEST"
echo "fetch: SDL3 in $DEST"
