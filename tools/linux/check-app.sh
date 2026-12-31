#!/usr/bin/env bash
# The whole program built and tested on Linux in a container (.claude/docs/build.md "Building for Linux"): warnings as
# errors, then the tests with a window on a screen of memory, drawn by the processor, and a flight on Wayland. In WSL or
# on a Linux machine with Docker, from the repository; the tests without a window are tools/check-linux.sh's.
#   tools/linux/check-app.sh [CTEST'S ARGUMENTS ...]     without any: the tests with the label "window"
# The build folder is ~/reborn-build/linux-app (REBORN_LINUX_APP_WORK). REBORN_GAME_DIR: the game folder, copied there
# once onto a disk that tells capitals from small letters; REBORN_TRACES_DIR: the reference traces (without them the
# tests that need them are skipped). REBORN_JOBS: how many compilers at once (6). REBORN_TEST_JOBS: ctest's -j (as many);
# a test with a window counts as three of them, so 6 are two such tests at once, 9 three.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tools/linux/common.sh
work="${REBORN_LINUX_APP_WORK:-$HOME/reborn-build/linux-app}"
jobs="${REBORN_JOBS:-6}"
test_jobs="${REBORN_TEST_JOBS:-$jobs}"
game="${REBORN_GAME_DIR:-}" traces="${REBORN_TRACES_DIR:-}" mounts=()
mkdir -p "$work/build"
give_archives "$work/build"
if [ -n "$game" ]; then
    mkdir -p "$work/game" && cp -ru "$game/." "$work/game/"
    game="$work/game"
fi
[ -z "$traces" ] || mounts=(-v "$traces:$traces:ro")
[ $# -gt 0 ] || set -- -L window

# A build folder another checkout configured is configured anew for this one.
if [ -f "$work/build/CMakeCache.txt" ] && ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$PWD" "$work/build/CMakeCache.txt"; then
    rm -rf "$work/build/CMakeCache.txt" "$work/build/CMakeFiles"
fi
in_container "$work" -- cmake -S "$PWD" -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DREBORN_WARNINGS_AS_ERRORS=ON \
    -DREBORN_TEST_GPUS=0 -DREBORN_GAME_DIR="$game" -DREBORN_TRACES_DIR="$traces" > "$work/configure.log" 2>&1 ||
    { cat "$work/configure.log"; exit 1; }
check_sdl_parts "$work/configure.log"
in_container "$work" -- cmake --build build -j "$jobs"

# The processor draws, two threads for each program: many can run at once.
drawn=(-e LIBGL_ALWAYS_SOFTWARE=1 -e LP_NUM_THREADS=2 -e XDG_RUNTIME_DIR=/tmp --shm-size=1g "${mounts[@]}")
in_container "$work" "${drawn[@]}" -e SDL_VIDEO_DRIVER=x11 -- \
    xvfb-run -a -s "-screen 0 2560x1440x24" ctest --test-dir build --output-on-failure -j "$test_jobs" "$@"
# The tests that compared their pictures passed: gigabytes nobody looks at. After a failure they stay.
rm -rf "$work"/build/tests/{smooth-pictures,modern-es2,modern-pictures,modern-pictures-depth24}

# Wayland, by a compositor without a screen: the window shown there, in it and over the whole screen.
[ -n "$game" ] || exit 0
in_container "$work" "${drawn[@]}" -e SDL_VIDEO_DRIVER=wayland -e WAYLAND_DISPLAY=reborn -- bash -c '
    weston --backend=headless-backend.so --use-gl --socket=reborn --width=1920 --height=1080 --idle-time=0 > weston.log 2>&1 &
    for try in $(seq 50); do [ -S /tmp/reborn ] && break; sleep 0.1; done
    while read -r size way; do
        timeout 100 build/src/app/reborn --game game --mission T_FREEF.MIS --steps 60 --display-clock 60 --sound off \
            --user wayland --capture "$PWD/wayland.bmp" $way > wayland.log 2>&1 && grep -q "^Ended after" wayland.log &&
            grep -q "^Wrote .*wayland\.bmp: .*, ${size/x/ x }$" wayland.log ||
            { cat weston.log wayland.log; echo "Wayland, $way: failed"; exit 1; }
        echo "Wayland, $way: a picture of $size"
    done <<WAYS
1280x720 --size 1280x720
1920x1080 --fullscreen
WAYS'
