#!/usr/bin/env bash
# Build the Android APK (docs/BUILDING.md, "Android"): the program as libmain.so for each ABI with the NDK, its own
# files as the repository has them, and the Gradle project in android/ that packages both with SDL's Java classes.
#
#   1. libs:    the sources of SDL3 (tools/deps/fetch.sh), then for each ABI build-android/<abi>/ (CMake, Ninja, the
#               NDK's toolchain file); staged in android/app/build/sh/: jniLibs/<abi>/ (libmain.so, libSDL3.so,
#               libc++_shared.so, stripped) and deps-licenses/<abi>/. The unstripped libmain.so stays in the build folder.
#   2. package: assets/base.zip (gamedata/, assets/, guides and licenses; the activity unpacks it into the app's
#               storage) and res/ (the launcher icon), then gradle assembleDebug for every ABI staged:
#               android/app/build/outputs/apk/debug/app-{universal,<abi>}-debug.apk
#
# Nothing of a disc goes into the APK: the game reads the player's own disc image at the first start. The APK is signed
# with the debug key of this machine. --release makes an unsigned one, for the owner's key (apksigner).
# SDL3 is compiled by the game's own CMake project; there are no other dependencies to build beforehand.
#
# Environment: ANDROID_HOME (default ~/Android/Sdk), ANDROID_NDK_HOME (default its ndk/28.2.13676358), JOBS, GRADLE
# (default gradle), SH_ANDROID_BUILD_TYPE (CMake's, default Release), SH_ANDROID_BUILD_DIR (default build-android),
# SH_ANDROID_STEP: all (default), libs (only step 1, for the ABIs named) or package (only step 2, from what is staged).
#
# Usage: tools/android/build.sh [--release] [arm64-v8a|armeabi-v7a|x86_64|x86 ...]   (default: all four)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
export ANDROID_HOME="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}}"
export ANDROID_NDK_HOME="${ANDROID_NDK_HOME:-$ANDROID_HOME/ndk/28.2.13676358}"
API=29
JOBS="${JOBS:-$(nproc)}"
GRADLE="${GRADLE:-gradle}"
STEP="${SH_ANDROID_STEP:-all}"
BUILDS="${SH_ANDROID_BUILD_DIR:-$ROOT/build-android}"
SDL="$ROOT/third_party/SDL3"
STAGE="$ROOT/android/app/build/sh"

die() { echo "android: $*" >&2; exit 2; }
[[ "$STEP" == all || "$STEP" == libs || "$STEP" == package ]] || die "SH_ANDROID_STEP is all, libs or package"
VARIANT=Debug
[[ "${1:-}" == "--release" ]] && { VARIANT=Release; shift; }
ABIS=("$@")
(( ${#ABIS[@]} )) || ABIS=(arm64-v8a armeabi-v7a x86_64 x86)

triple() {
    case "$1" in
        arm64-v8a) echo aarch64-linux-android ;;
        armeabi-v7a) echo arm-linux-androideabi ;;
        x86_64) echo x86_64-linux-android ;;
        x86) echo i686-linux-android ;;
        *) die "unknown ABI $1" ;;
    esac
}

"$ROOT/tools/deps/fetch.sh"

libs() {
    local abi="$1" build="$BUILDS/$1" lib="$STAGE/jniLibs/$1" lic="$STAGE/deps-licenses/$1"
    local toolchain="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" llvm name
    [[ -f "$toolchain" ]] || die "no NDK in $ANDROID_NDK_HOME (set ANDROID_NDK_HOME)"
    llvm="$(echo "$ANDROID_NDK_HOME"/toolchains/llvm/prebuilt/*)"
    name="$(triple "$abi")"
    echo "android: the game for $abi"
    # The compiler of the shaders is the build machine's glslc, else the NDK's.
    cmake -G Ninja -S "$ROOT" -B "$build" -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM="android-$API" -DANDROID_STL=c++_shared \
        -DCMAKE_BUILD_TYPE="${SH_ANDROID_BUILD_TYPE:-Release}" -DSH_RELEASE=ON -DSH_SDL3_SOURCE="$SDL" \
        -DCMAKE_PROGRAM_PATH="$(echo "$ANDROID_NDK_HOME"/shader-tools/*)" >/dev/null
    cmake --build "$build" --target BlastoPC --parallel "$JOBS"
    rm -rf "$lib" "$lic"
    mkdir -p "$lib" "$lic"
    cp "$build/libmain.so" "$llvm/sysroot/usr/lib/$name/libc++_shared.so" "$lib/"
    cp "$(find "$build/third_party/SDL3" -maxdepth 1 -name 'libSDL3.so')" "$lib/"
    # Here, where the NDK is: Gradle strips only when it finds one.
    "$llvm/bin/llvm-strip" --strip-unneeded "$lib/"*.so
    cp "$SDL/LICENSE.txt" "$lic/LICENSE-SDL3.txt"
    cp "$SDL/src/hidapi/LICENSE-bsd.txt" "$lic/LICENSE-hidapi.txt"
    cp "$SDL/src/video/yuv2rgb/LICENSE" "$lic/LICENSE-yuv2rgb.txt"
    cp "$llvm/NOTICE" "$lic/NOTICE-compiler-runtime.txt"
}

