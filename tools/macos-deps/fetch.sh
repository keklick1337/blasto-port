#!/usr/bin/env bash
# Fetch MoltenVK, Vulkan over Metal, for the macOS packages: the release of the Khronos Group (Apache-2.0; for both
# processors, macOS 12 and newer), pinned by its version and hashes, into third_party/deps/moltenvk (ignored by git).
# OpenGL is the system's own, and SDL3 comes from tools/deps/fetch.sh.
#
# Usage: tools/macos-deps/fetch.sh
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEST="$ROOT/third_party/deps/moltenvk"
VERSION=v1.4.2
URL="https://github.com/KhronosGroup/MoltenVK/releases/download/$VERSION/MoltenVK-macos.tar"
ARCHIVE_SHA256=f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e
DYLIB_SHA256=aef00b13bcc808adf15b85bef9ae67393d92be7ed5dfe41cad16fa809e4a4c5f
INSIDE=MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib

# is_sha256 FILE HASH
is_sha256() {
    python3 -I -c 'import hashlib, sys; sys.exit(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest() != sys.argv[2])' \
        "$1" "$2" 2>/dev/null
}

if is_sha256 "$DEST/libMoltenVK.dylib" "$DYLIB_SHA256" && [[ -f "$DEST/LICENSE" ]]; then
    echo "fetch: MoltenVK $VERSION is there"
    exit 0
fi
rm -rf "$DEST" "$DEST.new"
mkdir -p "$DEST.new"
trap 'rm -rf "$DEST.new"' EXIT
echo "fetch: MoltenVK $VERSION"
curl -fsSL --retry 3 -o "$DEST.new/archive.tar" "$URL"
is_sha256 "$DEST.new/archive.tar" "$ARCHIVE_SHA256" || { echo "fetch: MoltenVK: the archive is not the pinned one" >&2; exit 1; }
tar -xf "$DEST.new/archive.tar" -C "$DEST.new" MoltenVK/LICENSE "$INSIDE"
is_sha256 "$DEST.new/$INSIDE" "$DYLIB_SHA256" || { echo "fetch: MoltenVK: the library is not the pinned one" >&2; exit 1; }
mkdir -p "$DEST"
mv "$DEST.new/$INSIDE" "$DEST.new/MoltenVK/LICENSE" "$DEST/"
echo "fetch: MoltenVK in $DEST"
