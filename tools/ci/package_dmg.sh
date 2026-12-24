#!/usr/bin/env bash
# The macOS package as Mac users install it: "Blasto PC.app" in a disk image, dragged to Applications. Made from the
# finished tar.gz of tools/ci/package.sh, which check_package.py has looked into, never from a build folder.
#
#   Contents/MacOS/      BlastoPC, libMoltenVK.dylib
#   Contents/Resources/  the rest of the package (assets/, gamedata/, guides, licenses/), where SDL_GetBasePath points
#
# Nothing is written into a bundle: settings, the import and saved games go to ~/Library/Application Support/blasto-pc
# (writable() in src/app/game/disc_import.cpp).
#
# With BL_MACOS_SIGN_IDENTITY (a "Developer ID Application: ..." identity in the keychain) the code is signed with the
# hardened runtime; with BL_NOTARY_APPLE_ID, BL_NOTARY_TEAM_ID and BL_NOTARY_PASSWORD (an app-specific password) the
# image is also notarized, and opens without a warning. Without them it is signed ad hoc, and macOS asks once whether to
# allow it (System Settings, Privacy & Security, Open Anyway).
#
# Usage: tools/ci/package_dmg.sh <BlastoPC-<version>-macos-<cpu>.tar.gz> [<out-dir>]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ARCHIVE="$(cd "$(dirname "${1:?package archive}")" && pwd)/$(basename "$1")"
OUT="${2:-$(dirname "$ARCHIVE")}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
NAME="$(basename "$ARCHIVE" .tar.gz)"
[[ "$NAME" == BlastoPC-*-macos-* ]] || { echo "package_dmg: not a macOS package: $ARCHIVE" >&2; exit 2; }
for tool in hdiutil codesign iconutil; do
    command -v "$tool" >/dev/null || { echo "package_dmg: no $tool: this needs macOS" >&2; exit 2; }
done
# 1.0.0-rc.1 is 1.0.0 for macOS, which knows numbers only.
VERSION="$(head -n 1 "$ROOT/VERSION" | tr -d '[:space:]')"
APP_NAME="Blasto PC"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/blasto-dmg.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT
tar -xzf "$ARCHIVE" -C "$WORK"
[[ -x "$WORK/$NAME/BlastoPC" ]] || { echo "package_dmg: $ARCHIVE holds no $NAME/BlastoPC" >&2; exit 1; }

APP="$WORK/stage/$APP_NAME.app"
mkdir -p "$APP/Contents/MacOS"
mv "$WORK/$NAME" "$APP/Contents/Resources"
mv "$APP/Contents/Resources/BlastoPC" "$APP/Contents/Resources/libMoltenVK.dylib" "$APP/Contents/MacOS/"
# Mods go to the folder of the settings; this one is signed and replaced with the app.
rm -rf "$APP/Contents/Resources/mods"

ICONS="$WORK/AppIcon.iconset"
mkdir -p "$ICONS"
for pair in 16x16:16 16x16@2x:32 32x32:32 32x32@2x:64 128x128:128 128x128@2x:256 256x256:256; do
    cp "$ROOT/assets/icon/app_${pair##*:}.png" "$ICONS/icon_${pair%%:*}.png"
done
iconutil -c icns "$ICONS" -o "$APP/Contents/Resources/AppIcon.icns"

cat >"$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key><string>en</string>
    <key>CFBundleDisplayName</key><string>$APP_NAME</string>
    <key>CFBundleExecutable</key><string>BlastoPC</string>
    <key>CFBundleIconFile</key><string>AppIcon</string>
    <key>CFBundleIdentifier</key><string>io.github.keklick1337.blasto-pc</string>
    <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
    <key>CFBundleName</key><string>$APP_NAME</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>${VERSION%%-*}</string>
    <key>CFBundleVersion</key><string>${VERSION%%-*}</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.action-games</string>
    <key>LSMinimumSystemVersion</key><string>${MACOSX_DEPLOYMENT_TARGET:-13.3}</string>
    <key>NSHighResolutionCapable</key><true/>
    <key>NSSupportsAutomaticGraphicsSwitching</key><true/>
    <key>NSHumanReadableCopyright</key><string>GPL-3.0-or-later. Plays your own disc image of Blasto; no game files included.</string>
</dict>
</plist>
EOF

# With the hardened runtime a Vulkan loader of the user's own, which another team signed, could not be loaded.
cat >"$WORK/entitlements.plist" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>com.apple.security.cs.disable-library-validation</key><true/>
</dict>
</plist>
EOF
IDENTITY="${BL_MACOS_SIGN_IDENTITY:-}"
sign() {
    if [[ -n "$IDENTITY" ]]; then
        codesign --force --timestamp --options runtime --entitlements "$WORK/entitlements.plist" --sign "$IDENTITY" "$1"
    else
        codesign --force --sign - "$1"
    fi
}
# From the inside out.
sign "$APP/Contents/MacOS/libMoltenVK.dylib"
sign "$APP/Contents/MacOS/BlastoPC"
sign "$APP"
codesign --verify --strict --deep "$APP"
echo "package_dmg: signed ${IDENTITY:-ad hoc}"

ln -s /Applications "$WORK/stage/Applications"
DMG="$OUT/$NAME.dmg"
rm -f "$DMG"
# On hosted runners hdiutil fails now and then with "Resource busy" while another image is attached.
for attempt in 1 2 3 4 5; do
    hdiutil create -volname "$APP_NAME" -srcfolder "$WORK/stage" -fs HFS+ -format UDZO -ov "$DMG" && break
    [[ $attempt -lt 5 ]] || { echo "package_dmg: hdiutil failed $attempt times" >&2; exit 1; }
    sleep $((attempt * 5))
done

if [[ -n "$IDENTITY" ]]; then
    codesign --force --timestamp --sign "$IDENTITY" "$DMG"
    if [[ -n "${BL_NOTARY_APPLE_ID:-}" && -n "${BL_NOTARY_TEAM_ID:-}" && -n "${BL_NOTARY_PASSWORD:-}" ]]; then
        xcrun notarytool submit "$DMG" --apple-id "$BL_NOTARY_APPLE_ID" --team-id "$BL_NOTARY_TEAM_ID" \
            --password "$BL_NOTARY_PASSWORD" --wait
        xcrun stapler staple "$DMG"
        echo "package_dmg: notarized"
    fi
fi
echo "package_dmg: $DMG"
