#!/usr/bin/env python3
"""Check that a package holds what it should, nothing of a game disc or of the machine it was built on, and starts.

  check_package.py <archive> <linux|windows|macos> [--hide TEXT]... [--run]
  check_package.py <file.apk> android [--abi ABI]... [--hide TEXT]...

The libraries the program needs are read from the program itself: each must belong to the operating system. --hide
names text (a folder of the build machine) that no file may contain. --run starts the program from the unpacked archive
with --version and --help (Windows: under wine). --abi names the processors an APK must be for, those and no others.
"""

import io
import os
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import zipfile

# The oldest C library a Linux package may ask for: Ubuntu 22.04's, where the packages are built.
GLIBC = (2, 35)
LINUX_SYSTEM = re.compile(r"^(ld-linux-x86-64\.so\.2|ld-linux-aarch64\.so\.1|lib(c|m|dl|pthread|rt)\.so\.\d+)$")
WINDOWS_SYSTEM = {
    "advapi32", "bcrypt", "cfgmgr32", "comctl32", "comdlg32", "dbghelp", "dwmapi", "gdi32", "hid", "imm32", "kernel32",
    "msvcrt", "ntdll", "ole32", "oleaut32", "opengl32", "psapi", "rpcrt4", "setupapi", "shell32", "shlwapi", "user32",
    "uuid", "version", "winmm", "ws2_32",
}

# The oldest macOS a package may ask for (tools/ci/build_release.sh), and the libraries that are part of it.
MACOS = (13, 3)
MACOS_SYSTEM = re.compile(r"^(/usr/lib/lib[\w+.-]+\.dylib|/System/Library/Frameworks/.+)$")
ANDROID_LIBRARIES = ("libmain.so", "libSDL3.so", "libc++_shared.so")
# What Android itself offers to an app.
ANDROID_SYSTEM = {"libc.so", "libm.so", "libdl.so", "liblog.so", "libandroid.so", "libEGL.so", "libGLESv1_CM.so",
                  "libGLESv2.so", "libGLESv3.so", "libOpenSLES.so", "libaaudio.so", "libvulkan.so", "libjnigraphics.so"}
# Android 15 has devices with memory pages of 16 KB; a 64-bit library that is laid out for 4 KB does not load there.
ANDROID_PAGE = 0x4000

REQUIRED = [
    "README.md", "CHANGELOG.md", "COPYRIGHT.md", "LICENSE.txt", "docs/PLAYING.md", "mods/README.txt",
    "assets/gamecontrollerdb.txt", "assets/icon/app_256.png", "gamedata/text/en.json", "gamedata/text/ru.json", "gamedata/text/ar.json", "gamedata/text/zh-Hant.json", "gamedata/scripts/paths/module.lua",
    "licenses/LICENSE-SDL3.txt", "licenses/LICENSE-lua.txt", "licenses/LICENSE-imgui.txt",
    "licenses/LICENSE-Inter-OFL.txt", "licenses/LICENSE-NotoSans-OFL.txt", "licenses/NOTICE-compiler-runtime.txt",
]
# The editor and the tools are for a computer; the APK goes without their guides.
GUIDES = ["docs/EDITOR.md", "docs/MODDING.md", "docs/FORMATS.md", "docs/SCRIPTING.md"]
REQUIRED_MORE = {
    "linux": ["BlastoPC", *GUIDES],
    "windows": ["BlastoPC.exe", *GUIDES],
    "macos": ["BlastoPC", *GUIDES, "libMoltenVK.dylib", "licenses/LICENSE-MoltenVK.txt"],
    "android": [],
}
# Everything that may be in a package. A file of another kind has no business there.
ALLOWED = re.compile(
    r"^(BlastoPC(\.exe)?|libMoltenVK\.dylib|[A-Z]+\.(md|txt)|docs/[A-Z-]+\.md|mods/README\.txt|licenses/[\w.+-]+\.txt"
    r"|assets/gamecontrollerdb\.txt|assets/icon/app_\d+\.png|gamedata/text/[\w-]+\.json|gamedata/(scripts|config)/[\w/.-]+\.(lua|json))$")
MOST_BYTES = 60_000_000


def fail(message):
    sys.exit("check_package: " + message)


def pe_imports(data):
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0":
        fail("the program is not a Windows executable")
    optional = pe + 24
    table = optional + struct.unpack_from("<H", data, pe + 20)[0]
    sections = [struct.unpack_from("<IIII", data, table + i * 40 + 8)
                for i in range(struct.unpack_from("<H", data, pe + 6)[0])]

    def offset(rva):
        for size, address, raw_size, raw in sections:
            if address <= rva < address + max(size, raw_size):
                return raw + rva - address
        return None

    names = []
    # The import and the delay-import directory: index, size of an entry, where the RVA of the name is in it.
    for index, size, name_at in ((1, 20, 12), (13, 32, 4)):
        rva = struct.unpack_from("<I", data, optional + 112 + index * 8)[0]
        at = offset(rva) if rva else None
        while at is not None and any(data[at:at + size]):
            name = offset(struct.unpack_from("<I", data, at + name_at)[0])
            names.append(data[name:data.index(b"\0", name)].decode("ascii"))
            at += size
    return names


