#!/usr/bin/env bash
# Make a package of a finished release build (docs/BUILDING.md, "Packages"): the program, what it needs beside it, the
# guides and the license texts. gamedata/ is taken from the files git tracks, never from the build folder, so what an
# import wrote there cannot get in; tools/ci/check_package.py refuses the archive if anything of a disc is in it anyway.
#
# Usage: tools/ci/package.sh <build-dir> <linux|windows|macos> [<out-dir>]
#   writes <out-dir>/BlastoPC-<version>-<platform>-<x86_64|arm64>.{tar.gz,zip} and, for reading crash reports,
#   <out-dir>/symbols/ the same name with .debug.xz (macOS: .dSYM.tar.xz)
#   BL_PACKAGE_RUN=1 also starts the packaged program with --version and --help (Windows: under wine).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="$(cd "${1:?build folder}" && pwd)"
PLATFORM="${2:?linux, windows or macos}"
OUT="${3:-$ROOT/.tmp/release/dist}"
CHECK="$ROOT/tools/ci/check_package.py"

case "$PLATFORM" in
    linux)   EXE=BlastoPC;     TOOL="" ;;
    windows) EXE=BlastoPC.exe; TOOL=x86_64-w64-mingw32- ;;
    macos)   EXE=BlastoPC;     TOOL="" ;;
    *) echo "package: unknown platform $PLATFORM" >&2; exit 2 ;;
esac
[[ -f "$BUILD/$EXE" ]] || { echo "package: no $BUILD/$EXE" >&2; exit 1; }
grep -q '^SH_RELEASE:BOOL=ON' "$BUILD/CMakeCache.txt" || { echo "package: $BUILD was not configured with -DSH_RELEASE=ON" >&2; exit 1; }
SDL="$(sed -n 's/^SH_SDL3_SOURCE:[A-Z]*=//p' "$BUILD/CMakeCache.txt")"
[[ -f "$SDL/LICENSE.txt" ]] || { echo "package: the build did not compile SDL3 in (tools/deps/fetch.sh)" >&2; exit 1; }

MOLTENVK="$ROOT/third_party/deps/moltenvk"
[[ "$PLATFORM" != macos || -f "$MOLTENVK/libMoltenVK.dylib" ]] || { echo "package: no MoltenVK (tools/macos-deps/fetch.sh)" >&2; exit 1; }

VERSION="$(head -n 1 "$ROOT/VERSION" | tr -d '[:space:]')"
case "$PLATFORM" in
    windows) ARCH=x86_64 ;;
    macos) ARCH="$(lipo -archs "$BUILD/$EXE" | tr -d ' ')" ;;
    # The machine field of the ELF header.
    linux) case "$(od -An -tx1 -j18 -N1 "$BUILD/$EXE" | tr -d ' ')" in 3e) ARCH=x86_64 ;; b7) ARCH=arm64 ;; *) ARCH= ;; esac ;;
esac
[[ "$ARCH" == x86_64 || "$ARCH" == arm64 ]] || { echo "package: $BUILD/$EXE is for another processor ($ARCH)" >&2; exit 1; }
NAME="BlastoPC-$VERSION-$PLATFORM-$ARCH"
mkdir -p "$OUT/symbols"
OUT="$(cd "$OUT" && pwd)"
STAGE="$OUT/$NAME"
rm -rf "$STAGE"
mkdir -p "$STAGE/licenses" "$STAGE/docs" "$STAGE/mods"

# The program, and what addr2line needs for its crash reports beside the package.
if [[ "$PLATFORM" == macos ]]; then
    rm -rf "$OUT/symbols/$NAME.dSYM"
    # From the build folder: the program names the object files, which have the line numbers, from there.
    (cd "$BUILD" && dsymutil "$EXE" -o "$OUT/symbols/$NAME.dSYM")
    (cd "$OUT/symbols" && COPYFILE_DISABLE=1 tar -cJf "$NAME.dSYM.tar.xz" "$NAME.dSYM" && rm -rf "$NAME.dSYM")
    # strip breaks the signature of the linker, and Apple silicon starts nothing without one: signed again, ad hoc.
    strip -S -x -o "$STAGE/$EXE" "$BUILD/$EXE"
    codesign --force --sign - "$STAGE/$EXE"
    # Vulkan over Metal for "renderer = vulkan"; the program looks for it beside itself.
    cp "$MOLTENVK/libMoltenVK.dylib" "$STAGE/"
else
    "${TOOL}objcopy" --only-keep-debug "$BUILD/$EXE" "$OUT/symbols/$NAME.debug"
    xz -T4 -f "$OUT/symbols/$NAME.debug"
    "${TOOL}strip" --strip-unneeded -o "$STAGE/$EXE" "$BUILD/$EXE"
fi
chmod 755 "$STAGE/$EXE"

# Its own files: exactly what git tracks.
while IFS= read -r -d '' file; do
    mkdir -p "$STAGE/$(dirname "$file")"
    cp "$ROOT/$file" "$STAGE/$file"
done < <(git -C "$ROOT" ls-files -z -- assets/gamecontrollerdb.txt 'assets/icon/*.png' gamedata)

