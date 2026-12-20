#!/usr/bin/env bash
# Builds the portable libraries, their tests and the desktop tools (reborn-headless, trace-diff) on a Mac over SSH with
# Apple Clang (arm64), warnings as errors, and runs ctest there: the same as tools/check-linux.sh, on Apple's compiler.
# No window, no SDL3 (REBORN_BUILD_APP=OFF).
#   tools/check-mac.sh USER@HOST [TRACES [GAME]]
# The Mac needs Xcode (or its command line tools), CMake and Ninja on the login shell's PATH and this machine's key
# (setup.md "A Mac"). The repository's files (tracked and changed, not ignored) go to ~/reborn-check/src on the Mac,
# the build to ~/reborn-check/build; TRACES, a folder of reference traces (local material), to ~/reborn-check/traces
# (the folders beside it that tests/tracks/*.txt name, the flights' own recordings, beside it there); GAME, the game
# folder, to ~/reborn-check/game (the game's own files: without the shim's, the logs, the debugging files, the CD's
# music and the intro, with the player's su27.ini; sent again only when changed), so the tests that need it run there too (the sim-* flights).
set -euo pipefail
host=${1:?USER@HOST}
traces=${2:-}
game=${3:-}
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"
ssh_() { ssh -o BatchMode=yes -o ConnectTimeout=10 "$host" "$@"; }

git ls-files -z --cached --others --exclude-standard | tar c --null -T - |
    ssh_ 'rm -rf ~/reborn-check/src && mkdir -p ~/reborn-check/src && tar x -C ~/reborn-check/src'
traces_arg=""
if [ -n "$traces" ] && [ -f "$traces/manifest.txt" ]; then
    tar c -C "$traces" . | ssh_ 'rm -rf ~/reborn-check/traces && mkdir -p ~/reborn-check/traces && tar x -C ~/reborn-check/traces'
    traces_arg='-DREBORN_TRACES_DIR=$HOME/reborn-check/traces'
    # The flights' own recordings next to the references (a track's `reference ../<folder>/<file>` line).
    for name in $(sed -n 's|^reference \.\./\([^/]*\)/.*|\1|p' tests/tracks/*.txt | tr -d '\r' | sort -u); do
        [ -d "$traces/../$name" ] || continue
        tar c -C "$traces/../$name" . |
            ssh_ "rm -rf ~/reborn-check/$name && mkdir -p ~/reborn-check/$name && tar x -C ~/reborn-check/$name"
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
        game_tar | ssh_ "rm -rf ~/reborn-check/game ~/reborn-check/game.stamp && mkdir -p ~/reborn-check/game &&
            tar x -C ~/reborn-check/game && echo $stamp > ~/reborn-check/game.stamp"
    fi
    game_arg='-DREBORN_GAME_DIR=$HOME/reborn-check/game'
fi
ssh_ "zsh -lc 'cmake -S ~/reborn-check/src -B ~/reborn-check/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DREBORN_BUILD_APP=OFF -DREBORN_WARNINGS_AS_ERRORS=ON -DREBORN_TRACES_DIR= -DREBORN_GAME_DIR= $traces_arg $game_arg \
    > ~/reborn-check/configure.log 2>&1 || { cat ~/reborn-check/configure.log; exit 1; }
cmake --build ~/reborn-check/build && ctest --test-dir ~/reborn-check/build --output-on-failure -j8'"
