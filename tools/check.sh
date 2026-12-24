#!/usr/bin/env bash
# Everything that should be green before a release, without a window and without a sound. Some minutes.
#
#   tools/check.sh [options]
#     --disc FILE    a disc image of Blasto (USA), .cue or .bin (or the variable BLASTO_DISC). Without it only what
#                    needs no disc is checked, and the end says so.
#     --build DIR    the build folder (.tmp/check/build)
#     --jobs N       how many processes at once (8)
#     --format REV   also: the C++ files changed since this commit are formatted (clang-format)
#     --package      also: build the Linux package with this system's compiler and start it (says what glibc it needs)
#     --keep         keep the import and the pictures of the last run and use them again
#
# Exit code 0: nothing failed. What was skipped is counted at the end.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK="$ROOT/.tmp/check"
BUILD="$WORK/build"
DISC="${BLASTO_DISC:-}"
JOBS=8
FORMAT="" PACKAGE=0 KEEP=0
while (( $# )); do
    case "$1" in
        --disc) DISC="${2:?}"; shift ;;
        --build) BUILD="${2:?}"; shift ;;
        --jobs) JOBS="${2:?}"; shift ;;
        --format) FORMAT="${2:?}"; shift ;;
        --package) PACKAGE=1 ;;
        --keep) KEEP=1 ;;
        *) sed -n '2,/^set /{/^set /!s/^# \{0,1\}//p}' "${BASH_SOURCE[0]}"; exit 2 ;;
    esac
    shift
done
[[ -z "$DISC" || -f "$DISC" ]] || { echo "check: no file $DISC" >&2; exit 2; }
[[ -z "$DISC" ]] || DISC="$(realpath "$DISC")"
unset BLASTO_DISC BLASTO_DATA
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy

LOGS="$WORK/logs" STATE="$WORK/state"
rm -rf "$LOGS" "$STATE"
mkdir -p "$LOGS" "$STATE" "$BUILD"
started=$SECONDS

# part NAME COMMAND...: runs it, with its output in logs/NAME.log, and reports.
part() {
    local name="$1" from=$SECONDS; shift
    if "$@" >"$LOGS/$name.log" 2>&1; then
        printf 'ok      %-12s %4d s  %s\n' "$name" $((SECONDS - from)) "$(tail -n 1 "$LOGS/$name.log" | cut -c1-120)"
    else
        touch "$STATE/failed.$name"
        printf 'FAILED  %-12s %4d s  %s\n' "$name" $((SECONDS - from)) "$LOGS/$name.log"
        grep -E "error:|FAIL|Failed|check_|\*\*\*" "$LOGS/$name.log" | head -n 8 | cut -c1-200 | sed 's/^/          /'
    fi
}
skip() { touch "$STATE/skipped.$1"; printf 'skipped %-12s %s\n' "$1" "$2"; }

