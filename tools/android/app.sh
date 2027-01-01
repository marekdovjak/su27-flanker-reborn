#!/usr/bin/env bash
# The program as an application on Android (build.md "The application on Android"): its library built for the emulator
# and for devices, the package put together without Gradle, installed and started. Git Bash on Windows, from the
# repository.
#   tools/android/app.sh build [x86_64] [arm64-v8a]   the package build/android/app/flanker-reborn.apk with these
#                                                     processors (both without a word), signed by a key made for tests
#   tools/android/app.sh install                      into the emulator (or REBORN_ANDROID_SERIAL's device)
#   tools/android/app.sh remove                       takes it from there with its folder, the game's copy too
#   tools/android/app.sh start [ARGUMENT...]          starts it with this command line
#   tools/android/app.sh log                          the program's and the system's lines about it since that start
#   tools/android/app.sh stop                         ends it
#   tools/android/app.sh check GAME_FOLDER [FOLDER]   the game's files put beside it, a mission flown: its pictures into
#                                                     FOLDER (build/android/app/check), "back", put aside and called
#                                                     back ten times (REBORN_APP_TIMES), a run that ends by itself
#   tools/android/app.sh check-copy GAME_FOLDER [FOLDER]   the game's folder chosen in the system's window and copied, by
#                                                     taps in the emulator: a folder without the game, another version,
#                                                     a full device, a copy given up, the application ended in the
#                                                     middle of one, then the whole one
#   tools/android/app.sh check-menu [FOLDER]          the menu by a finger on the virtual tablet: a mission flown from the
#                                                     list, "back" on every page, put aside, the display off (after check)
#   tools/android/app.sh check-touch GAME_FOLDER [FOLDER]   a take-off by scripted fingers on the device's own layout, its
#                                                     trace replayed headless on Windows the same (after check, which
#                                                     puts the game there)
#   tools/android/app.sh check-gamepad GAME_FOLDER [FOLDER]   the same by a script's gamepad, then by two the system itself
#                                                     has (pad.py): found, flying, taken away and back
#   tools/android/app.sh check-received GAME_FOLDER [FOLDER]   files of the emulator's Download opened with the
#                                                     application and shared to it in the system's own window: not
#                                                     running, running, in a flight; kept, refused, a wrong one (on
#                                                     the virtual tablet, after check)
#   tools/android/app.sh check-player GAME_FOLDER PACKAGE.apk NEWER.apk...   packages installed as a player does, by taps on
#                                                     the .apk in the emulator's Download: the first one anew (what is
#                                                     there is removed), the game copied, then each next one over it:
#                                                     the game, the settings and a mission stay as they were
# REBORN_APP_ASSETS, REBORN_APP_PACKAGE: a folder of files the package carries, another place for it (package-android.sh).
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
package=${REBORN_APP_PACKAGE:-$work/flanker-reborn.apk}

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
    [ -z "${REBORN_APP_ASSETS:-}" ] || test+=(--assets "$REBORN_APP_ASSETS")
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
    local process number pictures=0 left="The window was left: the flight paused" back="Back in the window: the flight goes on"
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
    # The three pictures by the menu's PICTURE and the flight's end by END FLIGHT, at their places on this tablet.
    if device shell wm size | grep -q 'size: 1600x2560\|size: 2560x1600'; then
        device shell input tap 157 90
        sleep 1
        for number in classic-flat classic-smooth modern; do
            device shell input tap 265 326
            until_ 10 said "F12: " "$((++pictures))" || fail "PICTURE gives no $number picture"
            sleep 2
            device exec-out screencap -p > "$out/$number.png"
        done
        device shell input tap 265 225
        until_ 10 said "The sound's gaps: " 1 || fail "END FLIGHT does not end it"
        device logcat -d -s SDL/APP | tr -d '\r' | sed -n "s/.*: \(The sound's gaps\|Refreshes\)/\1/p"
    fi
    # A run that ends leaves no process, whose state the next start would find.
    start --mission "$files/Game/MISSION/${REBORN_APP_MISSION:-AIR1.MIS}" --frames 10
    until_ 60 gone || fail "a run that ended left its process"
    echo "the application flies, takes \"back\" and came back $times times: $out"
}

