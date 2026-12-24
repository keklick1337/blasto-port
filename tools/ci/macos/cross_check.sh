#!/usr/bin/env bash
# Does the source compile and link for macOS? Answered without a Mac: Zig (0.14 or newer) brings Clang, libc++ and the
# headers of macOS' C library, and builds the program and every test for both processors. What that cannot show: SDL3 is
# only a list of its functions here (its own source needs Apple's frameworks), Xcode's Clang is another version, and
# nothing is run. build-macos.yml on GitHub does the rest.
#
# Usage: tools/ci/macos/cross_check.sh [arm64|x86_64]...     (both)
#   JOBS                 compilers at once (all processors)
#   BL_CROSS_CHECK_DIR   where it works (.tmp/macos-check)
#   SH_SDL3_SOURCE       sources of SDL3 (fetched into third_party/SDL3)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
WORK="${BL_CROSS_CHECK_DIR:-$ROOT/.tmp/macos-check}"
SDL="${SH_SDL3_SOURCE:-$ROOT/third_party/SDL3}"
TARGET=13.3
command -v zig >/dev/null || { echo "cross_check: zig is needed" >&2; exit 2; }
ARCHS=("$@")
(( ${#ARCHS[@]} )) || ARCHS=(arm64 x86_64)
"$ROOT/tools/deps/fetch.sh" "$SDL"
mkdir -p "$WORK/sdl"
WORK="$(cd "$WORK" && pwd)" SDL="$(cd "$SDL" && pwd)"
export ZIG_GLOBAL_CACHE_DIR="$WORK/zig-cache" ZIG_LOCAL_CACHE_DIR="$WORK/zig-cache"

# SDL3 as the linker sees a library of the system: names without code.
{
    echo "--- !tapi-tbd"
    echo "tbd-version: 4"
    echo "targets: [ arm64-macos, x86_64-macos ]"
    echo "install-name: /usr/lib/libSDL3-not-real.dylib"
    echo "exports:"
    echo "  - targets: [ arm64-macos, x86_64-macos ]"
    echo "    symbols: [ $(sed -n 's/^ *\(SDL_[A-Za-z0-9_]*\);$/_\1/p' "$SDL/src/dynapi/SDL_dynapi.sym" | paste -sd, | sed 's/,/, /g') ]"
    echo "..."
} >"$WORK/sdl/libSDL3.tbd"
cat >"$WORK/sdl/SDL3Config.cmake" <<EOF
add_library(SDL3::SDL3 INTERFACE IMPORTED)
set_target_properties(SDL3::SDL3 PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "$SDL/include"
                                            INTERFACE_LINK_LIBRARIES "$WORK/sdl/libSDL3.tbd")
EOF
printf 'set(PACKAGE_VERSION 3.4)\nset(PACKAGE_VERSION_COMPATIBLE TRUE)\n' >"$WORK/sdl/SDL3ConfigVersion.cmake"

for arch in "${ARCHS[@]}"; do
    case "$arch" in arm64) cpu=aarch64 ;; x86_64) cpu=x86_64 ;; *) echo "cross_check: arm64 or x86_64" >&2; exit 2 ;; esac
    tools="$WORK/tools-$arch"
    mkdir -p "$tools"
    for tool in cc c++; do printf '#!/bin/sh\nexec zig %s -target %s-macos.%s "$@"\n' "$tool" "$cpu" "$TARGET" >"$tools/$tool"; done
    for tool in ar ranlib; do printf '#!/bin/sh\nexec zig %s "$@"\n' "$tool" >"$tools/$tool"; done
    chmod +x "$tools"/*
    cat >"$tools/toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Darwin)
set(CMAKE_SYSTEM_PROCESSOR $arch)
set(CMAKE_C_COMPILER "$tools/cc")
set(CMAKE_CXX_COMPILER "$tools/c++")
set(CMAKE_AR "$tools/ar" CACHE FILEPATH "")
set(CMAKE_RANLIB "$tools/ranlib" CACHE FILEPATH "")
set(CMAKE_INSTALL_NAME_TOOL /bin/false CACHE FILEPATH "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "" CACHE STRING "")
set(CMAKE_OSX_SYSROOT "" CACHE STRING "")
EOF
    echo "cross_check: $arch"
    cmake -S "$ROOT" -B "$WORK/build-$arch" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$tools/toolchain.cmake" \
        -DCMAKE_BUILD_TYPE=Release -DSH_RELEASE=ON -DSH_RHI_SDL3=ON -DSDL3_DIR="$WORK/sdl" >"$WORK/configure-$arch.log" 2>&1 ||
        { tail -n 30 "$WORK/configure-$arch.log" >&2; exit 1; }
    cmake --build "$WORK/build-$arch" --parallel "${JOBS:-$(nproc)}" -- -k 0 >"$WORK/build-$arch.log" 2>&1 ||
        { grep -E "error:|undefined symbol|FAILED" "$WORK/build-$arch.log" | sort -u | head -n 40 >&2; exit 1; }
    echo "cross_check: $arch: the program and its tests link; $(grep -c 'warning:' "$WORK/build-$arch.log" || true) warnings"
done
