#!/usr/bin/env bash
# Builds the portable unit tests, the headless simulation (tools/symbian/headless/) and the demo-track player
# (tools/symbian/player/) for Symbian with compiler B,
# symbian-platform 0.3.0 (Clang/LLD 23), in WSL or on Linux: this project's own CMake configured with the SDK's
# toolchain file (only the portable libraries and those three programs), then packed and self-signed as the M0
# programs (tools/symbian/budget/build-clang.sh). Results: build/symbian/reborn_unit_clang.sisx,
# reborn_headless_clang.sisx and reborn_player_clang.sisx, each with its ELF and symbols beside it (.elf).
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
sdk="${SYMBIAN_SDK:-$HOME/symbian/sdk}"
venv="${SYMBIAN_VENV:-$HOME/symbian/venv}"
work="${UNIT_WORK:-$HOME/reborn-build/unit-clang}"
identity="reborn-dev"

# Without the Windows folders WSL appends to PATH: CMake's find_program looks through every folder of PATH, and over
# /mnt/c each look takes seconds (the configure took minutes instead of seconds).
PATH="$(printf '%s' "$PATH" | tr ':' '\n' | grep -v '^/mnt/' | paste -sd: -)"
export PATH
# shellcheck disable=SC1091
. "$venv/bin/activate"
# The packager finds the SDK by its manifest (a machine without `symbian sdk install` has no active SDK).
export SYMBIAN_SDK_MANIFEST="${SYMBIAN_SDK_MANIFEST:-$sdk/sdk.json}"
# The work folder is emptied, so it must be this script's own (marked), or new.
if [ -e "$work" ] && [ ! -f "$work/.reborn-unit-work" ]; then
    echo "refusing to empty $work: not a work folder of this script" >&2
    exit 1
fi
rm -rf "$work"
mkdir -p "$work" "$repo/build/symbian"
touch "$work/.reborn-unit-work"

# ARM instructions of ARMv6, the phones' own processors (ARM11), not Thumb: a third less of the processor's time
# (build.md "Building for Symbian").
"$sdk/bin/cmake" -S "$repo" -B "$work/cmake" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/symbian-arm.cmake" -DSYMBIAN_SDK_PREFIX="$sdk" \
    -DCMAKE_MAKE_PROGRAM="$sdk/bin/ninja" -DSYMBIAN_TARGET_ARCH=armv6 -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG -marm" -DREBORN_WARNINGS_AS_ERRORS=ON
"$sdk/bin/cmake" --build "$work/cmake" -j 4 --target reborn_unit_clang reborn_unit_clang_e32 reborn_headless_clang \
    reborn_headless_clang_e32 reborn_player_clang reborn_player_clang_e32

if [ ! -d "$HOME/.symbian/signing/$identity" ]; then
    symbian signing create --identity "$identity" --common-name "Su-27 Flanker Reborn developer"
fi

# Each program packed from its own folder (its symbian.toml) and signed.
pack() { # NAME PROJECT_FOLDER E32_FOLDER
    local out="$repo/build/symbian/$1.sisx"
    rm -rf "$work/package-$1"
    symbian package --project "$2" --artifact "$work/cmake/$3/e32/$1.exe" --output "$work/package-$1"
    local sis
    sis="$(ls "$work"/package-$1/*.sis | head -1)"
    rm -f "$out"   # signing never overwrites
    symbian signing sign "$sis" --identity "$identity" --destination "$out"
    cp "$work/cmake/$1.elf" "$repo/build/symbian/$1.elf"
    echo "built $out"
}
pack reborn_unit_clang "$here" tests/symbian
pack reborn_headless_clang "$repo/tools/symbian/headless" tools/symbian/headless
pack reborn_player_clang "$repo/tools/symbian/player" tools/symbian/player
