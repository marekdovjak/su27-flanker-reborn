# Where the Linux program is built and tested (.claude/docs/build.md "Building for Linux"): GCC 13 on Debian 12, whose
# older C library decides on how old a system the program still starts. Made by tools/linux/container.sh.
FROM gcc:13-bookworm

RUN echo 'deb http://deb.debian.org/debian bookworm-backports main' > /etc/apt/sources.list.d/backports.list \
    && apt-get update -qq \
    && apt-get install -y --no-install-recommends -t bookworm-backports cmake \
    && apt-get install -y --no-install-recommends ninja-build \
        # What SDL3 needs to be built with the window, the sound and the joystick of every desktop. It opens these
        # libraries when it starts and does without one that is not there, so the program itself does not need them.
        libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
        libwayland-dev libxkbcommon-dev libdecor-0-dev libdrm-dev libgbm-dev \
        libgl-dev libegl-dev libgles-dev \
        libasound2-dev libpulse-dev libpipewire-0.3-dev libdbus-1-dev libudev-dev \
        # The tests' screen, X11 and Wayland, drawn by the processor.
        xvfb xauth weston libgl1-mesa-dri libglx-mesa0 libegl-mesa0 libgles2 \
        # The checks of the package.
        binutils desktop-file-utils \
    && rm -rf /var/lib/apt/lists/*
