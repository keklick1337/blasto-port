# The system the Linux packages are built on: the oldest C library they run with is its own (docs/BUILDING.md).
FROM ubuntu:22.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++-12 cmake ninja-build pkg-config python3 git ca-certificates xz-utils file binutils desktop-file-utils \
    glslang-tools libgl-dev libegl-dev libgles-dev \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
    libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libdrm-dev libgbm-dev libudev-dev libdbus-1-dev \
    libpulse-dev libasound2-dev libpipewire-0.3-dev libusb-1.0-0-dev \
 && rm -rf /var/lib/apt/lists/*
