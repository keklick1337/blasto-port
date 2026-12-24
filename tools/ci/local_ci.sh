#!/usr/bin/env bash
# The workflows of .github/workflows/ on this machine, as far as it goes: the same scripts in the same containers, each
# on a fresh clone of the last commit (what is not committed is left out).
#
#   checks    check.yml
#   mods      example-mods.yml
#   linux     build-linux.yml for this machine's processor
#   windows   build-windows.yml
#   macos     what can be known without a Mac: tools/ci/macos/cross_check.sh compiles and links with Zig
#   android   build-android.yml, with the SDK of this machine (ANDROID_HOME), not in a container
#   release   what release.yml does with the packages that are there (it says what is missing)
#
# Usage: tools/ci/local_ci.sh [-j N] [--build-images] [--abi ABI]... [job...]
#   default: checks mods linux windows
#   -j N             compilers at once (8)
#   --build-images   make the images of the containers anew; else they are made when they are not there
#   --abi ABI        only this one of Android's processors (repeatable)
#
# Everything lies in .tmp/local-ci/: <job>.log, <job>/ (the clone) and dist/ (the packages).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WORK="$ROOT/.tmp/local-ci"
DIST="$WORK/dist"
JOBS=8 FRESH=0 ABIS=() RUN=()
while (( $# )); do
    case "$1" in
        -j) JOBS="${2:?}"; shift ;;
        --build-images) FRESH=1 ;;
        --abi) ABIS+=("${2:?}"); shift ;;
        checks|mods|linux|windows|macos|android|release) RUN+=("$1") ;;
        *) sed -n '2,/^set /{/^set /!s/^# \{0,1\}//p;}' "${BASH_SOURCE[0]}"; exit 2 ;;
    esac
    shift
done
(( ${#RUN[@]} )) || RUN=(checks mods linux windows)
mkdir -p "$WORK" "$DIST"
unset BLASTO_DISC BLASTO_DATA

# checkout JOB: what actions/checkout and the cache of SDL3's sources leave behind.
checkout() {
    rm -rf "${WORK:?}/$1"
    git -c advice.detachedHead=false clone --quiet --no-checkout "$ROOT" "$WORK/$1"
    git -C "$WORK/$1" checkout --quiet --detach "$(git -C "$ROOT" rev-parse HEAD)"
    if [[ -f "$ROOT/third_party/SDL3/.fetched" ]]; then cp -r "$ROOT/third_party/SDL3" "$WORK/$1/third_party/SDL3"; fi
}

# in_container JOB COMMAND...: in the system of tools/ci/JOB.
in_container() {
    local job="$1" image="blasto-pc-ci-$1"; shift
    if (( FRESH )) || ! docker image inspect "$image" >/dev/null 2>&1; then docker build -t "$image" "$WORK/$job/tools/ci/$job"; fi
    docker run --rm -u "$(id -u):$(id -g)" -e JOBS="$JOBS" -e BL_DIST_DIR="$DIST" \
        -v "$WORK:$WORK" -w "$WORK/$job" "$image" "$@"
}

checks() { checkout checks; cd "$WORK/checks"; python3 -I tools/ci/check_tree.py; tools/ci/check_scripts.sh; }
mods() { checkout mods; "$WORK/mods/tools/ci/package_mods.sh" "$DIST"; }
linux() { checkout linux; in_container linux tools/ci/build_release.sh linux; }
windows() { checkout windows; in_container windows tools/ci/build_release.sh windows; }
macos() {
    checkout macos
    JOBS="$JOBS" BL_CROSS_CHECK_DIR="$WORK/macos-build" "$WORK/macos/tools/ci/macos/cross_check.sh"
}
android() {
    checkout android
    cd "$WORK/android"
    # One after the other instead of on a runner each.
    local abi abis=("${ABIS[@]}")
    (( ${#abis[@]} )) || abis=(arm64-v8a armeabi-v7a x86_64 x86)
    for abi in "${abis[@]}"; do SH_ANDROID_STEP=libs JOBS="$JOBS" tools/android/build.sh "$abi"; done
    tools/ci/android_symbols.sh "$DIST/symbols" "${abis[@]}"
    local release=()
    [[ -z "${BL_ANDROID_KEYSTORE:-}" ]] || release=(--release)
    SH_ANDROID_STEP=package tools/android/build.sh "${release[@]}"
    tools/ci/package_apks.sh "$DIST" "${abis[@]}"
}
release() {
    checkout release
    rm -rf "$WORK/release-files" && mkdir "$WORK/release-files"
    find "$DIST" -type f \( -name '*.gz' -o -name '*.zip' -o -name '*.dmg' -o -name '*.apk' -o -name '*.xz' \) \
        -exec cp -t "$WORK/release-files" {} +
    "$WORK/release/tools/ci/release.sh" prepare "v$(head -n 1 "$ROOT/VERSION")" "$WORK/release-files"
}

failed=0
for job in "${RUN[@]}"; do
    from=$SECONDS
    # A shell of its own: 'set -e' does not work inside a condition.
    set +e
    (set -e; "$job") >"$WORK/$job.log" 2>&1
    code=$?
    set -e
    if (( code == 0 )); then
        printf 'ok      %-8s %4d s  %s\n' "$job" $((SECONDS - from)) "$(tail -n 1 "$WORK/$job.log" | cut -c1-140)"
    else
        failed=1
        printf 'FAILED  %-8s %4d s  %s\n' "$job" $((SECONDS - from)) "$WORK/$job.log"
        tail -n 8 "$WORK/$job.log" | sed 's/^/          /'
    fi
done
exit $failed
