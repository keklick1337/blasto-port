#!/usr/bin/env bash
# Build, test and pack a release: tools/ci/build_release.sh <linux|windows|macos>
#   JOBS          how many compilers at once (all processors)
#   BL_BUILD_DIR  the build folder (.tmp/release/build-<platform>)
#   BL_DIST_DIR   where the package goes (.tmp/release/dist)
#   SH_SDL3_SOURCE  sources of SDL3 (fetched into third_party/SDL3)
# Linux: run it in the container of tools/ci/linux, or the package needs this system's C library.
# Windows: MinGW-w64; the tests run under wine when there is one, in a prefix of their own.
# macOS: on a Mac with the command line tools of Xcode, Ninja and glslang. BL_MACOS_ARCH (arm64 or x86_64) is this
#   machine's; the other one is built on Apple silicon just the same, and Rosetta runs its tests.
#   MACOSX_DEPLOYMENT_TARGET is the oldest system the package runs on (13.3: std::to_chars for floats).
set -euo pipefail

PLATFORM="${1:?linux, windows or macos}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="${BL_BUILD_DIR:-$ROOT/.tmp/release/build-$PLATFORM}"
DIST="${BL_DIST_DIR:-$ROOT/.tmp/release/dist}"
SDL="${SH_SDL3_SOURCE:-$ROOT/third_party/SDL3}"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu)}"
# The checkout may belong to another user than the one of a container.
export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=safe.directory GIT_CONFIG_VALUE_0='*'
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
export HOME="${HOME:-/tmp}"; [[ -w "$HOME" ]] || export HOME=/tmp

options=(-DCMAKE_BUILD_TYPE=Release -DSH_RELEASE=ON -DSH_RHI_SDL3=ON "-DSH_SDL3_SOURCE=$SDL")
if [[ "$PLATFORM" == windows ]]; then
    options+=("-DCMAKE_TOOLCHAIN_FILE=$ROOT/cmake/toolchains/mingw-w64-x86_64.cmake")
elif [[ "$PLATFORM" == macos ]]; then
    export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-13.3}"
    options+=("-DCMAKE_OSX_ARCHITECTURES=${BL_MACOS_ARCH:-$(uname -m)}"
              "-DCMAKE_OSX_DEPLOYMENT_TARGET=$MACOSX_DEPLOYMENT_TARGET")
    "$ROOT/tools/macos-deps/fetch.sh"
elif command -v g++-12 >/dev/null; then
    options+=(-DCMAKE_C_COMPILER=gcc-12 -DCMAKE_CXX_COMPILER=g++-12)
fi

"$ROOT/tools/deps/fetch.sh" "$SDL"
cmake -S "$ROOT" -B "$BUILD" -G Ninja "${options[@]}"
cmake --build "$BUILD" --parallel "$JOBS"

run=1
if [[ "$PLATFORM" == windows ]]; then
    export WINEPREFIX="${WINEPREFIX:-$ROOT/.tmp/release/wineprefix}" WINEDEBUG="${WINEDEBUG:--all}"
    export WINEDLLOVERRIDES="mscoree,mshtml=;winemenubuilder.exe=d;winedbg.exe=d" SDL_AUDIO_DRIVER=dummy PULSE_SERVER=unix:/nonexistent
    if command -v wine >/dev/null; then
        mkdir -p "$WINEPREFIX"
        wineboot -i >/dev/null 2>&1
        # Wine does not pass this variable on from outside: without it a test could be heard.
        wine reg add 'HKCU\Environment' /v SDL_AUDIO_DRIVER /d dummy /f >/dev/null 2>&1
    else
        echo "build_release: no wine: the tests are not run" >&2
        run=0
    fi
fi
# Release folders carry data of a disc only by accident; the tests that need one belong to tools/check.sh.
if (( run )); then env -u BLASTO_DISC -u BLASTO_DATA ctest --test-dir "$BUILD" --parallel "$JOBS" --output-on-failure; fi

BL_PACKAGE_RUN=$run "$ROOT/tools/ci/package.sh" "$BUILD" "$PLATFORM" "$DIST"