for guide in README.md CHANGELOG.md COPYRIGHT.md docs/{PLAYING,EDITOR,EDITOR-PANELS,MODDING,FORMATS,SCRIPTING}.md; do cp "$ROOT/$guide" "$STAGE/$guide"; done
# The screenshots stay in the repository.
sed '/^<table>$/,/^<\/table>$/d' "$ROOT/README.md" >"$STAGE/README.md"
cp "$ROOT/tools/ci/notices/mods.txt" "$STAGE/mods/README.txt"
cp "$ROOT/LICENSE" "$STAGE/LICENSE.txt"

# Licenses of everything inside the program.
LIC="$STAGE/licenses"
cp "$ROOT"/assets/licenses/* "$LIC/"
cp "$ROOT/tools/ci/notices/$PLATFORM-runtime.txt" "$LIC/NOTICE-compiler-runtime.txt"
if [[ "$PLATFORM" == macos ]]; then
    cp "$MOLTENVK/LICENSE" "$LIC/LICENSE-MoltenVK.txt"
else
    cp "$ROOT/tools/ci/notices/COPYING.RUNTIME.txt" "$LIC/LICENSE-GCC-runtime-exception.txt"
fi
if [[ "$PLATFORM" == windows ]]; then
    cp "$ROOT/tools/ci/notices/COPYING.MinGW-w64-runtime.txt" "$LIC/LICENSE-MinGW-w64-runtime.txt"
    cp "$ROOT/tools/ci/notices/COPYING.winpthreads.txt" "$LIC/LICENSE-winpthreads.txt"
fi
cp "$SDL/LICENSE.txt" "$LIC/LICENSE-SDL3.txt"
cp "$SDL/src/hidapi/LICENSE-bsd.txt" "$LIC/LICENSE-hidapi.txt"
cp "$SDL/src/video/yuv2rgb/LICENSE" "$LIC/LICENSE-yuv2rgb.txt"
cp "$ROOT/third_party/fonts/inter/OFL.txt" "$LIC/LICENSE-Inter-OFL.txt"
cp "$ROOT/third_party/fonts/jetbrains-mono/OFL.txt" "$LIC/LICENSE-JetBrainsMono-OFL.txt"
cp "$ROOT/third_party/fonts/noto-sans/OFL.txt" "$LIC/LICENSE-NotoSans-OFL.txt"
cp "$ROOT/third_party/volk/LICENSE.md" "$LIC/LICENSE-volk.txt"
cp "$ROOT/third_party/vma/LICENSE.txt" "$LIC/LICENSE-VulkanMemoryAllocator.txt"
cp "$ROOT/third_party/vulkan-headers/LICENSES/Apache-2.0.txt" "$LIC/LICENSE-Vulkan-Headers-Apache-2.0.txt"
cp "$ROOT/third_party/vulkan-headers/LICENSES/MIT.txt" "$LIC/LICENSE-Vulkan-Headers-MIT.txt"

# Libraries that carry their notice inside the source: from the Nth line with the pattern to the end of its comment.
notice() {
    local out="$1" file="$2" pattern="$3" nth="${4:-1}"
    awk -v pat="$pattern" -v nth="$nth" '
        !on && $0 ~ pat && ++seen == nth { on = 1 }
        on { print; if ($0 ~ /\*\//) exit }' "$ROOT/$file" >"$LIC/$out"
    [[ -s "$LIC/$out" ]] || { echo "package: no notice found in $file" >&2; exit 1; }
}
notice LICENSE-lua.txt   third_party/lua/src/lua.h           'Copyright [(]C[)] 1994-' 2
notice LICENSE-miniz.txt third_party/miniz/src/miniz.c       'Copyright 2013-2014 RAD'
notice LICENSE-stb.txt   third_party/stb/include/stb_image.h '^This software is available under 2 licenses'
notice LICENSE-cgltf.txt third_party/cgltf/include/cgltf.h   'Copyright [(]c[)] 2018-2021 Johannes'

# The time of the commit for every file: the same sources give the same archive.
STAMP="$(git -C "$ROOT" log -1 --format=%ct)"
# touch -d is not the same everywhere, -t is.
STAMP="$(python3 -I -c 'import sys, time; print(time.strftime("%Y%m%d%H%M.%S", time.gmtime(int(sys.argv[1]))))' "$STAMP")"
TZ=UTC find "$STAGE" -exec touch -h -t "$STAMP" {} +
cd "$OUT"
if [[ "$PLATFORM" == windows ]]; then
    ARCHIVE="$NAME.zip"
    rm -f "$ARCHIVE"
    find "$NAME" | LC_ALL=C sort | TZ=UTC zip -q9X "$ARCHIVE" -@
elif [[ "$PLATFORM" == macos ]]; then
    ARCHIVE="$NAME.tar.gz"
    COPYFILE_DISABLE=1 tar --uid 0 --gid 0 --no-mac-metadata -cf - "$NAME" | gzip -9n >"$ARCHIVE"
else
    ARCHIVE="$NAME.tar.gz"
    tar --sort=name --owner=0 --group=0 --numeric-owner -cf - "$NAME" | gzip -9n >"$ARCHIVE"
fi
rm -rf "$STAGE"

run=()
[[ "${BL_PACKAGE_RUN:-0}" == 1 ]] && run=(--run)
python3 -I "$CHECK" "$OUT/$ARCHIVE" "$PLATFORM" --hide "$ROOT" --hide "$BUILD" --hide "${HOME:-/root}/" ${run[@]+"${run[@]}"}
echo "package: $OUT/$ARCHIVE ($(du -h "$ARCHIVE" | cut -f1))"
