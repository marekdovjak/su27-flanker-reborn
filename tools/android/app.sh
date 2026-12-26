#!/usr/bin/env bash
# The program as an application on Android (build.md "The application on Android"): its library built for the emulator
# and for devices, the package put together without Gradle, installed and started. Git Bash on Windows, from the
# repository.
#   tools/android/app.sh build [x86_64] [arm64-v8a]   the package build/android/app/flanker-reborn.apk with these
#                                                     processors (both without a word), signed by a key made for tests
#   tools/android/app.sh install                      into the emulator (or REBORN_ANDROID_SERIAL's device)
#   tools/android/app.sh start [ARGUMENT...]          starts it with this command line
#   tools/android/app.sh log                          the program's and the system's lines about it since that start
#   tools/android/app.sh stop                         ends it
#   tools/android/app.sh check GAME_FOLDER [FOLDER]   the game's files put beside it, a mission flown: its pictures into
#                                                     FOLDER (build/android/app/check), "back", put aside and called
#                                                     back ten times (REBORN_APP_TIMES), a run that ends by itself
# REBORN_APP_CONFIG: Release (default) or Debug. REBORN_ANDROID_KEY: the key of a package for a player, with
# REBORN_ANDROID_KEY_PASSWORD; without it the package is one for tests: open to a debugger, and the only one that takes
# a command line.
# SDL's source is the one the desktop build downloaded (build/windows-msvc-x64/_deps/sdl3-src, this checkout's or the
# main one's), or REBORN_SDL_SOURCE; without any CMake downloads it as the desktop build does.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tools/android/common.sh
jobs=${REBORN_JOBS:-4}
config=${REBORN_APP_CONFIG:-Release}
name=io.github.marekdovjak.su27flankerreborn
work=build/android/app
package=$work/flanker-reborn.apk

build() {
    local abis=("$@") abi preset libraries=() source main options=()
    [ ${#abis[@]} -gt 0 ] || abis=(x86_64 arm64-v8a)
    main="$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")"
    source=${REBORN_SDL_SOURCE:-$(newest build/windows-msvc-x64/_deps/sdl3-src || newest "$main/build/windows-msvc-x64/_deps/sdl3-src")}
    mkdir -p "$work"
    for abi in "${abis[@]}"; do
        case "$abi" in
        x86_64) preset=android-app-x64 ;;
        arm64-v8a) preset=android-app-arm64 ;;
        *) echo "x86_64 or arm64-v8a, not $abi" >&2; exit 2 ;;
        esac
        [ -z "$source" ] || options=("-DFETCHCONTENT_SOURCE_DIR_SDL3=$(cygpath -am "$source")")
        if [ ! -f "build/$preset/build-$config.ninja" ]; then
            msvc cmake --preset "$preset" "${options[@]}" > "$work/configure-$abi.log" 2>&1 \
                || { tail -40 "$work/configure-$abi.log"; exit 1; }
        fi
        msvc cmake --build --preset "$preset-$(echo "$config" | tr 'A-Z' 'a-z')" --target reborn -j "$jobs" \
            > "$work/build-$abi.log" 2>&1 || { grep -E 'error|FAILED' -A6 "$work/build-$abi.log" | head -80; exit 1; }
        libraries+=(--lib "$abi=build/$preset/src/app/$config/libmain.so")
        [ -n "$source" ] || source=build/$preset/_deps/sdl3-src
    done
    local version test=()
    version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "build/$preset/CMakeCache.txt" | tr -d '\r')
    [ -n "${REBORN_ANDROID_KEY:-}" ] || test=(--debuggable)
    python -I tools/android/package.py --manifest src/app/android/AndroidManifest.xml \
        --java "$source/android-project/app/src/main/java" --java src/app/android/java --res src/app/android/res \
        "${libraries[@]}" --strip "${test[@]}" --version-name "$version" \
        --version-code "$(echo "$version" | awk -F. '{ print $1 * 10000 + $2 * 100 + $3 }')" \
        --work "$work" --out "$package"
}

