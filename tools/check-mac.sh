#!/usr/bin/env bash
# Builds the portable libraries and their tests on a Mac over SSH with Apple Clang (arm64), warnings as errors, and
# runs ctest there: the same as tools/check-linux.sh, on Apple's compiler. No window, no SDL3 (REBORN_BUILD_APP=OFF).
#   tools/check-mac.sh USER@HOST [TRACES]
# The Mac needs Xcode (or its command line tools), CMake and Ninja on the login shell's PATH and this machine's key
# (setup.md "A Mac"). The repository's files (tracked and changed, not ignored) go to ~/reborn-check/src on the Mac,
# the build to ~/reborn-check/build; TRACES, a folder of reference traces (local material), to ~/reborn-check/traces.
set -euo pipefail
host=${1:?USER@HOST}
traces=${2:-}
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"
ssh_() { ssh -o BatchMode=yes -o ConnectTimeout=10 "$host" "$@"; }

git ls-files -z --cached --others --exclude-standard | tar c --null -T - |
    ssh_ 'rm -rf ~/reborn-check/src && mkdir -p ~/reborn-check/src && tar x -C ~/reborn-check/src'
traces_arg=""
if [ -n "$traces" ] && [ -f "$traces/manifest.txt" ]; then
    tar c -C "$traces" . | ssh_ 'rm -rf ~/reborn-check/traces && mkdir -p ~/reborn-check/traces && tar x -C ~/reborn-check/traces'
    traces_arg='-DREBORN_TRACES_DIR=$HOME/reborn-check/traces'
fi
ssh_ "zsh -lc 'cmake -S ~/reborn-check/src -B ~/reborn-check/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DREBORN_BUILD_APP=OFF -DREBORN_WARNINGS_AS_ERRORS=ON -DREBORN_TRACES_DIR= $traces_arg > ~/reborn-check/configure.log 2>&1 \
    || { cat ~/reborn-check/configure.log; exit 1; }
cmake --build ~/reborn-check/build && ctest --test-dir ~/reborn-check/build --output-on-failure -j8'"