# The processor's hundredths of a second the application takes in three seconds.
work_of() {
    local at='sed "s/.*) //" /proc/'$1/stat
    device shell "a=\$($at | awk '{ print \$12 + \$13 }'); sleep 3; b=\$($at | awk '{ print \$12 + \$13 }'); echo \$((b - a))" | tr -d '\r'
}

keyboard() { device shell dumpsys input_method | grep -q "mInputShown=$1"; }

check_menu() {
    local out=${1:-$work/check} process away
    device shell wm size | grep -q 'size: 1600x2560\|size: 2560x1600' || fail "the buttons' places are the virtual tablet's"
    device shell "[ -e /sdcard/Android/data/$name/files/Game ]" || fail "no game there: check puts it there"
    mkdir -p "$out"
    start
    until_ 60 said "live background: seen" 1 || fail "no menu"
    process=$(running)
    device exec-out screencap -p > "$out/menu.png"
    device shell input tap 640 640 # MISSIONS
    sleep 2
    device shell input tap 700 815 # the fifth line
    sleep 2
    device exec-out screencap -p > "$out/missions.png"
    device shell input tap 2017 1386 # FLY
    until_ 60 said "The sound: " 1 || fail "FLY does not fly"
    sleep 4
    device shell input keyevent BACK
    sleep 2
    device shell input tap 265 225 # END FLIGHT, on the menu "back" has opened
    until_ 20 said "Flew " 1 || fail "\"back\" does not open the flight's menu"
    sleep 2
    device shell input keyevent BACK # to the missions
    sleep 1.5
    device shell input tap 2080 90 # the search
    until_ 10 keyboard true || fail "no keyboard for the search"
    device shell input keyevent BACK
    until_ 10 keyboard false || fail "\"back\" does not close the keyboard"
    sleep 1
    keyboard false || fail "the keyboard closed comes again"
    device exec-out screencap -p > "$out/missions-back.png"
    for _ in 1 2; do # the first page, nothing
        device shell input keyevent BACK
        sleep 2
    done
    for away in HOME SLEEP; do
        device shell input keyevent "$away"
        sleep 1.5
        [ "$(work_of "$process")" -lt 30 ] || fail "the menu works while nobody sees it ($away)"
        device shell input keyevent WAKEUP
        device shell wm dismiss-keyguard
        device shell am start -W -n "$name/.FlankerActivity" > /dev/null
        sleep 1.5
        [ "$(running)" = "$process" ] || fail "called back after $away: another process"
    done
    device exec-out screencap -p > "$out/menu-back.png"
    device shell input tap 640 450 # CONTINUE
    until_ 60 said "The sound: " 2 || fail "CONTINUE does not fly after the return"
    sleep 4
    device shell input keyevent BACK
    sleep 2
    device shell input tap 265 225
    until_ 20 said "Flew " 2 || fail "the second flight does not end"
    device logcat -d -s SDL/APP | tr -d '\r' | sed -n 's/.*: \(Flew .*\)/\1/p'
    [ "$(device logcat -d -s SDL/APP | tr -d '\r' | sed -n 's/.*: Flew \([^:]*\):.*/\1/p' | sort -u | wc -l)" = 1 ] \
        || fail "CONTINUE flies another mission"
    device shell am force-stop "$name"
    echo "the menu flies a mission, takes \"back\", rests while nobody sees it and goes on after: $out"
}

