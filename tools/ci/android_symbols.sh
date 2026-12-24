#!/usr/bin/env bash
# What names the lines in a crash report of an APK, from the libraries tools/android/build.sh left unstripped in
# build-android/.
#
# Usage: tools/ci/android_symbols.sh <out-dir> <abi>...
#   writes <out-dir>/BlastoPC-<version>-android-<abi>.debug.xz
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:?folder}"
shift
NDK="${ANDROID_NDK_HOME:-${ANDROID_HOME:-$HOME/Android/Sdk}/ndk/28.2.13676358}"
VERSION="$(head -n 1 "$ROOT/VERSION" | tr -d '[:space:]')"
mkdir -p "$OUT"
for abi in "$@"; do
    symbols="$OUT/BlastoPC-$VERSION-android-$abi.debug"
    "$(echo "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-objcopy)" --only-keep-debug "$ROOT/build-android/$abi/libmain.so" "$symbols"
    xz -T4 -f "$symbols"
    echo "android_symbols: $symbols.xz"
done