# The arguments as one of am's string arrays, whose commas are escaped; quoted once more for the device's shell.
start() {
    local list="" argument
    for argument in "$@"; do
        list+=${list:+,}${argument//,/\\,}
    done
    device logcat -c
    if [ -n "$list" ]; then
        device shell "am start -S -W -n $name/.FlankerActivity --esa arguments '${list//\'/\'\\\'\'}'"
    else
        device shell "am start -S -W -n $name/.FlankerActivity"
    fi | tr -d '\r' | grep -E 'Status|TotalTime|Error'
}

running() { device shell pidof "$name" | tr -d '\r' || true; }
lines() { device logcat -d -s SDL/APP | tr -d '\r' | grep -c -F "$1" || true; }
fail() { "$0" log | tail -40 >&2; echo "app check: $*" >&2; exit 1; }

# until SECONDS COMMAND...: waits for it, that long at most.
until_() {
    local left=$(($1 * 4)); shift
    until "$@"; do
        left=$((left - 1))
        [ "$left" -gt 0 ] || return 1
        sleep 0.25
    done
}
said() { [ "$(lines "$1")" -ge "$2" ]; }
gone() { [ -z "$(running)" ]; }

check() {
    local game=${1:?the game\'s folder} out=${2:-$work/check} files=/sdcard/Android/data/$name/files times=${REBORN_APP_TIMES:-10}
    local process number left="The window was left: the flight paused" back="Back in the window: the flight goes on"
    mkdir -p "$out"
    # The folder is the application's: made by its first start.
    start > /dev/null
    until_ 20 device shell "[ -d $files/Reborn ]" || fail "the application made no folder"
    device shell am force-stop "$name"
    device push -z zstd --sync "$(cygpath -m "$game")/." "$files/Game/" | tail -1
    start --mission "$files/Game/MISSION/${REBORN_APP_MISSION:-AIR1.MIS}"
    until_ 60 said "The picture: " 1 || fail "no picture"
    process=$(running)
    [ -n "$process" ] || fail "it ended by itself"
    sleep 4
    device exec-out screencap -p > "$out/flight.png"
    device shell input keyevent BACK
    sleep 1
    [ "$(running)" = "$process" ] || fail "\"back\" ended it"
    [ "$(lines "$left")" = 0 ] || fail "\"back\" left the window"
    for number in $(seq 1 "$times"); do
        device shell input keyevent HOME
        until_ 10 said "$left" "$number" || fail "put aside $number: not paused"
        sleep 1
        device shell am start -W -n "$name/.FlankerActivity" > /dev/null
        until_ 10 said "$back" "$number" || fail "called back $number: does not go on"
        [ "$(running)" = "$process" ] || fail "called back $number: another process"
    done
    sleep 1
    device exec-out screencap -p > "$out/back.png"
    sleep 1
    device exec-out screencap -p > "$out/later.png"
    ! cmp -s "$out/back.png" "$out/later.png" || fail "nothing moves after $times returns"
    echo "context made anew: $(lines "OpenGL context: a new one") of $times"
    # A run that ends leaves no process, whose state the next start would find.
    start --mission "$files/Game/MISSION/${REBORN_APP_MISSION:-AIR1.MIS}" --frames 10
    until_ 60 gone || fail "a run that ended left its process"
    echo "the application flies, takes \"back\" and came back $times times: $out"
}

case "${1:-}" in
check) shift; check "$@" ;;
build) shift; build "$@" ;;
install) device install -r "$package" ;;
start) shift; start "$@" ;;
stop) device shell am force-stop "$name" ;;
log) device logcat -d -v time SDL:V SDL/APP:V AndroidRuntime:E DEBUG:E libc:E ActivityManager:W libEGL:W '*:S' | tr -d '\r' ;;
*) echo "build, install, start, log, stop or check" >&2; exit 2 ;;
esac
