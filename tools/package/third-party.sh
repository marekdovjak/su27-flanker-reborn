#!/usr/bin/env bash
# Writes a package's THIRD-PARTY.txt to the standard output (.claude/docs/build.md "The package"): the licences of the
# code linked into the program, SDL3's and those of the code inside it, each as its source gives it. One that is not
# found fails. (The OpenGL declarations are this program's own; doctest is in the tests only.)
#   tools/package/third-party.sh SDL_SOURCE VERSION
# SDL_SOURCE is the build's _deps/sdl3-src.
set -euo pipefail
sdl=${1:?the folder of the source of SDL3}
version=${2:?the version}
repo="$(cd "$(dirname "$0")/../.." && pwd)"

fail() { echo "third-party: $*" >&2; exit 1; }

sdl_version="$(sed -n 's|.*/SDL3-\([0-9.]*\)\.tar\.gz$|\1|p' "$repo/third_party/CMakeLists.txt" | tr -d '\r')"
[ -n "$sdl_version" ] || fail "no version of SDL3 in third_party/CMakeLists.txt"
section() { # TITLE, the text on the standard input: an empty one fails
    local text
    text="$(tr -d '\r')"
    [ -n "$text" ] || fail "no licence text found for $1"
    printf '\n%s\n%s\n\n%s\n' "$1" "${1//?/-}" "$text"
}
echo "The code of others in Su-27 Flanker Reborn $version"
echo
echo "The program holds the SDL library, version $sdl_version (https://libsdl.org), and"
echo "with it the code named below. Their licences, as their sources give them:"
section "SDL $sdl_version" <"$sdl/LICENSE.txt"
section "HIDAPI (in SDL)" <"$sdl/src/hidapi/LICENSE-orig.txt"
section "yuv2rgb (in SDL)" <"$sdl/src/video/yuv2rgb/LICENSE"
section "fdlibm (in SDL)" < <(sed -n '/^ \* Copyright/,/^ \* ===/{/===/!s/^ \* \{0,1\}//p}' "$sdl/src/libm/e_pow.c")
section "stb_image (in SDL)" < <(sed -n '/^ALTERNATIVE A/,/^---/{/^ALTERNATIVE\|^---/!p}' "$sdl/src/video/stb_image.h")
printf '\nAlso in SDL, in the public domain: miniz, dlmalloc.\n'
