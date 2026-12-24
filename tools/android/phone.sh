#!/usr/bin/env bash
# Tests a debug APK on a phone over adb. It touches this app only, and takes a picture only while the game is in front,
# so that nothing else on the phone gets recorded.
#
#   phone.sh -s <serial> <command>
#
#   install <apk>              install or update it
#   start [game options...]    start it afresh with a command line: start --level CITY1 --set show_fps=2
#   exec <console line>        run a line in the running game; the answer comes with `log`
#   pick <path on the phone>   as if this disc image had been picked in the first screen
#   log [n]                    the last n lines (40) of the game's newest log
#   shot <file.png>            a screenshot
#   tap <x> <y>   swipe <x1> <y1> <x2> <y2> [ms]   back       touches, only while the game is in front
#   front                      which app is in front
#   state                      memory and temperatures
#   stop                       end the game
set -euo pipefail

PKG=io.github.keklick1337.blastopc
FILES=/sdcard/Android/data/$PKG/files

die() { echo "phone: $*" >&2; exit 1; }
[[ "${1:-}" == -s && -n "${2:-}" && -n "${3:-}" ]] || { sed -n '2,21p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
SERIAL="$2" COMMAND="$3"
shift 3
a() { adb -s "$SERIAL" "$@"; }
# Quoted for the shell of the phone.
quoted() { printf " '%s'" "${@//\'/\'\\\'\'}"; }
front() { a shell dumpsys window | tr -d '\r' | sed -n 's/.*mCurrentFocus=Window{[^ ]* [^ ]* \(.*\)}.*/\1/p' | tail -n 1; }
ours() { local f; f="$(front)"; [[ "$f" == "$PKG/"* ]] || die "not in front: ${f:-nothing} is"; }

case "$COMMAND" in
    install) a install -r "${1:?apk}" ;;
    start)
        list=""
        for word in "$@"; do list+="${list:+,}${word//,/\\,}"; done
        a shell am force-stop "$PKG"
        a shell "am start -n $PKG/.BlastoActivity${list:+ --esa args$(quoted "$list")}" >/dev/null ;;
    exec) ours; a shell "am start -n $PKG/.BlastoActivity --es exec$(quoted "$*")" >/dev/null 2>&1 ;;
    pick) ours; a shell "am start -n $PKG/.BlastoActivity --es pick$(quoted "$1")" >/dev/null 2>&1 ;;
    log)
        file="$(a shell "ls -t $FILES/logs/*.log 2>/dev/null | head -n 1" | tr -d '\r')"
        [[ -n "$file" ]] || die "no log yet"
        a exec-out cat "$file" | tail -n "${1:-40}" ;;
    shot) ours; a exec-out screencap -p >"${1:?file}" ;;
    tap) ours; a shell input tap "$1" "$2" ;;
    swipe) ours; a shell input swipe "$@" ;;
    back) ours; a shell input keyevent BACK ;;
    front) front ;;
    state)
        a shell dumpsys meminfo "$PKG" | grep -E 'TOTAL PSS|Graphics:|Native Heap:' || true
        a shell dumpsys thermalservice | sed -n '/Current temperatures from HAL/,/Current cooling/p' | grep Temperature || true
        a shell dumpsys battery | grep -E 'level|temperature|powered: true' ;;
    stop) a shell am force-stop "$PKG" ;;
    *) die "unknown command $COMMAND" ;;
esac
