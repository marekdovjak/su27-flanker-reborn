#!/usr/bin/env bash
# Builds everything (the libraries, reborn.app with SDL3, the tests, the desktop tools) on a Mac over SSH with Apple
# Clang (its own processor), warnings as errors, and runs ctest there.
#   tools/check-mac.sh USER@HOST [TRACES [GAME]]
# REBORN_MAC_SSH: more options for ssh (tools/mac-common.sh). The tests that open a window (the label `window`) need
# somebody signed in at the Mac's screen and the screen unlocked; behind a locked one they are left out and a line
# "left out: ..." says so. REBORN_MAC_WINDOWS=0 leaves them out always.
# The Mac needs Xcode (or its command line tools), CMake and Ninja on the login shell's PATH and this machine's key
# (setup.md "A Mac"). The repository's files (tracked and changed, not ignored) go to ~/reborn-check/src on the Mac,
# the build to ~/reborn-check/build; TRACES, a folder of reference traces (local material), to ~/reborn-check/traces
# (the folders beside it that tests/tracks/*.txt name, the flights' own recordings, beside it there), kept there: a run
# sends only the files that are new or changed (by size and time), some at a time, so a copy cut short goes on where it
# stopped. Of M6g's survey and live missions (m6g/, m6g-live/: tens of gigabytes) only what the tests read, the first
# recording of each pair; they are left out, and their tests with them, when the Mac's disk would keep less than 20 GB
# free or with REBORN_MAC_SURVEY=0. GAME, the game folder, to ~/reborn-check/game (the game's own files: without the
# shim's, the logs, the debugging files, the CD's music and the intro, with the player's su27.ini; sent again only when
# changed), so the tests that need it run there too (the sim-* flights). The traces go through xz (26 times smaller).
set -euo pipefail
host=${1:?USER@HOST}
traces=${2:-}
game=${3:-}
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"
. tools/mac-common.sh

send_tree reborn-check/src
send_sdl reborn-check/build
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# files_of FOLDER [find's conditions]: its files, a line each: size, time, path.
files_of() {
    local folder=$1; shift
    (cd "$folder" && find . -type f "$@" -printf '%s\t%T@\t%P\n') | sed 's/\.[0-9]*\t/\t/' | LC_ALL=C sort
}
# there NAME: the files of ~/reborn-check/NAME on the Mac, as files_of writes them.
there() {
    ssh_ "cd ~/reborn-check/$1 2>/dev/null && find . -type f -print0 | xargs -0 stat -f '%z%t%m%t%N' || true" |
        sed 's|\t\./|\t|' | LC_ALL=C sort
}
# keep_folder FOLDER NAME LIST: ~/reborn-check/NAME made the same as LIST's files of FOLDER: what is new or changed
# sent (a trace is some twenty times smaller by xz, which tar on the Mac reads by itself), what is no longer here removed.
keep_folder() {
    local folder=$1 name=$2 list=$3 batch try
    there "$name" > "$tmp/have"
    LC_ALL=C comm -13 "$list" "$tmp/have" | cut -f3 | tr '\n' '\0' |
        ssh_ "mkdir -p ~/reborn-check/$name && cd ~/reborn-check/$name && xargs -0 rm -f"
    LC_ALL=C comm -23 "$list" "$tmp/have" > "$tmp/send"
    rm -f "$tmp"/batch.*
    awk -F '\t' -v out="$tmp/batch." '
        { if (sum + $1 > 5e8 && sum > 0) { ++n; sum = 0 } sum += $1; print > sprintf("%s%04d", out, n) }' "$tmp/send"
    awk -F '\t' -v name="$name" '{ sum += $1 } END { printf "%s: %d files to send, %.1f GB\n", name, NR, sum / 1e9 }' "$tmp/send"
    for batch in "$tmp"/batch.*; do
        [ -f "$batch" ] || continue
        # Three tries, half a minute apart: the network to the Mac may fail for a moment.
        for try in 1 2 3; do
            cut -f3 "$batch" | tr '\n' '\0' | tar c -C "$folder" --null -T - | xz -1 -T2 |
                ssh_ "tar x -C ~/reborn-check/$name" && break
            [ $try -lt 3 ] || return 1
            echo "$name: $(basename "$batch") not sent, again in 30 s"
            sleep 30
        done
        echo "$name: $(basename "$batch") sent"
    done
}
traces_arg=""
left_out=""
# The display awake while the tests with a window run: asleep it has no refreshes, and a hidden window's swap waits for
# one for ever (`-u` turns it on, `-d` keeps it on).
awake='caffeinate -u -t 2 < /dev/null; caffeinate -d'
windows=${REBORN_MAC_WINDOWS:-1}
[ "$windows" = 1 ] || echo "left out: the tests with a window (REBORN_MAC_WINDOWS)"
# Behind a locked screen macOS turns the display off again after half a minute whatever is held, and draws no window:
# each such test would wait for its time limit.
if [ "$windows" = 1 ] && [ "$(ssh_ 'ioreg -n Root -d1' | grep -c '"IOConsoleLocked" = Yes')" != 0 ]; then
    echo "left out: the tests with a window, the Mac's screen is locked"
    windows=0