def check_linux(program):
    dynamic = subprocess.run(["readelf", "-d", program], capture_output=True, text=True, check=True).stdout
    needed = re.findall(r"\(NEEDED\)\s+Shared library: \[(.*?)\]", dynamic)
    for name in needed:
        if not LINUX_SYSTEM.match(name):
            yield f"the program asks for {name}, which is not the C library's"
    if "RPATH" in dynamic or "RUNPATH" in dynamic:
        yield "the program has a run path"
    versions = subprocess.run(["readelf", "-V", program], capture_output=True, text=True, check=True).stdout
    newest = max(tuple(map(int, v.split("."))) for v in re.findall(r"GLIBC_(\d+\.\d+)", versions))
    print(f"check_package: libraries of the system: {', '.join(needed)}; glibc {newest[0]}.{newest[1]} or newer")
    if newest > GLIBC:
        yield f"the program needs glibc {newest[0]}.{newest[1]}; build packages where it is {GLIBC[0]}.{GLIBC[1]}"
    if not os.access(program, os.X_OK):
        yield "the program is not executable"


def check_windows(program):
    with open(program, "rb") as f:
        data = f.read()
    names = pe_imports(data)
    print(f"check_package: libraries of the system: {', '.join(sorted(names, key=str.lower))}")
    for name in names:
        if name.lower().removesuffix(".dll") not in WINDOWS_SYSTEM and not name.lower().startswith("api-ms-win-"):
            yield f"the program asks for {name}, which is not part of Windows"
    if "activeCodePage".encode() not in data:
        yield "the program has no manifest"


def macho(path):
    """The system libraries, run paths and the oldest macOS of a program for one processor."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"\xcf\xfa\xed\xfe":
        fail("the program is not a Mach-O file for one processor")
    needed, run_paths, oldest = [], [], None
    at = 32
    for _ in range(struct.unpack_from("<I", data, 16)[0]):
        command, size = struct.unpack_from("<II", data, at)
        # LC_LOAD_DYLIB, the weak, re-exported, upward and lazy kind; LC_RPATH; LC_VERSION_MIN_MACOSX; LC_BUILD_VERSION.
        if command in (0xC, 0x80000018, 0x8000001F, 0x80000023, 0x20, 0x8000001C):
            name = data[at + struct.unpack_from("<I", data, at + 8)[0]:at + size].split(b"\0")[0].decode()
            (run_paths if command == 0x8000001C else needed).append(name)
        elif command in (0x24, 0x32):
            version = struct.unpack_from("<I", data, at + (8 if command == 0x24 else 12))[0]
            oldest = (version >> 16, version >> 8 & 255)
        at += size
    return needed, run_paths, oldest


def check_macos(program):
    needed, run_paths, oldest = macho(program)
    print(f"check_package: libraries of the system: {', '.join(n.rsplit('/', 1)[-1] for n in needed)}; "
          f"macOS {oldest[0]}.{oldest[1]} or newer" if oldest else "check_package: no oldest macOS")
    for name in needed:
        if not MACOS_SYSTEM.match(name):
            yield f"the program asks for {name}, which is not part of macOS"
    if run_paths:
        yield f"the program has a run path: {', '.join(run_paths)}"
    if oldest is None or oldest > MACOS:
        yield f"the program is for macOS {oldest}, not for {MACOS[0]}.{MACOS[1]}"
    if not os.access(program, os.X_OK):
        yield "the program is not executable"


def elf_layout(data):
    """The libraries a shared library asks for and the smallest alignment of what is loaded."""
    wide = data[4] == 2
    at, size, count = (struct.unpack_from("<Q", data, 0x20)[0], *struct.unpack_from("<HH", data, 0x36)) if wide else \
                      (struct.unpack_from("<I", data, 0x1C)[0], *struct.unpack_from("<HH", data, 0x2A))
    segments = []
    for i in range(count):
        if wide:
            kind, _, offset, address, _, length, _, align = struct.unpack_from("<IIQQQQQQ", data, at + i * size)
        else:
            kind, offset, address, _, length, _, _, align = struct.unpack_from("<IIIIIIII", data, at + i * size)
        segments.append((kind, offset, address, length, align))
    tags = []
    for kind, offset, _, length, _ in segments:
        if kind == 2:  # PT_DYNAMIC
            tags = list(struct.iter_unpack("<QQ" if wide else "<II", data[offset:offset + length]))
    strings = next(value for tag, value in tags if tag == 5)  # DT_STRTAB, an address
    strings = next(offset + strings - address for kind, offset, address, length, _ in segments
                   if kind == 1 and address <= strings < address + length)
    needed = [data[strings + v:data.index(b"\0", strings + v)].decode() for tag, v in tags if tag == 1]
    return needed, min(align for kind, _, _, _, align in segments if kind == 1)


def check_apk(apk, abis, hidden, scratch):
    """Unpacks the program's own files into the scratch folder and checks everything around them."""
    names = apk.namelist()
    found = sorted({n.split("/")[1] for n in names if n.startswith("lib/")})
    print(f"check_package: for {', '.join(found)}")
    if abis and found != sorted(abis):
        yield f"the APK is for {', '.join(found)}, not for {', '.join(sorted(abis))}"
    for abi in found or ["?"]:
        for library in ANDROID_LIBRARIES:
            name = f"lib/{abi}/{library}"
            if name not in names:
                yield f"missing: {name}"
                continue
            data = apk.read(name)
            needed, align = elf_layout(data)
            for other in needed:
                if other not in ANDROID_SYSTEM and other not in ANDROID_LIBRARIES:
                    yield f"{name} asks for {other}, which is neither Android's nor in the APK"
            if "64" in abi and align < ANDROID_PAGE:
                yield f"{name} is laid out for memory pages of {align} bytes"
            yield from (f"{name} contains {text.decode()}" for text in hidden if text in data)
    known = re.compile(r"^(AndroidManifest\.xml|classes\d*\.dex|resources\.arsc|res/.+|META-INF/.+|DebugProbesKt\.bin"
                       r"|kotlin/.+|assets/(base\.(zip|stamp)|dexopt/.+)|lib/[\w-]+/(libmain|libSDL3|libc\+\+_shared)\.so)$")
    yield from (f"not a file of an APK: {n}" for n in names if not known.match(n))
    if "assets/base.zip" not in names:
        yield "missing: assets/base.zip"
        return
    with zipfile.ZipFile(io.BytesIO(apk.read("assets/base.zip"))) as z:
        z.extractall(os.path.join(scratch, "base"))


