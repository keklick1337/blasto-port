# Building

Needed: CMake 3.16 or newer, Ninja (or Make), a C++20 compiler (GCC and Clang are tried), SDL3 3.2 or newer with its development files, and `glslc` (shaderc) or `glslangValidator`. Without a shader compiler only the OpenGL renderer works. Everything else is in `third_party/`. If the system has no SDL3, `tools/deps/fetch.sh` gets its sources (a pinned version) into `third_party/SDL3`, and it is built along.

```sh
cmake -S . -B build -G Ninja
cmake --build build
build/BlastoPC
```

The program, `gamedata/` and `assets/` land in the build folder; settings, saves and logs are kept there too (or in the user's data directory when the folder cannot be written to).

| Option | Default | |
|---|---|---|
| `CMAKE_BUILD_TYPE` | RelWithDebInfo | |
| `SH_ASAN` | OFF | AddressSanitizer |
| `SH_SDL3_SOURCE` | | source tree of SDL3 to compile in, though the system has one |
| `SH_RELEASE` | OFF | for packages: the C++ runtime inside the program, no paths of this machine in it, line numbers for crash reports |
| `SH_RHI_SDL3` | OFF | stop when there is no shader compiler, instead of a warning |
| `SH_NET`, `SH_NET_DEPS` | OFF | the network transport and the folder of its sources (`cmake/net.cmake`) |

## Tests

```sh
ctest --test-dir build --output-on-failure
build/tests/engine/sh_tests mixer           # the cases whose name contains a word
# Once: the tests of the game need its data; --raw also keeps the files of the disc, for the tests of their readers.
build/tools/blasto-import/blasto-import /path/to/Blasto.cue build/gamedata/convert --raw
BLASTO_DISC=/path/to/Blasto.cue BLASTO_DATA=$PWD/build/gamedata/convert ctest --test-dir build
```

Without the two variables only the engine and what needs no disc is tested; a program that had nothing to check is shown as "Skipped". `actors_original` and `level_original` also need snapshots of the original's memory in `.tmp/reference` ([ORACLE.md](ORACLE.md)). `<program>` alone, or `ctest -V`, lists every case with the reason it was skipped for.

`playthrough_*` play every level and the whole game, a few seconds each; by hand: [WALKTHROUGH.md](WALKTHROUGH.md).

A picture without a window:

```sh
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy build/BlastoPC --test-scene --user-dir /tmp/blasto --screenshot out.png
```

`--set renderer=vulkan` and `--set vulkan_validation=1` check the other backend. The SDL3 GPU backend needs a display; Xvfb will do.

## At random, and how fast

Programs of `tests/fuzz`, by hand: they take long and need imported data. A build with both sanitizers finds the most:

```sh
F="-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer"
cmake -S . -B build-asan -G Ninja -DCMAKE_C_FLAGS="$F" -DCMAKE_CXX_FLAGS="$F" -DCMAKE_EXE_LINKER_FLAGS="$F"
build-asan/tests/fuzz/bl_fuzz build/gamedata 7 3000         # the simulation: seed 7, 3000 ticks, twice
build/tests/fuzz/bl_fuzz build/gamedata 7 36000 6 calm      # 20 minutes in one level: does something grow?
python3 tests/fuzz/program.py build-asan --seeds 1:20       # the whole program: keys, screens, saves, settings, window
build/tests/fuzz/bl_speed build/gamedata                    # loading and ticks of every level in milliseconds
```

`bl_fuzz` also puts restored worlds beside the running one and compares them. The graphics driver and SDL keep some memory at the end: `ASAN_OPTIONS=detect_leaks=0` leaves only real findings.

## Before a commit or a release

```sh
tools/check.sh                                 # what needs no disc
tools/check.sh --disc /path/to/Blasto.cue      # everything: about four minutes
```

It checks the files git tracks (no game data), builds, runs all tests, imports the disc and plays some levels without a window. At the end it says how much was skipped: a run without a disc is not a full one.

## Packages

`tools/ci/package.sh` makes an archive of a finished build with `SH_RELEASE=ON` and SDL3 compiled in: the program, `assets/`, the tracked files of `gamedata/`, guides and licenses. `tools/ci/check_package.py` then looks into it: the program may ask only for libraries of the system, and nothing of a disc or of the build machine may be inside.

**Linux** (x86-64 and ARM, each on a machine of its kind). The program runs with the C library it was built with and newer ones, so packages are built on Ubuntu 22.04 (glibc 2.35, GCC 12), in a container:

```sh
docker build -t blasto-pc-build tools/ci/linux
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:$PWD" -w "$PWD" blasto-pc-build tools/ci/build_release.sh linux
```

**Windows** (x64), cross compiled with MinGW-w64 (POSIX threads, GCC 12 or newer), in the same way with `tools/ci/windows`, or on any system that has it; wine runs the tests:

```sh
tools/ci/build_release.sh windows
```

The archives land in `.tmp/release/dist/`. `symbols/` beside them holds what names the lines in a crash report of that package: `xz -d` it, then `addr2line -f -C -e BlastoPC-<version>-linux-x86_64.debug <offset>`; for Windows add the image base `0x140000000` to the offset and take `x86_64-w64-mingw32-addr2line`.

**macOS** (13.3 or newer), on a Mac with the command line tools of Xcode, `ninja` and `glslang` (both from Homebrew):

```sh
tools/ci/build_release.sh macos                                   # BL_MACOS_ARCH=x86_64: for Intel, on Apple silicon too
tools/ci/package_dmg.sh .tmp/release/dist/BlastoPC-*-macos-*.tar.gz   # "Blasto PC.app" in a disk image
```

The program lies in `Contents/MacOS` with MoltenVK (`tools/macos-deps/fetch.sh`, pinned by its hash) for `renderer = vulkan`, its files in `Contents/Resources`. Nothing is written into the bundle: settings, the import, saved games and mods go to `~/Library/Application Support/blasto-pc`.

Without a Mac, `tools/ci/macos/cross_check.sh` compiles and links the program and all tests for both processors with Zig. It finds what Apple's C++ library lacks; it runs nothing, and SDL3 is only a list of names in it. No package has been started on a Mac yet.

**Android:** the next chapter.

**Example mods.** `tools/ci/package_mods.sh` packs `examples/mods`.

## Android

Needed: the Android SDK with `platforms;android-36` and `build-tools;35.0.0` or newer, the NDK `28.2.13676358`, a JDK (17 or newer), Gradle (8.14.2 is tried), CMake, Ninja, git and zip. The SDK is looked for in `ANDROID_HOME`, else in `~/Android/Sdk`; the NDK in `ANDROID_NDK_HOME`, else in the SDK's `ndk/`. What is missing there:

```sh
sdkmanager "platforms;android-36" "build-tools;36.0.0" "ndk;28.2.13676358"
```

From a clean checkout to the APKs, for all processors, or only the one of today's phones:

```sh
tools/android/build.sh                # arm64-v8a, armeabi-v7a, x86_64, x86
tools/android/build.sh arm64-v8a
```

This fetches the pinned SDL3, builds the game as `libmain.so` with the NDK and packs it with Gradle, which fetches its Android plugin (8.13.1) the first time. The APKs land in `android/app/build/outputs/apk/debug/`: `app-<abi>-debug.apk` and `app-universal-debug.apk` with every processor that was built. `SH_ANDROID_STEP=libs` stops before the packing and `SH_ANDROID_STEP=package` does only that, from what lies in `android/app/build/sh/`: several machines can share the work.

These APKs carry the debug key of the machine. For a release `tools/android/build.sh --release` makes unsigned ones in `apk/release/`, and `tools/ci/package_apks.sh` signs them with the owner's keystore (`BL_ANDROID_KEYSTORE` and the rest, see its head and "Secrets" below). The project has no key of its own and none belongs into the repository.

`tools/android/phone.sh -s <serial>` drives a debug build on a phone by adb: `install`, `start` with the options of the command line, `exec` for a line of the console, `log`, `tap`, `swipe`, `shot`, `state` (memory, temperatures). It touches nothing but the game, and takes a picture only while the game is in front.

```sh
tools/android/phone.sh -s SERIAL install android/app/build/outputs/apk/debug/app-arm64-v8a-debug.apk
tools/android/phone.sh -s SERIAL start --level CITY1 --set show_fps=2
```

The controls of the touch screen can be tried without a phone: `build/BlastoPC --set touch_controls=on` makes the mouse a finger, and the console's `finger 1 down 0.8 0.7`, `finger 1 move ...`, `finger 1 up` puts down as many as wanted. Their parts: `src/input/touch/` (places, gestures, pictures; knows nothing of the game), `src/app/touch/play_controls.*` (Blasto's buttons and when they mean something), `src/app/touch/touch_controls.*` (fingers, drawing, arranging). `src/engine/platform/phone.*` is the way to the activity in `android/`.

