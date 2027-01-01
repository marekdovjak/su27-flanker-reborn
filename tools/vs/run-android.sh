#!/usr/bin/env bash
# What Ctrl+F5 starts in the solution vs/android (build.md "A Visual Studio solution for Android"): the package app.sh
# built last is installed and started, its log shown in this window until a key is pressed.
#   tools/vs/run-android.sh Emulator              in this project's emulator, started first when it does not run
#   tools/vs/run-android.sh Device [SERIAL]       on the device; HOST:PORT for one over the network (vs/local.props);
#                                                 without a word the only one connected
set -uo pipefail
cd "$(dirname "$0")/../.."
kind=${1:-Emulator}
unset REBORN_ANDROID_SERIAL
. tools/android/common.sh

# The window closes with this program: its last line is to be read first.
fail() {
    echo "$*" >&2
    read -r -n 1 -s -p "Any key closes this window."
    exit 1
}

if [ "$kind" = Device ]; then
    wanted=${2:-}
    case "$wanted" in *:*) timeout 30 "$ANDROID_HOME/platform-tools/adb.exe" connect "$wanted" ;; esac
    if [ -z "$wanted" ]; then
        wanted=$(timeout 30 "$ANDROID_HOME/platform-tools/adb.exe" devices | tr -d '\r' | awk '$2 == "device" && $1 !~ /^emulator-/ { print $1 }')
        [ "$(echo "$wanted" | wc -w)" = 1 ] || fail "Not one device but these: ${wanted:-none}. Name it in vs/local.props: RebornAndroidDevice."
    fi
    export REBORN_ANDROID_SERIAL=$wanted
elif [ -z "$(emulator_process)" ]; then
    echo "The emulator starts (it has no window of its own; tools/android/emulator.sh)"
    # In a hidden window of its own: in this one it would end with it.
    started=build/android/emulator-start.log
    mkdir -p build/android
    : > "$started"
    powershell.exe -NoProfile -Command "Start-Process -WindowStyle Hidden '$(cygpath -w "$BASH")' '-c \"bash tools/android/emulator.sh start > $started 2>&1; echo ended >> $started\"'"
    until grep -q '^ended' "$started"; do
        [ "$SECONDS" -lt 300 ] || fail "The emulator did not start in $SECONDS s ($started)."
        sleep 1
    done
    cat "$started"
    [ -n "$(emulator_process)" ] || fail "The emulator did not start."
fi
. tools/android/common.sh

bash tools/android/app.sh install || fail "Not installed. A package signed by another key is in the way? 'bash tools/android/app.sh remove' takes it away with the game's copy in it."
bash tools/android/app.sh start || fail "Not started."
echo "== The program runs. S stops it; any other key leaves it running and closes this window."
MSYS_NO_PATHCONV=1 "$ANDROID_HOME/platform-tools/adb.exe" -s "$serial" logcat -v time SDL:V SDL/APP:V AndroidRuntime:E DEBUG:E libc:E '*:S' &
log=$!
read -r -n 1 -s key
kill "$log" 2>/dev/null
case "$key" in s | S) bash tools/android/app.sh stop ;; esac
exit 0
