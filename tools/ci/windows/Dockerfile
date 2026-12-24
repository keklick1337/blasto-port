# The system the Windows packages are cross compiled and tested on (docs/BUILDING.md): MinGW-w64 with POSIX threads,
# GCC 14, and wine for the tests.
FROM debian:trixie
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64 gcc libc6-dev \
    cmake ninja-build python3 git ca-certificates xz-utils zip glslang-tools wine wine64 \
 && update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix \
 && update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix \
 && rm -rf /var/lib/apt/lists/*