## On GitHub

| Workflow | Runs for | Makes |
|---|---|---|
| `check.yml` | every push and pull request | nothing: the tracked files, scripts and workflows are checked |
| `build-linux.yml` | pushes and pull requests that change more than guides | `.tar.gz` for x86-64 and ARM |
| `build-windows.yml` | the same | `.zip` for x64, tested under wine |
| `build-macos.yml` | the same | `.dmg` and `.tar.gz` for Apple silicon and Intel |
| `build-android.yml` | the same | an APK for each processor and one for all |
| `example-mods.yml` | changes of `examples/mods` | `.zip` |
| `release.yml` | a tag `v<VERSION>` | all of them, published |

Every one can also be started by hand (Actions, Run workflow) except the release. The packages of a run are kept as its artifacts, those named `symbols-` are for crash reports. A newer push to a branch stops the older run.

There is no disc image in these workflows, and there must never be one, nor anything made of it: not in the repository, a cache, a secret or an artifact. The tests that need one are skipped there, on every system; `tools/check.sh --disc` on your own machine is the full check. The APKs are built and looked into, but nothing of them is run.

What is fetched is pinned: SDL3 by its commit (`tools/deps/fetch.sh`), MoltenVK by its SHA-256, the NDK, the parts of the Android SDK and Gradle by their versions. Not pinned: the packages of the distributions and of Homebrew that make up the build systems, and the actions, which are named by their major version.

