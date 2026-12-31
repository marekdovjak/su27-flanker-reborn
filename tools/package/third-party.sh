#!/usr/bin/env bash
# Writes a package's THIRD-PARTY.txt to the standard output (.claude/docs/build.md "The package"): the licences of the
# code linked into the program, SDL3's and those of the code inside it, each as its source gives it. One that is not
# found fails. (The OpenGL declarations are this program's own; doctest is in the tests only.)
#   tools/package/third-party.sh SDL_SOURCE VERSION [linux]
# SDL_SOURCE is the build's _deps/sdl3-src. linux: also what only the program for Linux holds.
set -euo pipefail
sdl=${1:?the folder of the source of SDL3}
version=${2:?the version}
system=${3:-}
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
if [ "$system" = linux ]; then
    head_comment() { tr -d '\r' <"$1" | sed -n '1,/^ \*\/$/{/^\/\*/d;/^ \*\/$/d;s/^ \* \{0,1\}//p}'; }
    # Wayland's protocols: many files, most with the same words under other names. The names, then those words once.
    section "Wayland's protocols (in SDL)" < <(python - "$sdl"/wayland-protocols/*.xml <<'PY'
import html, re, sys

texts = {}
for path in sys.argv[1:]:
    found = re.search(r"<copyright>(.*?)</copyright>", open(path, encoding="utf-8").read(), re.S)
    if found:
        lines = [" ".join(line.split()) for line in html.unescape(found.group(1)).strip().splitlines()]
        names = [line for line in lines if re.match(r"(?i)copyright\b", line)]
        words = "\n".join(line for line in lines if line not in names).strip()
        known = texts.setdefault(" ".join(words.split()), ([], words))
        known[0].extend(name for name in names if name not in known[0])
sys.stdout.reconfigure(encoding="utf-8", newline="\n")
print("\n\n".join("\n".join(names) + "\n\n" + words for names, words in texts.values()))
PY
    )
    section "The screen's description (in SDL)" < <(head_comment "$sdl/src/video/x11/edid-parse.c")
    section "XSETTINGS (in SDL)" < <(head_comment "$sdl/src/video/x11/xsettings-client.c")
    section "The keys' letters (in SDL)" < <(sed -n '/^Copyright/,/^\*\//{/^\*\//!p}' "$sdl/src/events/imKStoUCS.c")
    section "The C++ library of GCC" <<'TEXT'
The program holds libstdc++ and libgcc of the GNU Compiler Collection
(https://gcc.gnu.org), Copyright (C) Free Software Foundation, Inc., under the
GNU General Public License version 3 with the GCC Runtime Library Exception
3.1, which allows a program built with GCC to hold them under any terms.
TEXT
fi
printf '\nAlso in SDL, in the public domain: miniz, dlmalloc.\n'
