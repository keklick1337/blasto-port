#!/usr/bin/env bash
# What release.yml does around the builds, so that it can be tried without GitHub.
#
#   tools/ci/release.sh check <tag>            the tag is v<VERSION>, and CHANGELOG.md says something about this version
#   tools/ci/release.sh prepare <tag> <dir>    <dir> holds every package of a release and nothing else; writes
#                                              <dir>/SHA256SUMS and, beside the folder, <dir>.notes.md
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
VERSION="$(head -n 1 "$ROOT/VERSION" | tr -d '[:space:]')"
usage() { sed -n '2,/^set /{/^set /!s/^# \{0,1\}//p;}' "${BASH_SOURCE[0]}" >&2; exit 2; }
(( $# >= 2 )) || usage
TAG="$2"
error() { echo "${GITHUB_ACTIONS:+::error::}release: $*" >&2; exit 1; }

[[ "$TAG" == "v$VERSION" ]] || error "the tag is $TAG, VERSION says $VERSION"
notes="$(awk -v head="## $VERSION" '$0 == head { on = 1; next } /^## / { on = 0 } on' "$ROOT/CHANGELOG.md")"
[[ -n "${notes//[[:space:]]/}" ]] || error "CHANGELOG.md says nothing about $VERSION"

case "$1" in
check) echo "release: $TAG" ;;
prepare)
    DIR="$(cd "${3:?folder of the packages}" && pwd)"
    name="BlastoPC-$VERSION"
    expected=("$name-example-mods.zip" "$name-windows-x86_64.zip" "$name-windows-x86_64.debug.xz" "$name-android-universal.apk")
    for arch in x86_64 arm64; do
        expected+=("$name-linux-$arch.tar.gz" "$name-linux-$arch.debug.xz"
                   "$name-macos-$arch.dmg" "$name-macos-$arch.tar.gz" "$name-macos-$arch.dSYM.tar.xz")
    done
    for abi in arm64-v8a armeabi-v7a x86_64 x86; do expected+=("$name-android-$abi.apk" "$name-android-$abi.debug.xz"); done
    rm -f "$DIR/SHA256SUMS"
    difference="$(diff <(printf '%s\n' "${expected[@]}" | LC_ALL=C sort) <(cd "$DIR" && find . -mindepth 1 -printf '%P\n' | LC_ALL=C sort) || true)"
    [[ -z "$difference" ]] || error "not the files of a release (< missing, > too many):"$'\n'"$difference"
    (cd "$DIR" && sha256sum -- * >"$DIR/../.sums" && mv "$DIR/../.sums" SHA256SUMS)
    {
        # A line of CHANGELOG.md may lead to a file of the repository: as an address of this version.
        if [[ -n "${GITHUB_REPOSITORY:-}" ]]; then
            sed -E "s#\]\((docs/|examples/|[A-Z]+\.md)#](${GITHUB_SERVER_URL:-https://github.com}/$GITHUB_REPOSITORY/blob/$TAG/\1#g" <<<"$notes"
        else
            printf '%s\n' "$notes"
        fi
        cat <<EOF

## Which file

| System | File |
|---|---|
| Windows 10 or newer, x64 | \`$name-windows-x86_64.zip\` |
| Linux, glibc 2.35 or newer | \`$name-linux-x86_64.tar.gz\`, for ARM \`$name-linux-arm64.tar.gz\` |
| macOS 13.3 or newer | \`$name-macos-arm64.dmg\` (Apple silicon), \`$name-macos-x86_64.dmg\` (Intel) |
| Android 10 or newer | \`$name-android-arm64-v8a.apk\`, for other processors \`$name-android-universal.apk\` |

You need your own disc image of Blasto (USA, SCUS-94412): no file of the game is in a package. \`SHA256SUMS\` has the checksums. The files with \`.debug.xz\` and \`.dSYM.tar.xz\` are for reading crash reports; nobody needs them to play.
EOF
    } >"$DIR.notes.md"
    echo "release: ${#expected[@]} files, $DIR.notes.md"
    ;;
*) usage ;;
esac