fi
[ "$windows" = 1 ] || { left_out="window"; awake=""; }
if [ -n "$traces" ] && [ -f "$traces/manifest.txt" ]; then
    survey=(-path './m6g/*' -o -path './m6g-live/*')
    files_of "$traces" ! \( \( "${survey[@]}" \) -name '*-b.trace' \) > "$tmp/traces"
    # What the Mac still lacks against its disk's room.
    there traces > "$tmp/there"
    lacks=$(LC_ALL=C comm -23 "$tmp/traces" "$tmp/there" |
        awk -F '\t' '{ sum += $1 } END { printf "%d", sum / 1024 / 1024 }')
    room=$(ssh_ 'df -m ~ | tail -1' | awk '{ print $4 }')
    if [ "${REBORN_MAC_SURVEY:-1}" = 0 ] || [ $((lacks + 20 * 1024)) -gt "$room" ]; then
        echo "left out: M6g's survey and live missions, $lacks MB to send, $room MB free on the Mac"
        # What of them the Mac has already stays there.
        { files_of "$traces" ! \( "${survey[@]}" \); LC_ALL=C comm -12 "$tmp/traces" "$tmp/there"; } |
            LC_ALL=C sort -u > "$tmp/kept"
        mv "$tmp/kept" "$tmp/traces"
        left_out="${left_out:+$left_out|}survey|live"
    fi
    keep_folder "$traces" traces "$tmp/traces"
    traces_arg='-DREBORN_TRACES_DIR=$HOME/reborn-check/traces'
    # The flights' own recordings next to the references (a track's `reference ../<folder>/<file>` line).
    for name in $(sed -n 's|^reference \.\./\([^/]*\)/.*|\1|p' tests/tracks/*.txt | tr -d '\r' | sort -u); do
        [ -d "$traces/../$name" ] || continue
        files_of "$traces/../$name" > "$tmp/own"
        keep_folder "$traces/../$name" "$name" "$tmp/own"
    done
fi
game_arg=""
if [ -n "$game" ] && [ -f "$game/FSIM.LBB" ]; then
    # Sent again only when it changed (its archive's checksum against the Mac's copy's).
    game_tar() {
        tar c -C "$game" --exclude='*.pdb' --exclude='*.log' --exclude='flanker_shim*' --exclude='Flanker.exe' \
            --exclude='dbg_tags.bin' --exclude='flanker.ini' --exclude='*.tmp' --exclude='./models' --exclude='./cd' \
            --exclude='./LOGO' --sort=name --mtime=0 --owner=0 --group=0 --numeric-owner .
    }
    stamp=$(game_tar | md5sum | cut -d' ' -f1)
    if [ "$(ssh_ 'cat ~/reborn-check/game.stamp 2>/dev/null' || true)" != "$stamp" ]; then
        game_tar | xz -1 -T2 | ssh_ "rm -rf ~/reborn-check/game ~/reborn-check/game.stamp && mkdir -p ~/reborn-check/game &&
            tar x -C ~/reborn-check/game && echo $stamp > ~/reborn-check/game.stamp"
    fi
    game_arg='-DREBORN_GAME_DIR=$HOME/reborn-check/game'
fi
# The commands through zsh's own input: their quotes stay as written.
ssh_ 'zsh -l -s' <<COMMANDS
cmake -S ~/reborn-check/src -B ~/reborn-check/build -G Ninja -DCMAKE_BUILD_TYPE=Release \\
    -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DREBORN_BUILD_APP=ON -DREBORN_WARNINGS_AS_ERRORS=ON -DREBORN_TRACES_DIR= -DREBORN_GAME_DIR= $traces_arg $game_arg \\
    > ~/reborn-check/configure.log 2>&1 || { cat ~/reborn-check/configure.log; exit 1; }
cmake --build ~/reborn-check/build < /dev/null || exit 1
$awake ctest --test-dir ~/reborn-check/build --output-on-failure -j8 ${left_out:+-LE '$left_out'} < /dev/null
COMMANDS
