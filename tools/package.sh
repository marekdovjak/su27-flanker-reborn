#!/usr/bin/env bash
# The package for a player on Windows: built from the Release build and zipped. Run from Git Bash on the Windows
# development machine (.claude/docs/build.md "The package").
#   tools/package.sh [x64]     reborn built (x64 Release), checked, zipped with its texts into
#                              build/package/su27-flanker-reborn-<version>-windows-x64.zip
#   tools/package.sh arm64     the same for Windows on ARM: ...-windows-arm64.zip
#   --dirty                    also from a tree with changes that are not committed (else refused)
# The zip holds one folder of its own name with "Su-27 Flanker Reborn.exe" (the build's reborn.exe), README.txt,
# LICENSE.txt and THIRD-PARTY.txt, nothing of the game. The same exe and texts give the same bytes. Ends with 1 when
# anything does not hold.
set -euo pipefail
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"

fail() { echo "package: $*" >&2; exit 1; }

dirty=0
arch=x64
while [ $# -gt 0 ]; do
    case "$1" in
    --dirty) dirty=1; shift ;;
    x64 | arm64) arch=$1; shift ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
    esac
done
if [ "$dirty" = 0 ] && [ -n "$(git status --porcelain)" ]; then
    git status --short >&2
    fail "the tree has changes that are not committed (--dirty packs it all the same)"
fi

# Runs a command in that processor's tools' environment (its arguments as they are: no path of Git Bash's in them).
tools=msvc.cmd
[ "$arch" = x64 ] || tools=msvc-$arch.cmd
msvc() { MSYS2_ARG_CONV_EXCL='*' cmd.exe /c "tools\\$tools $*"; }

version="$(sed -n 's/^project(Su27FlankerReborn VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
[ -n "$version" ] || fail "no version in CMakeLists.txt's project()"
name="su27-flanker-reborn-$version-windows-$arch"
app="Su-27 Flanker Reborn.exe" # the player's name of it, as the Mac's application
build=build/windows-msvc-$arch
exe=$build/src/app/Release/reborn.exe
sdl=$build/_deps/sdl3-src

[ -f "$build/CMakeCache.txt" ] || msvc cmake --preset windows-msvc-$arch
msvc cmake --build --preset windows-msvc-$arch-release --target reborn -- -j 4
[ -f "$exe" ] || fail "the build made no $exe"

# Windows' own libraries only: SDL3 and the C and C++ run-time libraries are linked in. The three names of api-ms-win are
# Windows' own too: its window for sharing (WindowsShare.cpp).
windows_dlls=" api-ms-win-core-winrt-error-l1-1-0 api-ms-win-core-winrt-error-l1-1-1 api-ms-win-core-winrt-l1-1-0 advapi32 bcrypt cfgmgr32 comctl32 comdlg32 dwmapi gdi32 hid imm32 iphlpapi kernel32 ole32 oleaut32 \
opengl32 rpcrt4 setupapi shell32 shlwapi user32 uxtheme version winmm ws2_32 "
dependents="$(msvc dumpbin /nologo /dependents "${exe//\//\\}" | tr -d '\r' |
    sed -n 's/^ *\([^ ]*\)\.[dD][lL][lL]$/\1/p' | tr '[:upper:]' '[:lower:]')"
[ -n "$dependents" ] || fail "dumpbin names no library of $exe"
for dll in $dependents; do
    case "$windows_dlls" in
    *" $dll "*) ;;
    *) fail "reborn.exe needs $dll.dll, which is not one of Windows' own known here" ;;
    esac
done

# Nothing of this machine in it: no path of a user's folder or of this checkout (SDL's checks: third_party/).
paths="$(python - "$exe" "$(cygpath -m "$repo")" <<'PY'
import re, sys

data = open(sys.argv[1], "rb").read()
narrow = data.replace(b"\\", b"/").lower()
wide = data.replace(b"\0", b"").replace(b"\\", b"/").lower()
for what in (b":/users/", sys.argv[2].encode().lower()):
    for text in (narrow, wide):
        for found in re.finditer(re.escape(what), text):
            print(text[max(0, found.start() - 1):found.start() + 100].split(b"\0")[0].decode("ascii", "replace").encode("ascii", "replace").decode())
PY
)"
[ -z "$paths" ] || fail "reborn.exe names folders of this machine:"$'\n'"$paths"

# The folder, made anew. The texts with Windows' line ends.
package=build/package
folder=$package/$name
rm -rf "$folder" "$package/$name.zip"
mkdir -p "$folder"
to_crlf() { sed 's/\r$//; s/$/\r/'; }
cp "$exe" "$folder/$app"
bash tools/package/readme.sh "windows-$arch" "$version" | to_crlf >"$folder/README.txt"
to_crlf <LICENSE >"$folder/LICENSE.txt"

bash tools/package/third-party.sh "$sdl" "$version" | to_crlf >"$folder/THIRD-PARTY.txt"

# The zip: the four files and nothing else, by name, every time in it the exe's own link time.
python - "$folder" "$package/$name.zip" "$app" "$arch" <<'PY'
import os, struct, sys, time, zipfile

folder, target, app, arch = sys.argv[1:]
expected = sorted(["LICENSE.txt", "README.txt", "THIRD-PARTY.txt", app])
if sorted(os.listdir(folder)) != expected:
    sys.exit(f"package: {folder} holds {sorted(os.listdir(folder))}, not {expected}")
with open(os.path.join(folder, app), "rb") as f:
    head = f.read(4096)
header = struct.unpack_from("<I", head, 0x3C)[0]
if struct.unpack_from("<H", head, header + 4)[0] != {"x64": 0x8664, "arm64": 0xAA64}[arch]:
    sys.exit(f"package: {app} is not for {arch}")
stamp = struct.unpack_from("<I", head, header + 8)[0]
when = time.gmtime(stamp)[:6]
if not 2026 <= when[0] < 2100:
    when = (2026, 1, 1, 0, 0, 0)
with zipfile.ZipFile(target, "w") as z:
    for name in expected:
        info = zipfile.ZipInfo(f"{os.path.basename(folder)}/{name}", when)
        info.compress_type = zipfile.ZIP_DEFLATED
        info.create_system = 0
        with open(os.path.join(folder, name), "rb") as f:
            z.writestr(info, f.read(), compresslevel=9)
with zipfile.ZipFile(target) as z:
    if z.testzip() is not None or z.namelist() != [f"{os.path.basename(folder)}/{n}" for n in expected]:
        sys.exit("package: the zip does not read back")
PY

echo "package: $(cygpath -w "$repo/$package/$name.zip")"
echo "package: $(stat -c %s "$package/$name.zip") bytes, SHA-256 $(sha256sum "$package/$name.zip" | cut -d' ' -f1)"
[ "$dirty" = 0 ] || echo "package: --dirty: changes that are not committed may be in it"