def start(root, program, platform):
    command, env = [program], dict(os.environ)
    if platform == "windows":
        wine = shutil.which("wine") or shutil.which("wine64") or fail("--run needs wine for a Windows package")
        command = [wine, program]
        env.setdefault("WINEDEBUG", "-all")
    for option, expected in (("--version", "Blasto PC "), ("--help", "Usage: BlastoPC")):
        result = subprocess.run(command + [option], cwd=root, env=env, capture_output=True, text=True, timeout=300,
                                check=False)
        if result.returncode != 0 or expected not in result.stdout:
            yield f"{option} ended with {result.returncode}:\n{result.stdout}{result.stderr}"
        elif option == "--version":
            print("check_package: " + result.stdout.strip())


def main(argv):
    if len(argv) < 3 or argv[2] not in REQUIRED_MORE:
        sys.exit(__doc__)
    archive, platform, hidden, abis, run = argv[1], argv[2], [], [], False
    rest = iter(argv[3:])
    for option in rest:
        if option == "--run":
            run = True
        elif option == "--hide":
            hidden.append(next(rest).encode())
        elif option == "--abi" and platform == "android":
            abis.append(next(rest))
        else:
            sys.exit(__doc__)

    with tempfile.TemporaryDirectory(prefix="blasto-package-") as scratch:
        problems, total = [], 0
        if platform == "android":
            with zipfile.ZipFile(archive) as z:
                problems += check_apk(z, abis, hidden, scratch)
        elif archive.endswith(".zip"):
            with zipfile.ZipFile(archive) as z:
                z.extractall(scratch)
        else:
            with tarfile.open(archive) as t:
                t.extractall(scratch, **({"filter": "tar"} if hasattr(tarfile, "tar_filter") else {}))
        top = os.listdir(scratch)
        if len(top) != 1:
            fail("; ".join(problems) or f"the archive must hold one folder, not {top}")
        root = os.path.join(scratch, top[0])
        files = sorted(os.path.relpath(os.path.join(d, n), root).replace(os.sep, "/")
                       for d, _, names in os.walk(root) for n in names)
        problems += [f"missing: {name}" for name in REQUIRED + REQUIRED_MORE[platform] if name not in files]
        for name in files:
            path = os.path.join(root, name)
            if not ALLOWED.match(name):
                problems.append(f"not a file of a package: {name}")
            with open(path, "rb") as f:
                data = f.read()
            total += len(data)
            # MoltenVK comes finished from Khronos and tells of the machine it was made on.
            if name != "libMoltenVK.dylib":
                problems += [f"{name} contains {text.decode()}" for text in hidden if text in data]
        if total > MOST_BYTES:
            problems.append(f"{total} bytes in all: too many for a package without game data")
        check = {"linux": check_linux, "windows": check_windows, "macos": check_macos}.get(platform)
        program = os.path.join(root, "BlastoPC.exe" if platform == "windows" else "BlastoPC")
        if check and os.path.exists(program):
            problems += check(program)
            if run:
                problems += start(root, program, platform)
        for problem in problems:
            print("check_package: " + problem, file=sys.stderr)
        if problems:
            sys.exit(1)
        print(f"check_package: {os.path.basename(archive)}: {len(files)} files, {total / 1e6:.1f} MB, complete")


main(sys.argv)
