#!/usr/bin/env bash
# The APKs of tools/android/build.sh under the names of a release, signed and looked into.
#
#   BL_ANDROID_KEYSTORE           the owner's keystore as base64: the release APKs (build.sh --release, unsigned) are
#   BL_ANDROID_KEYSTORE_PASSWORD  signed with its key
#   BL_ANDROID_KEY_ALIAS          Without a keystore the debug APKs are taken, which carry the debug key of the machine
#   BL_ANDROID_KEY_PASSWORD       that built them. (The password of the key defaults to that of the keystore.)
#
# Usage: tools/ci/package_apks.sh [<out-dir>] [abi...]
#   writes <out-dir>/BlastoPC-<version>-android-{universal,<abi>...}.apk       (default: all four ABIs)
#   ANDROID_HOME          the SDK, for apksigner (build-tools 36.0.0, else the newest there is)
#   BL_APK_DIR            where build.sh left them (android/app/build/outputs/apk)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:-$ROOT/.tmp/release/dist}"
shift || true
ABIS=("$@")
(( ${#ABIS[@]} )) || ABIS=(arm64-v8a armeabi-v7a x86_64 x86)
APKS="${BL_APK_DIR:-$ROOT/android/app/build/outputs/apk}"
VERSION="$(head -n 1 "$ROOT/VERSION" | tr -d '[:space:]')"
SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}}"
SIGNER="$SDK/build-tools/36.0.0/apksigner"
[[ -x "$SIGNER" ]] || SIGNER="$(find "$SDK/build-tools" -maxdepth 2 -name apksigner | sort -V | tail -n 1)"
[[ -x "$SIGNER" ]] || { echo "package_apks: no apksigner in $SDK/build-tools" >&2; exit 2; }
mkdir -p "$OUT"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

if [[ -n "${BL_ANDROID_KEYSTORE:-}" ]]; then
    : "${BL_ANDROID_KEYSTORE_PASSWORD:?}" "${BL_ANDROID_KEY_ALIAS:?}"
    export BL_ANDROID_KEYSTORE_PASSWORD
    export BL_ANDROID_KEY_PASSWORD="${BL_ANDROID_KEY_PASSWORD:-$BL_ANDROID_KEYSTORE_PASSWORD}"
    (umask 077 && base64 -d <<<"$BL_ANDROID_KEYSTORE" >"$WORK/keystore")
fi
for kind in universal "${ABIS[@]}"; do
    apk="$OUT/BlastoPC-$VERSION-android-$kind.apk"
    if [[ -n "${BL_ANDROID_KEYSTORE:-}" ]]; then
        "$SIGNER" sign --ks "$WORK/keystore" --ks-key-alias "$BL_ANDROID_KEY_ALIAS" \
            --ks-pass env:BL_ANDROID_KEYSTORE_PASSWORD --key-pass env:BL_ANDROID_KEY_PASSWORD \
            --v4-signing-enabled false --out "$apk" "$APKS/release/app-$kind-release-unsigned.apk"
    else
        cp "$APKS/debug/app-$kind-debug.apk" "$apk"
    fi
    echo "package_apks: $(basename "$apk"): $("$SIGNER" verify --print-certs "$apk" | sed -n 's/^Signer #1 certificate DN: /signed by /p')"
    wanted=()
    if [[ "$kind" == universal ]]; then for abi in "${ABIS[@]}"; do wanted+=(--abi "$abi"); done; else wanted=(--abi "$kind"); fi
    python3 -I "$ROOT/tools/ci/check_package.py" "$apk" android "${wanted[@]}" --hide "$ROOT" --hide "$HOME/"
done
