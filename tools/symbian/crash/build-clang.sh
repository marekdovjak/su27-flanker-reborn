#!/usr/bin/env bash
# Builds the M0 debugging test with compiler B, symbian-platform 0.3.0 (Clang/LLD 23), in WSL or on Linux, then packs and
# self-signs it, as tools/symbian/probe/build-clang.sh does for the probe. Result: build/symbian/reborn_crash_clang.sisx.
set -euo pipefail

crash="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$crash/../../.." && pwd)"
sdk="${SYMBIAN_SDK:-$HOME/symbian/sdk}"
venv="${SYMBIAN_VENV:-$HOME/symbian/venv}"
work="${CRASH_WORK:-$HOME/reborn-build/crash-clang}"
identity="reborn-dev"
out="$repo/build/symbian/reborn_crash_clang.sisx"

# shellcheck disable=SC1091
. "$venv/bin/activate"
# The packager finds the SDK by its manifest (a machine without `symbian sdk install` has no active SDK).
export SYMBIAN_SDK_MANIFEST="${SYMBIAN_SDK_MANIFEST:-$sdk/sdk.json}"
# The work folder is emptied, so it must be this script's own (marked), or new.
if [ -e "$work" ] && [ ! -f "$work/.reborn-crash-work" ]; then
    echo "refusing to empty $work: not a work folder of this script" >&2
    exit 1
fi
rm -rf "$work"
mkdir -p "$work" "$repo/build/symbian"
touch "$work/.reborn-crash-work"

"$sdk/bin/cmake" -S "$crash" -B "$work/cmake" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/symbian-arm.cmake" -DSYMBIAN_SDK_PREFIX="$sdk" \
    -DCMAKE_MAKE_PROGRAM="$sdk/bin/ninja" -DSYMBIAN_TARGET_ARCH=armv5t -DCMAKE_BUILD_TYPE=Release
"$sdk/bin/cmake" --build "$work/cmake" --target reborn_crash_clang reborn_crash_clang_e32

if [ ! -d "$HOME/.symbian/signing/$identity" ]; then
    symbian signing create --identity "$identity" --common-name "Su-27 Flanker Reborn developer"
fi

# The ELF, with its symbols, for the debugger's names (coda.py debug --symbols).
cp "$work/cmake/reborn_crash_clang.elf" "$repo/build/symbian/reborn_crash_clang.elf"

symbian package --project "$crash" --artifact "$work/cmake/e32/reborn_crash_clang.exe" --output "$work/package"
sis="$(ls "$work"/package/*.sis | head -1)"
# Belle's CODA on the 808 debugs only images marked debuggable. symbian-platform has no setting for it, and its
# packager and signer refuse a marked image: so a second, unsigned package is made with the image's copy marked. It
# installs only where the install server takes unsigned packages (the 808 with ROMPatcher's InstallServer patch); the
# E7's CODA debugs the plain package.
debug_sis="$repo/build/symbian/reborn_crash_clang_debug.sis"
cp "$sis" "$debug_sis"
python3 "$crash/../e32_debuggable.py" --sis "$debug_sis" "$work/cmake/e32/reborn_crash_clang.exe"
rm -f "$out"   # signing never overwrites
symbian signing sign "$sis" --identity "$identity" --destination "$out"
echo "built $out"
