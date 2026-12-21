#!/usr/bin/env bash
# Builds the M0 probe with compiler B, symbian-platform 0.3.0 (Clang/LLD 23, libc++), in WSL or on Linux, then packs
# and self-signs it. Needs the Python CLI in ~/symbian/venv and the native SDK in ~/symbian/sdk
# (.claude/docs/architecture.md "Building for Symbian"). Result: build/symbian/reborn_probe_clang.sisx and the header
# table build/probe/clang-headers.txt of this repository.
set -euo pipefail

probe="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$probe/../../.." && pwd)"
sdk="${SYMBIAN_SDK:-$HOME/symbian/sdk}"
venv="${SYMBIAN_VENV:-$HOME/symbian/venv}"
work="${PROBE_WORK:-$HOME/reborn-build/probe-clang}"
identity="reborn-dev"

# shellcheck disable=SC1091
. "$venv/bin/activate"
# The packager finds the SDK by its manifest (a machine without `symbian sdk install` has no active SDK).
export SYMBIAN_SDK_MANIFEST="${SYMBIAN_SDK_MANIFEST:-$sdk/sdk.json}"
# The work folder is emptied, so it must be this script's own (marked), or new.
if [ -e "$work" ] && [ ! -f "$work/.reborn-probe-work" ]; then
    echo "refusing to empty $work: not a work folder of this script" >&2
    exit 1
fi
rm -rf "$work"
mkdir -p "$work" "$repo/build/symbian" "$repo/build/probe"
touch "$work/.reborn-probe-work"

"$sdk/bin/cmake" -S "$probe" -B "$work/cmake" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/symbian-arm.cmake" -DSYMBIAN_SDK_PREFIX="$sdk" \
    -DCMAKE_MAKE_PROGRAM="$sdk/bin/ninja" -DSYMBIAN_TARGET_ARCH=armv5t -DCMAKE_BUILD_TYPE=Release
"$sdk/bin/cmake" --build "$work/cmake" --target reborn_probe_clang reborn_probe_clang_e32

# A self-signed identity of this machine, made once; it stays in ~/.symbian/signing, never in the repository.
if [ ! -d "$HOME/.symbian/signing/$identity" ]; then
    symbian signing create --identity "$identity" --common-name "Su-27 Flanker Reborn developer"
fi

symbian package --project "$probe" --artifact "$work/cmake/e32/reborn_probe_clang.exe" --output "$work/package"
sis="$(ls "$work"/package/*.sis | head -1)"
rm -f "$repo/build/symbian/reborn_probe_clang.sisx"   # signing never overwrites
symbian signing sign "$sis" --identity "$identity" --destination "$repo/build/symbian/reborn_probe_clang.sisx"
echo "built $repo/build/symbian/reborn_probe_clang.sisx"

# Which standard headers compile and link with this compiler, each in a program of its own.
table="$repo/build/probe/clang-headers.txt"
echo "# compiler B, symbian-platform 0.3.0 (Clang 23): header, compile, link" > "$table"
tr -d '\r' < "$probe/headers/headers.txt" | grep -E '^[a-z_]+$' | while read -r header; do
    log="$work/h_$header.log"
    compile=no
    link=no
    if "$sdk/bin/cmake" --build "$work/cmake" --target "probe_h_$header" > "$log" 2>&1; then
        compile=yes
        link=yes
    elif [ -n "$(find "$work/cmake" -path "*probe_h_$header.dir*" -name 'header_probe.cpp.obj' -print -quit)" ]; then
        compile=yes
    fi
    echo "$header $compile $link" >> "$table"
done
echo "header table $table"
