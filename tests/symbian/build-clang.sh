#!/usr/bin/env bash
# Builds the portable unit tests for Symbian with compiler B, symbian-platform 0.3.0 (Clang/LLD 23), in WSL or on
# Linux: this project's own CMake configured with the SDK's toolchain file (only the portable libraries and
# tests/symbian/), then packed and self-signed as the M0 programs (tools/symbian/budget/build-clang.sh).
# Results: build/symbian/reborn_unit_clang.sisx and the ELF with its symbols, build/symbian/reborn_unit_clang.elf.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
sdk="${SYMBIAN_SDK:-$HOME/symbian/sdk}"
venv="${SYMBIAN_VENV:-$HOME/symbian/venv}"
work="${UNIT_WORK:-$HOME/reborn-build/unit-clang}"
identity="reborn-dev"
out="$repo/build/symbian/reborn_unit_clang.sisx"

# Without the Windows folders WSL appends to PATH: CMake's find_program looks through every folder of PATH, and over
# /mnt/c each look takes seconds (the configure took minutes instead of seconds).
PATH="$(printf '%s' "$PATH" | tr ':' '\n' | grep -v '^/mnt/' | paste -sd: -)"
export PATH
# shellcheck disable=SC1091
. "$venv/bin/activate"
# The work folder is emptied, so it must be this script's own (marked), or new.
if [ -e "$work" ] && [ ! -f "$work/.reborn-unit-work" ]; then
    echo "refusing to empty $work: not a work folder of this script" >&2
    exit 1
fi
rm -rf "$work"
mkdir -p "$work" "$repo/build/symbian"
touch "$work/.reborn-unit-work"

"$sdk/bin/cmake" -S "$repo" -B "$work/cmake" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/symbian-arm.cmake" -DSYMBIAN_SDK_PREFIX="$sdk" \
    -DCMAKE_MAKE_PROGRAM="$sdk/bin/ninja" -DSYMBIAN_TARGET_ARCH=armv5t -DCMAKE_BUILD_TYPE=Release \
    -DREBORN_WARNINGS_AS_ERRORS=ON
"$sdk/bin/cmake" --build "$work/cmake" --target reborn_unit_clang reborn_unit_clang_e32

if [ ! -d "$HOME/.symbian/signing/$identity" ]; then
    symbian signing create --identity "$identity" --common-name "Su-27 Flanker Reborn developer"
fi

symbian package --project "$here" --artifact "$work/cmake/tests/symbian/e32/reborn_unit_clang.exe" \
    --output "$work/package"
sis="$(ls "$work"/package/*.sis | head -1)"
rm -f "$out"   # signing never overwrites
symbian signing sign "$sis" --identity "$identity" --destination "$out"
cp "$work/cmake/reborn_unit_clang.elf" "$repo/build/symbian/reborn_unit_clang.elf"
echo "built $out"
