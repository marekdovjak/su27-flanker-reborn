#!/usr/bin/env bash
# Builds the portable libraries and their tests for Android (x86-64, the emulator's; ARM 64, the devices'), warnings
# as errors, and runs the x86-64 ones in this project's emulator by this PC's ctest (build.md "The tests in the
# emulator"). Git Bash on Windows, from the repository.
#   tools/android/check.sh [build] [data] [test]        without a word all three, one after the other
#     build   both processors, Release
#     data    starts the emulator (tools/android/emulator.sh) when it does not run and sends it the game's files and
#             the references the unit tests read by themselves (about 4 GB once, later only what changed)
#     test    ctest in the emulator, REBORN_JOBS (4) at a time; more of ctest's own options after --.
#             REBORN_ANDROID_PRESET=android-arm64: the ARM 64 programs, where the device or the image runs them
# REBORN_GAME_DIR, REBORN_TRACES_DIR: the game folder and the reference traces, at the first configure (else the tests
# that need them are skipped); later the build folder knows them. The emulator goes on running:
# tools/android/emulator.sh stop.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tools/android/common.sh
jobs=${REBORN_JOBS:-4}
parts=() more=()
while [ $# -gt 0 ]; do
    case "$1" in
    build | data | test) parts+=("$1") ;;
    --) shift; more=("$@"); break ;;
    *) echo "build, data, test, not $1" >&2; exit 2 ;;
    esac
    shift
done
[ ${#parts[@]} -gt 0 ] || parts=(build data test)

# What a build folder was configured with.
known() { sed -n "s/^$2:[A-Z]*=//p" "build/$1/CMakeCache.txt" 2>/dev/null | tr -d '\r'; }

build() {
    local preset
    for preset in android-x64 android-arm64; do
        if [ ! -f "build/$preset/build.ninja" ] && [ ! -f "build/$preset/build-Release.ninja" ]; then
            msvc cmake --preset "$preset" "-DREBORN_GAME_DIR=${REBORN_GAME_DIR:-}" "-DREBORN_TRACES_DIR=${REBORN_TRACES_DIR:-}"
        fi
        msvc cmake --build --preset "$preset-release" -j "$jobs"
    done
}

data() {
    adb devices | tr -d '\r' | grep -q "^$serial[[:space:]]device$" || tools/android/emulator.sh start tablet software
    # A path of this PC under one folder there is the same path (device-run/DeviceRun.cpp).
    # tests/tracks too: the unit tests look for it beside their own source.
    local there=/data/local/tmp/reborn/pc here game traces
    here=$(cygpath -m "$PWD")
    device shell mkdir -p "'$there/$here/tests/tracks'"
    device push -z zstd --sync tests/tracks/. "$there/$here/tests/tracks/" | tail -1
    game=$(known android-x64 REBORN_GAME_DIR)
    traces=$(known android-x64 REBORN_TRACES_DIR)
    if [ -n "$game" ]; then
        device shell mkdir -p "'$there/$game'"
        device push -z zstd --sync "$game/." "$there/$game/" | tail -1
    fi
    if [ -n "$traces" ]; then
        device shell mkdir -p "'$there/$traces/frames'"
        device push -z zstd --sync "$traces/frames/." "$there/$traces/frames/" | tail -1
        device push -z zstd --sync "$traces"/*.* "$there/$traces/" | tail -1
    fi
}

test_() { msvc ctest --preset "${REBORN_ANDROID_PRESET:-android-x64}-release" -j "$jobs" --timeout 900 "${more[@]}"; }

for part in "${parts[@]}"; do
    case "$part" in
    test) test_ ;;
    *) "$part" ;;
    esac
done