format() {
    local files=()
    mapfile -t files < <(git -C "$ROOT" diff --name-only --diff-filter=d "$FORMAT" -- 'src/*.cpp' 'src/*.h' 'tests/*.cpp' 'tests/*.h' 'tools/*.cpp' 'tools/*.h')
    (( ${#files[@]} )) || { echo "no C++ file changed since $FORMAT"; return 0; }
    (cd "$ROOT" && clang-format --dry-run -Werror "${files[@]}") && echo "${#files[@]} files"
}

build() {
    cmake -S "$ROOT" -B "$BUILD" -G Ninja && cmake --build "$BUILD" --parallel "$JOBS" || return 1
    echo "$(grep -c 'warning:' "$LOGS/build.log") warnings"
}

DATA="$WORK/data/gamedata/convert"
RAW_DATA="$WORK/data-raw/gamedata/convert"  # with the files of the disc, for the tests of their readers
import_disc() {
    if (( KEEP )) && [[ -d "$DATA" && -d "$RAW_DATA" ]]; then echo "the import of the last run"; return 0; fi
    rm -rf "$WORK/data" "$WORK/data-raw"
    "$BUILD/tools/blasto-import/blasto-import" "$DISC" "$RAW_DATA" --raw --quiet || return 1
    # A copy of the program's folder: the import lands beside the program.
    mkdir -p "$WORK/data"
    cp -r "$BUILD/BlastoPC" "$BUILD/assets" "$WORK/data/" && mkdir "$WORK/data/gamedata" &&
        cp -r "$ROOT/gamedata/." "$WORK/data/gamedata/" && (cd "$WORK/data" && ./BlastoPC --import --image "$DISC")
}

tests() {
    [[ -z "$DISC" ]] || export BLASTO_DISC="$DISC" BLASTO_DATA="$RAW_DATA"
    ctest --test-dir "$BUILD" --parallel "$JOBS" --output-on-failure -V >"$LOGS/ctest-full.log" 2>&1
    local code=$? passed skipped cases
    grep -E "^ *[0-9]+/[0-9]+ Test" "$LOGS/ctest-full.log"
    passed=$(grep -cE "^ *[0-9]+/[0-9]+ Test.* Passed" "$LOGS/ctest-full.log")
    skipped=$(grep -cE "^ *[0-9]+/[0-9]+ Test.*\*\*\*Skipped" "$LOGS/ctest-full.log")
    cases=$(grep -cE "^[0-9]+: SKIP " "$LOGS/ctest-full.log")
    echo "$skipped $cases" >"$STATE/tests"
    sed -n 's/^[0-9]*: \(SKIP .*\)/\1/p' "$LOGS/ctest-full.log" | sort >"$LOGS/skipped.txt"
    (( code == 0 )) || grep -E "^[0-9]+: (FAIL|    )" "$LOGS/ctest-full.log" | head -n 40
    echo "$passed programs passed, $skipped skipped, $cases cases skipped"
    return $code
}

# A level for some seconds with a hero who walks, jumps and shoots: no error in the log, a picture that is one, and the
# same course when it is played again.
level() {
    local name="$1" renderer="$2" out="$WORK/levels/$1-$2" log
    rm -rf "$out"; mkdir -p "$out"
    for run in 1 2; do
        (cd "$WORK/data" && timeout 170 ./BlastoPC --level "$name" --ticks 600 --user-dir "$out/user$run" --log-file "$out/$run.log" \
            --trace "$out/$run.jsonl" --screenshot "$out/$run.png" --set "renderer=$renderer" \
            --exec "wait 60" --exec "key W 400" --exec "wait 60" --exec "key Space 6" --exec "wait 60" \
            --exec "key Mouse1 30" --exec "mouse 300 0" --exec "wait 200" --exec "key D 100") || return 1
        log="$out/$run.log"
        if grep -E " E [a-z]+ |CRASH" "$log"; then echo "check_level: errors in $log"; return 1; fi
        if [[ "$renderer" == vulkan ]] && ! grep -q "renderer: Vulkan" "$log"; then
            echo "no Vulkan here"; touch "$STATE/skipped.$name-vulkan"; return 0
        fi
    done
    cmp "$out/1.jsonl" "$out/2.jsonl" || { echo "check_level: the second run of $name went another way"; return 1; }
    (( $(stat -c %s "$out/1.png") > 20000 )) || { echo "check_level: $out/1.png shows next to nothing"; return 1; }
    echo "600 ticks twice, $(du -k "$out/1.png" | cut -f1) KB picture"
}
LEVELS=(SPORT1:gl CITY1:gl DESERT1:vulkan FORT5:gl SPIRE1:vulkan BABES:gl)

package() {
    SH_SDL3_SOURCE="${SH_SDL3_SOURCE:-$ROOT/third_party/SDL3}" BL_BUILD_DIR="$WORK/build-package" BL_DIST_DIR="$WORK/dist" \
        JOBS="$JOBS" "$ROOT/tools/ci/build_release.sh" linux
}

part tree python3 -I "$ROOT/tools/ci/check_tree.py" &
part scripts "$ROOT/tools/ci/check_scripts.sh" &
if [[ -n "$FORMAT" ]]; then part format format & fi
part build build
wait
if [[ -e "$STATE/failed.build" ]]; then
    skip rest "nothing more without a build"
else
    if [[ -n "$DISC" ]]; then
        part import import_disc
        if [[ -e "$STATE/failed.import" ]]; then
            skip levels "no import"
            DISC=""
        else
            part data python3 -I "$ROOT/tools/ci/check_tree.py" --data "$DATA"
            for entry in "${LEVELS[@]}"; do
                while (( $(jobs -rp | wc -l) >= 4 )); do wait -n; done
                part "${entry%:*}" level "${entry%:*}" "${entry#*:}" &
            done
            wait
        fi
    else
        skip import "no disc (--disc FILE)"
        skip levels "no disc"
    fi
    part tests tests
    if (( PACKAGE )); then part package package; fi
fi

shopt -s nullglob
failed=("$STATE"/failed.*) skipped=("$STATE"/skipped.*)
read -r programs cases < <(cat "$STATE/tests" 2>/dev/null || echo "all all")
echo
echo "check: $((SECONDS - started)) s, ${#failed[@]} parts failed; skipped: ${#skipped[@]} parts, $programs test programs, $cases test cases"
[[ "$programs" == 0 && "$cases" == 0 ]] || echo "       what the tests left out and why: $LOGS/skipped.txt"
[[ -n "$DISC" ]] || echo "       THIS WAS NOT A FULL CHECK: no disc image was used"
(( ${#failed[@]} == 0 ))
