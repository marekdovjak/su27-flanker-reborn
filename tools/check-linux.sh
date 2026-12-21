#!/usr/bin/env bash
# Builds the portable libraries and their tests on Linux (or in WSL) with GCC or Clang, warnings as errors, and runs
# ctest. No window, no SDL3: the app is left out (REBORN_BUILD_APP=OFF).
#   tools/check-linux.sh gcc|clang
# Clang is REBORN_CLANG, else clang++ on PATH, else symbian-platform's own (~/symbian/sdk/bin/clang++), which builds
# for Linux too. The build folder is ~/reborn-build/linux-<compiler> (REBORN_LINUX_WORK), off /mnt/c for speed.
# REBORN_GAME_DIR: the game folder, REBORN_TRACES_DIR: the folder of the reference traces (the tests that need them are
# skipped without them; with both, the sim-* tests fly the reference flights with reborn-headless).
set -euo pipefail
compiler=${1:?gcc or clang}
repo="$(cd "$(dirname "$0")/.." && pwd)"
work="${REBORN_LINUX_WORK:-$HOME/reborn-build/linux-$compiler}"
# Without the Windows folders WSL appends to PATH: CMake's find_program looks through every folder of PATH, and over
# /mnt/c each look takes seconds.
PATH="$(printf '%s' "$PATH" | tr ':' '\n' | grep -v '^/mnt/' | paste -sd: -)"
export PATH

case "$compiler" in
gcc)
    args=(-DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++)
    ;;
clang)
    clangxx="${REBORN_CLANG:-$(command -v clang++ || true)}"
    [ -n "$clangxx" ] || clangxx="$HOME/symbian/sdk/bin/clang++"
    [ -x "$clangxx" ] || { echo "no clang++: set REBORN_CLANG" >&2; exit 2; }
    clangc="$(dirname "$clangxx")/clang"
    target="$(uname -m)-linux-gnu"
    args=(-DCMAKE_C_COMPILER="$clangc" -DCMAKE_CXX_COMPILER="$clangxx"
          -DCMAKE_C_COMPILER_TARGET="$target" -DCMAKE_CXX_COMPILER_TARGET="$target")
    ;;
*)
    echo "gcc or clang, not $compiler" >&2
    exit 2
    ;;
esac

# A build folder another checkout (a worktree, the main one) configured is configured anew for this one.
if [ -f "$work/CMakeCache.txt" ] && ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$repo" "$work/CMakeCache.txt"; then
    rm -rf "$work/CMakeCache.txt" "$work/CMakeFiles"
fi
cmake -S "$repo" -B "$work" -G Ninja -DCMAKE_BUILD_TYPE=Release -DREBORN_BUILD_APP=OFF \
    -DREBORN_WARNINGS_AS_ERRORS=ON -DREBORN_GAME_DIR="${REBORN_GAME_DIR:-}" -DREBORN_TRACES_DIR="${REBORN_TRACES_DIR:-}" "${args[@]}" > "$work.configure.log" 2>&1 \
    || { cat "$work.configure.log"; exit 1; }
cmake --build "$work" -j 4
ctest --test-dir "$work" --output-on-failure -j 4
