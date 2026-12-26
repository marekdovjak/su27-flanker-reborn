#!/usr/bin/env bash
# Builds the fingers' and keys' test (touch_symbian.cpp) with compiler B, symbian-platform 0.3.0 (Clang/LLD 23), in WSL
# or on Linux, then packs and self-signs it, as tools/symbian/probe/build-clang.sh does for the probe. Result:
# build/symbian/reborn_touch_clang.sisx.
set -euo pipefail

touch="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$touch/../../.." && pwd)"
sdk="${SYMBIAN_SDK:-$HOME/symbian/sdk}"
venv="${SYMBIAN_VENV:-$HOME/symbian/venv}"
work="${TOUCH_WORK:-$HOME/reborn-build/touch-clang}"
identity="reborn-dev"
out="$repo/build/symbian/reborn_touch_clang.sisx"

# shellcheck disable=SC1091
. "$venv/bin/activate"
# The packager finds the SDK by its manifest (a machine without `symbian sdk install` has no active SDK).
export SYMBIAN_SDK_MANIFEST="${SYMBIAN_SDK_MANIFEST:-$sdk/sdk.json}"
# The work folder is emptied, so it must be this script's own (marked), or new.
if [ -e "$work" ] && [ ! -f "$work/.reborn-touch-work" ]; then
    echo "refusing to empty $work: not a work folder of this script" >&2
    exit 1
fi
rm -rf "$work"
mkdir -p "$work" "$repo/build/symbian"
touch "$work/.reborn-touch-work"

"$sdk/bin/cmake" -S "$touch" -B "$work/cmake" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/symbian-arm.cmake" -DSYMBIAN_SDK_PREFIX="$sdk" \
    -DCMAKE_MAKE_PROGRAM="$sdk/bin/ninja" -DSYMBIAN_TARGET_ARCH=armv5t -DCMAKE_BUILD_TYPE=Release
"$sdk/bin/cmake" --build "$work/cmake" --target reborn_touch_clang reborn_touch_clang_e32

if [ ! -d "$HOME/.symbian/signing/$identity" ]; then
    symbian signing create --identity "$identity" --common-name "Su-27 Flanker Reborn developer"
fi

symbian package --project "$touch" --artifact "$work/cmake/e32/reborn_touch_clang.exe" --output "$work/package"
sis="$(ls "$work"/package/*.sis | head -1)"
rm -f "$out"   # signing never overwrites
symbian signing sign "$sis" --identity "$identity" --destination "$out"
echo "built $out"