**The same without GitHub.** `tools/ci/local_ci.sh` runs the jobs on a fresh clone of the last commit, with the same scripts and containers:

```sh
tools/ci/local_ci.sh                         # checks, mods, linux, windows
tools/ci/local_ci.sh macos                   # the cross check, no package
tools/ci/local_ci.sh --abi arm64-v8a android # needs the Android SDK
```

**Secrets** (Settings, Secrets and variables, Actions). None is needed; without them the packages are only not signed by you.

| Secret | |
|---|---|
| `ANDROID_KEYSTORE` | a keystore as base64: `base64 -w0 blasto.keystore` |
| `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS` | belong to it |
| `ANDROID_KEY_PASSWORD` | when the key has a password of its own |
| `MACOS_CERTIFICATE_P12`, `MACOS_CERTIFICATE_PASSWORD` | a "Developer ID Application" certificate with its key, as base64 |
| `MACOS_SIGN_IDENTITY` | its name, `Developer ID Application: Name (TEAMID)` |
| `MACOS_NOTARY_APPLE_ID`, `MACOS_NOTARY_TEAM_ID`, `MACOS_NOTARY_PASSWORD` | an Apple account with an app-specific password, to have the image notarized |

The keystore is worth having before the first release. Without it every build of the APK carries another debug key, and Android does not install one over the other: the player has to remove the game first, with his saved games. Make it once and keep it, a lost key cannot be replaced:

```sh
keytool -genkeypair -keystore blasto.keystore -alias blasto -keyalg RSA -keysize 4096 -validity 10000
```

Without the certificate macOS says that it does not know the developer; System Settings, Privacy & Security, "Open Anyway" allows it once.

**A release:**

1. Set `VERSION` (`1.0.0`, or `1.0.0-rc.1` for a candidate), write its chapter in `CHANGELOG.md` under `## <version>`, name it in `README.md`.
2. `tools/check.sh --disc /path/to/Blasto.cue`, then `tools/ci/local_ci.sh`.
3. Commit, push, wait until the builds of that commit are green.
4. `git tag v<version> && git push origin v<version>`.

`release.yml` stops when the tag and `VERSION` differ, when one build fails, or when a file is missing. Then it publishes all packages, the symbols, `SHA256SUMS` and the chapter of `CHANGELOG.md`, as the latest release, also for a version with a `-`.