# flown_start NAME MISSION ARGUMENTS...: the mission flown in the application with the arguments, its trace written on
# the device; flown_same NAME MISSION GAME_FOLDER OUT: the flight's end waited for, what the log says of the controls
# told, the trace replayed headless on Windows the same.
flown_files=/sdcard/Android/data/$name/files
flown_start() {
    local by=$1 mission=$2
    shift 2
    device shell "[ -e $flown_files/Game ]" || fail "no game there: check puts it there"
    device shell "rm -f $flown_files/$by.trace"
    start --game "$flown_files/Game" --mission "$flown_files/Game/MISSION/$mission" --seed 1234 \
        --trace "$flown_files/$by.trace" "$@"
}
flown_same() {
    local by=$1 mission=$2 game=$3 out=$4 build=build/windows-msvc-x64 diff
    local reborn=$build/src/app/Release/reborn.exe
    diff=$(find $build/tools -path '*Release*' -name trace-diff.exe | head -1)
    [ -f "$reborn" ] && [ -n "$diff" ] || { echo "no reborn or trace-diff built for Windows" >&2; exit 2; }
    mkdir -p "$out"
    until_ 240 said "Flew " 1 || fail "the flight by $by does not end"
    sleep 2 # the trace's end, and what the log says after the flight
    device shell am force-stop "$name"
    device logcat -d -s SDL/APP | tr -d '\r' | sed -n 's/.*: \(The \(touch controls\|gamepad\)[: ].*\)/\1/p' \
        | tee "$out/$by.txt"
    device pull "$flown_files/$by.trace" "$out/$by.trace" > /dev/null 2>&1 || fail "no trace"
    device shell "rm -f $flown_files/$by.trace"
    "$reborn" --game "$(cygpath -m "$game")" --mission "$(cygpath -m "$game")/MISSION/$mission" --seed 1234 --headless \
        --controls-from "$out/$by.trace" --trace "$out/$by-headless.trace" > "$out/$by-headless.log" 2>&1 \
        || { tail -5 "$out/$by-headless.log" >&2; fail "no headless replay"; }
    "$diff" "$out/$by.trace" "$out/$by-headless.trace" || fail "the flight by $by is another one headless"
}

