#!/usr/bin/env bash
# The app as a user starts it: from the mounted image, which cannot be written to, with a new home folder.
#
# Usage: tools/ci/check_dmg.sh <BlastoPC-<version>-macos-<cpu>.dmg>
set -euo pipefail

DMG="${1:?disk image}"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/blasto-dmg.XXXXXX")"
MOUNT="$WORK/image"
mkdir -p "$MOUNT" "$WORK/home"
detach() {
    # A hosted runner now and then holds the image a moment longer: that is no fault of the package.
    for _ in 1 2 3 4; do hdiutil detach "$MOUNT" >/dev/null 2>&1 && break; sleep 3; done
    hdiutil detach -force "$MOUNT" >/dev/null 2>&1 || true
    rm -rf "$WORK"
}
trap detach EXIT
hdiutil attach -nobrowse -readonly -mountpoint "$MOUNT" "$DMG" >/dev/null
APP="$MOUNT/Blasto PC.app"
codesign --verify --strict --deep "$APP"
plutil -lint "$APP/Contents/Info.plist"
export HOME="$WORK/home" SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
"$APP/Contents/MacOS/BlastoPC" --version | tee "$WORK/version"
grep -q '^Blasto PC ' "$WORK/version"
"$APP/Contents/MacOS/BlastoPC" --help | grep -q '^Usage: BlastoPC'
echo "check_dmg: ok"
