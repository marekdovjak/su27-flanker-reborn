#!/usr/bin/env bash
# Android's parts of the local check, called by tools/check.sh (build.md "The local check"). Git Bash on Windows, from
# the repository.
#   tools/android/part.sh ready    0 when this machine has what they need, else 1 with what is missing
#   tools/android/part.sh tests    android-tests: the libraries and the tests built for both processors, the x86-64 ones
#                                  run in the emulator, without the flights labelled survey and live
#   tools/android/part.sh app      android-app: the application built for both processors, installed in the emulator,
#                                  flown (app.sh check, check-touch), its pictures against Windows'
#   tools/android/part.sh stop     stops the emulator when one of the parts started it
# The emulator is started when it does not run and left alone when it ran before. Every step has a hard limit of time and
# ends at once when the emulator does (limited.py). REBORN_GAME_DIR, REBORN_TRACES_DIR: the game and the references.
set -euo pipefail
cd "$(dirname "$0")/../.."
# Only the emulator is ever reached from here, whatever device the environment names.
unset REBORN_ANDROID_SERIAL
if [ "${1:-}" = ready ]; then
    # common.sh ends with 2 and a line of what it did not find.
    (. tools/android/common.sh) || exit 1
    . tools/android/common.sh
    [ -f "$ANDROID_HOME/platform-tools/adb.exe" ] && [ -f "$ANDROID_HOME/emulator/emulator.exe" ] \
        || { echo "no adb or no emulator in $ANDROID_HOME (setup.md \"Android\")"; exit 1; }
    [ -n "$(newest "$ANDROID_HOME"/system-images/*/*/x86_64)" ] \
        || { echo "no system image for x86-64 in $ANDROID_HOME (setup.md \"Android\")"; exit 1; }
    exit 0
fi
. tools/android/common.sh
game=${REBORN_GAME_DIR:-} traces=${REBORN_TRACES_DIR:-}
windows=build/windows-msvc-x64
ours=build/check/android-emulator.ours # the process of the emulator a part started

emulator() {
    emulator=$(emulator_process)
    if [ -z "$emulator" ]; then
        mkdir -p build/check
        echo starting > "$ours"
        # An hour at most, whatever happens to this check.
        REBORN_EMULATOR_SECONDS=3600 bash tools/android/emulator.sh start tablet software
        emulator=$(emulator_process)
        echo "$emulator" > "$ours"
    elif [ "$(cat "$ours" 2>/dev/null)" != "$emulator" ]; then
        rm -f "$ours" # of an emulator that is gone
        echo "the emulator runs already (process $emulator): used, and left running"
    fi
}

# step SECONDS SCRIPT ARGUMENT...: one of Android's scripts while the emulator lives.
step() {
    local seconds=$1 begun=$SECONDS status=0
    shift
    limited "$seconds" --while "$emulator" "$BASH" "$@" || status=$?
    echo "== $* ($((SECONDS - begun)) s)"
    [ "$status" = 0 ] || echo "FAILED with $status: $*"
    return "$status"
}

tests() {
    bash tools/android/check.sh build
    emulator
    step 300 tools/android/check.sh data
    # The other 115 recordings and 30 missions, each flown again (labels survey, live): the same code by the same Clang
    # family as linux-clang, and three quarters of the time here.
    step 900 tools/android/check.sh test -- -LE '^(survey|live)$'
}

app() {
    bash tools/android/app.sh build
    emulator
    # A package signed by another checkout's key is in the way.
    step 120 tools/android/app.sh install || { step 60 tools/android/app.sh remove && step 120 tools/android/app.sh install; }
    if [ -z "$game" ]; then
        echo "left out: the application's flights and pictures (no game folder)"
        return 0
    fi
    step 300 tools/android/app.sh check "$game"
    if [ -f "$windows/src/app/Release/reborn.exe" ] && [ -f "$windows/tools/trace-diff/Release/trace-diff.exe" ]; then
        step 180 tools/android/app.sh check-touch "$game"
    else
        echo "left out: the flight by fingers against Windows' (no x64 Release build)"
    fi
    if [ -n "$traces" ] && [ -d "$windows/tests/modern-es2/Release" ] && [ -d "$windows/tests/smooth-pictures/Release" ]; then
        step 600 tools/android/pictures.sh "$traces"
    else
        echo "left out: the application's pictures against Windows' (no references, or Windows drew none: windows-msvc)"
    fi
}

stop() {
    [ -f "$ours" ] || return 0
    # Only the one a part started: another one may run by now.
    case "$(cat "$ours")" in
    starting | "$(emulator_process)") stop_it=1 ;;
    *) [ -n "$(emulator_process)" ] || stop_it=1 ;; # it died: its adb server is left
    esac
    [ -z "${stop_it:-}" ] || bash tools/android/emulator.sh stop
    rm -f "$ours"
}

case "${1:-}" in
tests | app | stop) "$1" ;;
*) echo "ready, tests, app or stop" >&2; exit 2 ;;
esac