# The script of ctest's app-window-touch.
check_touch() {
    local game=${1:?the game\'s folder} out=${2:-$work/check}
    flown_start touch T_FTOFF.MIS --display-clock 60 --frames 420 --touch on --mouse "touch@2=throttle/0/-450+6,touch@10=menu,touch@13=time,touch@16=time,touch@19=menu,touch@110=stick/0/88+60,touch@180=gear,touch@200=head/150/0+4,touch@210=view,touch@225=view,touch@240=menu,touch@244=picture,touch@250=picture,touch@256=picture,touch@330=stick/59/29+40,touch@340=fire+3,touch@350=rudder/60/0+10"
    flown_same touch T_FTOFF.MIS "$game" "$out"
}

# The script of ctest's app-window-gamepad, the touch controls on as they are on a device; then T_FREEF.MIS by the two
# pads pad.py makes in the system: every part of the pad, taken away and back.
check_gamepad() {
    local game=${1:?the game\'s folder} out=${2:-$work/check} pad keys
    flown_start gamepad T_FTOFF.MIS --display-clock 60 --frames 420 --touch on --press ctrl@4+8,a@6,a@8 --gamepad-script "rt@2=100+60,stick@110=0/70+60,b@180,look@190=80/-80+8,rs@202,back@205,look@210=100/30+20,back@235,up@250,right@254,left@256,x@258,y@260,a@262+4,ls@270,down@275,stick@280=80/60+40,rb@330+20,away@360+8,lt@375=60+20"
    flown_same gamepad T_FTOFF.MIS "$game" "$out"
    for pad in xbox dualsense; do
        flown_start $pad T_FREEF.MIS --touch on
        until_ 60 said "The sound: " 1 || fail "no flight"
        python -I tools/android/pad.py $pad 2 rt=100 2 rt=0 lx=-70 0.7 lx=70 0.7 lx=0 ly=60 1 ly=0 lb+ 0.5 lb- rb+ 0.5 rb- x y b ls \
            up right left down rx=80 1 rx=0 rs back 1 back start 1 start lt=60 1 lt=0 a 0.5 \
            | device shell uinput - || fail "the system makes no pad"
        until_ 10 said "The gamepad was taken away" 1 || fail "the pad's end is not seen"
        python -I tools/android/pad.py $pad 2 lx=60 1 lx=0 0.5 | device shell uinput - || fail "the system makes no pad"
        until_ 10 said "The gamepad was taken away" 2 || fail "the pad did not come back"
        device shell input keycombination CTRL_LEFT Q
        flown_same $pad T_FREEF.MIS "$game" "$out"
        keys=$(sed -n 's/^The gamepad: \([0-9]*\) keys given.*/\1/p' "$out/$pad.txt")
        [ -n "$keys" ] && [ "$keys" -gt 10 ] || fail "the pad gave ${keys:-no} keys"
        echo "$pad: $keys keys"
    done
}

# The texts on the screen, a line each: the middle of its place and the text.
texts() {
    device shell "uiautomator dump /sdcard/reborn-ui.xml > /dev/null 2>&1; cat /sdcard/reborn-ui.xml; rm -f /sdcard/reborn-ui.xml" \
        | tr -d '\r' | sed 's/>/>\n/g' \
        | sed -nE 's/.*text="([^"]+)".* bounds="\[([0-9]+),([0-9]+)\]\[([0-9]+),([0-9]+)\]".*/\2 \3 \4 \5 \1/p' \
        | awk '{ x = int(($1 + $3) / 2); y = int(($2 + $4) / 2); $1 = $2 = $3 = $4 = ""; sub(/^ +/, ""); print x, y, $0 }'
}
shown() { texts | grep -q -E "^[0-9]+ [0-9]+ $1\$"; }
# A tap on the text; false when it is not there within the seconds.
tap() {
    local found x y rest
    for _ in $(seq 1 "$(($2 * 2))"); do
        found=$(texts | grep -m 1 -E "^[0-9]+ [0-9]+ $1\$") && break
        sleep 0.5
    done
    [ -n "$found" ] || return 1
    read -r x y rest <<< "$found"
    device shell input tap "$x" "$y"
}
# The folder of the test's own in Download shown to the program.
choose() {
    tap "Choose the folder" 20 || fail "no question for the game's folder"
    tap RebornCheck 20 || fail "the system's window does not show Download"
    tap "$1" 10 || fail "no folder $1"
    tap "USE THIS FOLDER" 10 || fail "$1 cannot be chosen"
    tap ALLOW 10 || true
}
# The copy of the whole folder begun and the application ended in the middle of it: the device itself waits for the files
# the game is known by, as the copy takes only seconds.
end_copying() {
    device shell "rm -rf $1/Game; cd $1; for i in \$(seq 1200); do ls Copying/Game 2> /dev/null | grep -q -i '^su27.exe' && ls Copying/Game | grep -q -i '^fsim.lbb' && am force-stop $name && break; sleep 0.05; done" &
    local waiting=$!
    choose Whole
    until_ 60 gone || { kill "$waiting" 2> /dev/null; fail "no copy to end"; }
    wait "$waiting" || true
    device shell "[ -e $1/Copying ] && [ ! -e $1/Game ]" || fail "the copy ended before the application did"
}
sums() { device shell "cd $1 && find . -type f -exec md5sum {} + | sort" | md5sum; }

check_copy() {
    local game=${1:?the game\'s folder} out=${2:-$work/check} files=/sdcard/Android/data/$name/files
    local test=/sdcard/Download/RebornCheck full=/data/local/tmp/reborn-full free
    mkdir -p "$out"
    device shell "mkdir -p $test/Nothing $test/Wrong; echo x > $test/Nothing/readme.txt; echo x > $test/Wrong/FSIM.LBB; echo x > $test/Wrong/SU27.EXE"
    device push -z zstd --sync "$(cygpath -m "$game")/." "$test/Whole/" | tail -1
    device shell "am force-stop $name; rm -rf $files/Game"
    start
    choose Nothing
    until_ 20 said "does not hold" 1 || fail "a folder without the game is not told"
    choose Wrong
    until_ 20 said "was not found in" 1 || fail "another version is not told"
    free=$(device shell "df -k /sdcard" | awk 'END { print int($4 / 1024) }')
    device shell "fallocate -l $(((free - 100) * 1048576)) $full"
    choose Whole
    until_ 60 said "MB free" 1 || { device shell rm -f "$full"; fail "a full device is not told"; }
    device shell rm -f "$full"
    choose Whole
    tap Cancel 20 || fail "a copy cannot be cancelled"
    until_ 20 said "given up" 1 || fail "a copy cancelled goes on"
    device shell "[ ! -e $files/Copying ]" || fail "half a copy is left"
    end_copying "$files"
    start
    until_ 20 device shell "[ ! -e $files/Copying ]" || fail "half a copy stays after the next start"
    until_ 20 shown "Choose the folder" || fail "half a copy is taken for the game"
    end_copying "$files"
    device shell "cp -r $test/Whole $files/Game" # the player brings the game by the cable instead
    start
    until_ 20 said "Found Su-27" 1 || fail "the game brought by the cable is not found"
    device shell "[ ! -e $files/Copying ]" || fail "half a copy stays beside the game"
    device shell "am force-stop $name; rm -rf $files/Game"
    start
    choose Whole
    sleep 3
    device exec-out screencap -p > "$out/copy.png"
    until_ 100 said "Found Su-27" 1 || fail "the game copied is not found"
    [ "$(sums $files/Game)" = "$(sums $test/Whole)" ] || fail "the copy differs"
    sleep 2
    device exec-out screencap -p > "$out/copied.png"
    device shell "am force-stop $name; rm -rf $test"
    echo "the game is copied whole; a wrong folder, a full device and a copy given up are told, one ended in the middle leaves nothing: $out"
}

# A file of Download opened with the application in the system's own window, as a person does it.
open_file() {
    device shell am start -W -a android.intent.action.VIEW_DOWNLOADS > /dev/null
    tap "$1" 20 || fail "the system's window does not show $1"
    tap "(Open with )?Flanker Reborn" 20 || fail "the application is not offered for $1"
    tap "Just once" 3 || true # not asked where the application is the only one
}
# Two of them shared to it at once: one held, the other touched, the window's own button.
share_files() {
    local x y rest at
    device shell am start -W -a android.intent.action.VIEW_DOWNLOADS > /dev/null
    until_ 20 shown "$1" || fail "the system's window does not show $1"
    read -r x y rest <<< "$(texts | grep -m 1 -E "^[0-9]+ [0-9]+ $1\$")"
    device shell input swipe "$x" "$y" "$x" "$y" 1200
    tap "$2" 10 || fail "no $2"
    at=$(device shell "uiautomator dump /sdcard/reborn-ui.xml > /dev/null 2>&1; cat /sdcard/reborn-ui.xml; rm -f /sdcard/reborn-ui.xml" \
        | tr -d '\r' | sed 's/>/>\n/g' \
        | sed -nE 's/.*content-desc="Share".* bounds="\[([0-9]+),([0-9]+)\]\[([0-9]+),([0-9]+)\]".*/\1 \2 \3 \4/p' | head -1 \
        | awk '{ print int(($1 + $3) / 2), int(($2 + $4) / 2) }')
    [ -n "$at" ] || fail "the system's window has no button to share"
    device shell input tap $at
    tap "Flanker Reborn" 20 || fail "the application is not among those to share to"
    device shell "am force-stop com.google.android.documentsui; am force-stop com.android.documentsui" # it keeps the choice
}

check_received() {
    local game=${1:?the game\'s folder} out=${2:-$work/check} files=/sdcard/Android/data/$name/files from=/sdcard/Download
    local own=$work/received file process keep="1565 962" address
    device shell wm size | grep -q 'size: 1600x2560\|size: 2560x1600' || fail "the buttons' places are the virtual tablet's"
    device shell "[ -e $files/Game ]" || fail "no game there: check puts it there"
    mkdir -p "$out" "$own"
    # The game's own with a word more at the end, which nothing reads: other files, sound as before.
    for file in first.mis second.trk third.mis fourth.mis; do
        cat "$game/MISSION/$([ "$file" = second.trk ] && echo AIR1.TRK || echo T_FREEF.MIS)" > "$own/$file"
        printf '%s' "$file" >> "$own/$file"
    done
    echo "no mission" > "$own/wrong.mis"
    device shell "am force-stop $name; rm -rf $files/Reborn/missions $files/Reborn/tracks"
    for file in first.mis second.trk third.mis fourth.mis wrong.mis; do
        device push "$own/$file" "$from/$file" > /dev/null 2>&1
        device shell "content call --method scan_file --uri content://media --arg $from/$file" > /dev/null
    done
    device logcat -c
    open_file first.mis # the application does not run
    until_ 60 said "Asked whether to keep 1 opened file: first.MIS" 1 || fail "not asked at the start"
    process=$(running)
    sleep 1.5
    device exec-out screencap -p > "$out/received.png"
    device shell input tap $keep
    until_ 10 said "Kept " 1 || fail "KEEP IT keeps nothing" # "It is yours" gives way to the next question
    open_file second.trk # it runs
    until_ 20 said "Asked whether to keep 1 opened file: second.TRK" 1 || fail "not asked while it runs"
    sleep 1.5
    device shell input keyevent BACK # a no
    open_file wrong.mis
    until_ 20 said "left out: wrong.mis" 1 || fail "a file that is no mission is not told"
    sleep 1
    device shell input keyevent BACK
    share_files second.trk third.mis
    until_ 20 said "Asked whether to keep 2 opened files" 1 || fail "two shared are not asked about"
    sleep 1.5
    device exec-out screencap -p > "$out/received-two.png"
    device shell input tap $keep
    until_ 10 said "Kept " 3 || fail "KEEP THEM does not keep two"
    sleep 1.5
    device shell input keyevent BACK
    sleep 1
    device shell input tap 640 450 # FIRST FLIGHT
    until_ 60 said "The sound: " 1 || fail "no flight"
    sleep 2
    open_file fourth.mis
    until_ 20 said "Back in the window" 1 || fail "the flight does not go on"
    sleep 2
    [ "$(lines "fourth.MIS")" = 0 ] || fail "asked in the flight"
    device shell input keyevent BACK
    sleep 2
    device shell input tap 265 225 # END FLIGHT
    until_ 20 said "Asked whether to keep 1 opened file: fourth.MIS" 1 || fail "not asked after the flight"
    sleep 1.5
    device shell input keyevent BACK
    [ "$(running)" = "$process" ] || fail "another process"
    for file in first.mis second.trk third.mis; do
        address=$files/Reborn/$([ "$file" = second.trk ] && echo tracks/second.TRK || echo "missions/${file%.mis}.MIS")
        [ "$(device shell "md5sum < $address")" = "$(device shell "md5sum < $from/$file")" ] || fail "$file is another one"
    done
    [ "$(device shell "ls $files/Reborn/missions $files/Reborn/tracks" | grep -c -i '\.mis\|\.trk')" = 3 ] \
        || fail "more files than those kept"
    # Not from the list of the last applications again, and never a path, which could be one of the program's own.
    address=content://media/external/file/$(device shell "content query --uri content://media/external/file --projection _id --where \"_display_name='fourth.mis'\"" \
        | tr -d '\r' | sed -n 's/.*_id=//p' | head -1)
    for file in "-f 0x10100000 -d $address" "-d file://$from/fourth.mis"; do
        device shell am force-stop "$name"
        device logcat -c
        device shell "am start -W -n $name/.FlankerActivity -a android.intent.action.VIEW -t application/octet-stream $file" > /dev/null
        until_ 60 said "live background: seen" 1 || fail "no menu"
        sleep 1
        [ "$(lines "Asked")" = 0 ] || fail "asked again: $file"
    done
    device shell "am force-stop $name; rm -f $from/first.mis $from/second.trk $from/third.mis $from/fourth.mis $from/wrong.mis"
    echo "missions and a recording opened and shared are asked about and kept, in a flight after it, a wrong one told: $out"
}

# Where a text of several lines ends with $1, a link of its own there.
last_line() {
    device shell "uiautomator dump /sdcard/reborn-ui.xml > /dev/null 2>&1; cat /sdcard/reborn-ui.xml; rm -f /sdcard/reborn-ui.xml" \
        | tr -d '\r' | sed 's/>/>\n/g' \
        | sed -nE "s/.*text=\"[^\"]*$1\".* bounds=\"\[([0-9]+),[0-9]+\]\[([0-9]+),([0-9]+)\]\".*/\1 \2 \3/p" | head -1 \
        | awk '{ print int(($1 + $2) / 2), $3 - 20 }'
}
# A package tapped in the system's own window for files, then the installer's button ($2). The first time the system
# asks whether that window may install.
tap_package() {
    local file=/sdcard/Download/$(basename "$1") at
    device push "$1" "$file" > /dev/null 2>&1
    device shell "content call --method scan_file --uri content://media --arg $file" > /dev/null
    device shell "am force-stop com.google.android.documentsui; am force-stop com.android.documentsui"
    device shell am start -W -a android.intent.action.VIEW_DOWNLOADS > /dev/null
    tap "$(basename "$1")" 20 || fail "the system's window does not show $(basename "$1")"
    tap "(Package installer)" 3 || true
    if tap "(Settings|SETTINGS)" 5; then
        tap "Allow from this source" 10 || fail "installing cannot be allowed"
        for _ in 1 2 3 4 5; do # a slow device loses the first one
            sleep 1
            shown "Allow from this source" || break
            device shell input keyevent BACK
        done
    fi
    tap "$2" 20 || fail "the installer does not offer \"$2\": $(texts | tr '\n' ';')"
    # Google's Play Protect does not know it: installed as it is, never sent to Google by a check.
    for _ in $(seq 1 20); do
        shown "(Done|DONE)" && break
        at=$(last_line "Install without scanning")
        if [ -n "$at" ]; then device shell input tap $at; else tap "More details" 1 || true; fi
        sleep 1
    done
    tap "(Done|DONE)" 20 || fail "not installed: $(texts | tr '\n' ';')"
    device shell rm -f "$file"
}

check_player() {
    local game=${1:?the game\'s folder} first=${2:?the package} files=/sdcard/Android/data/$name/files out=$work/check
    local test=/sdcard/Download/RebornCheck before after process
    shift 2
    case "$serial" in emulator-*) ;; *) fail "it removes the application: for the emulator alone" ;; esac
    mkdir -p "$out"
    device uninstall "$name" > /dev/null 2>&1 || true
    device shell "rm -rf $files"
    device push -z zstd --sync "$(cygpath -m "$game")/." "$test/Whole/" | tail -1
    tap_package "$first" "(Install|INSTALL)"
    start
    choose Whole
    until_ 100 said "Found Su-27" 1 || fail "the game copied is not found"
    until_ 60 said "live background: seen" 1 || fail "no menu"
    device shell "am force-stop $name; rm -rf $test"
    # What a player leaves there: a setting changed, a mission of their own.
    device shell "cd $files/Reborn && echo 'callsign = CHECKED' >> reborn.ini && mkdir -p missions && cp ../Game/MISSION/AIR1.MIS missions/MINE.MIS"
    for package in "$@"; do
        before=$(sums "$files")
        tap_package "$package" "(Update|UPDATE)"
        after=$(sums "$files")
        [ "$before" = "$after" ] || fail "$(basename "$package") changed what was there"
        start
        until_ 60 said "live background: seen" 1 || fail "no menu after $(basename "$package")"
        [ "$(lines "Found Su-27")" = 1 ] || fail "the game is not found after $(basename "$package")"
        sleep 1
        device exec-out screencap -p > "$out/player.png"
        device shell "am force-stop $name; grep -q '^callsign = CHECKED' $files/Reborn/reborn.ini" || fail "the setting is lost"
        echo "$(basename "$package"): an update, everything as it was"
    done
    # A player's package takes no command line, as any application may start it.
    start --view > /dev/null
    until_ 60 said "live background: seen" 1 || fail "a command line is taken"
    device shell am force-stop "$name"
    echo "installed by taps, the game and the settings kept over $# updates: $out"
}

case "${1:-}" in
check-player) shift; check_player "$@" ;;
check-received) shift; check_received "$@" ;;
check) shift; check "$@" ;;
check-copy) shift; check_copy "$@" ;;
check-menu) shift; check_menu "$@" ;;
check-touch) shift; check_touch "$@" ;;
check-gamepad) shift; check_gamepad "$@" ;;
build) shift; build "$@" ;;
install) device install -r "$package" ;;
remove) device uninstall "$name" ;;
start) shift; start "$@" ;;
stop) device shell am force-stop "$name" ;;
log) device logcat -d -v time SDL:V SDL/APP:V AndroidRuntime:E DEBUG:E libc:E ActivityManager:W libEGL:W '*:S' | tr -d '\r' ;;
*) echo "build, install, remove, start, log, stop, check, check-copy, check-menu, check-touch, check-gamepad or check-received" >&2; exit 2 ;;
esac