if [[ "$STEP" != package ]]; then
    [[ "$STEP" == all ]] && rm -rf "$STAGE/jniLibs" "$STAGE/deps-licenses"
    for abi in "${ABIS[@]}"; do triple "$abi" >/dev/null; done
    for abi in "${ABIS[@]}"; do libs "$abi"; done
    [[ "$STEP" == libs ]] && exit 0
fi

# Every ABI staged, whichever machine built it.
[[ -n "$(ls -A "$STAGE/jniLibs" 2>/dev/null)" ]] || die "no libraries staged in $STAGE/jniLibs"
echo "android: the program's files"
root="$STAGE/root"
rm -rf "$root" "$STAGE/assets" "$STAGE/res"
mkdir -p "$root/licenses" "$root/mods" "$STAGE/assets"
# Only what the repository has, new files not committed yet included: .gitignore keeps an import out of the listing.
git -C "$ROOT" ls-files -z --cached --others --exclude-standard -- \
    gamedata assets/gamecontrollerdb.txt 'assets/icon/*.png' README.md CHANGELOG.md COPYRIGHT.md docs/PLAYING.md |
    (cd "$ROOT" && xargs -0 cp --parents -t "$root")
[[ ! -e "$root/gamedata/convert" ]] || die "an import of a disc lies among the files of the repository"
cp "$ROOT/LICENSE" "$root/LICENSE.txt"
cp "$ROOT/tools/ci/notices/mods.txt" "$root/mods/README.txt"

LIC="$root/licenses"
cp "$ROOT"/assets/licenses/* "$LIC/"
# The same texts for every ABI: one by one, as cp refuses to write a file twice in one call.
for abi in "$STAGE"/deps-licenses/*/; do cp "$abi"* "$LIC/"; done
cp "$ROOT/third_party/fonts/inter/OFL.txt" "$LIC/LICENSE-Inter-OFL.txt"
cp "$ROOT/third_party/fonts/jetbrains-mono/OFL.txt" "$LIC/LICENSE-JetBrainsMono-OFL.txt"
cp "$ROOT/third_party/fonts/noto-sans/OFL.txt" "$LIC/LICENSE-NotoSans-OFL.txt"
cp "$ROOT/third_party/volk/LICENSE.md" "$LIC/LICENSE-volk.txt"
cp "$ROOT/third_party/vma/LICENSE.txt" "$LIC/LICENSE-VulkanMemoryAllocator.txt"
cp "$ROOT/third_party/vulkan-headers/LICENSES/Apache-2.0.txt" "$LIC/LICENSE-Vulkan-Headers-Apache-2.0.txt"
cp "$ROOT/third_party/vulkan-headers/LICENSES/MIT.txt" "$LIC/LICENSE-Vulkan-Headers-MIT.txt"
# Libraries that carry their notice inside the source: from the Nth line with the pattern to the end of its comment.
notice() {
    local out="$1" file="$2" pattern="$3" nth="${4:-1}"
    awk -v pat="$pattern" -v nth="$nth" '
        !on && $0 ~ pat && ++seen == nth { on = 1 }
        on { print; if ($0 ~ /\*\//) exit }' "$ROOT/$file" >"$LIC/$out"
    [[ -s "$LIC/$out" ]] || die "no notice found in $file"
}
notice LICENSE-lua.txt   third_party/lua/src/lua.h           'Copyright [(]C[)] 1994-' 2
notice LICENSE-miniz.txt third_party/miniz/src/miniz.c       'Copyright 2013-2014 RAD'
notice LICENSE-stb.txt   third_party/stb/include/stb_image.h '^This software is available under 2 licenses'
notice LICENSE-cgltf.txt third_party/cgltf/include/cgltf.h   'Copyright [(]c[)] 2018-2021 Johannes'

# A fixed time and order: the same files give the same archive, and its hash says when to unpack it again.
find "$root" -exec touch -h -d '2000-01-01 00:00:00' {} +
(cd "$root" && find . -mindepth 1 | LC_ALL=C sort | TZ=UTC zip -q -X -D -@ "$STAGE/assets/base.zip")
sha256sum "$STAGE/assets/base.zip" | cut -d' ' -f1 >"$STAGE/assets/base.stamp"

for pair in mdpi:48 hdpi:64 xhdpi:128 xxxhdpi:256; do
    mkdir -p "$STAGE/res/mipmap-${pair%%:*}"
    cp "$ROOT/assets/icon/app_${pair##*:}.png" "$STAGE/res/mipmap-${pair%%:*}/ic_launcher.png"
done

echo "android: gradle assemble$VARIANT"
(cd "$ROOT/android" && "$GRADLE" --no-daemon --console=plain "assemble$VARIANT")
ls -l "$ROOT/android/app/build/outputs/apk/${VARIANT,,}/"*.apk
