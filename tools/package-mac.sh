#!/usr/bin/env bash
# The package for a player on the Mac: the application built on a Mac over SSH for Apple silicon and Intel in one,
# signed ad hoc, checked, zipped here. Run from Git Bash on the Windows development machine (.claude/docs/build.md
# "The package").
#   tools/package-mac.sh USER@HOST [--dirty]
#                              build/package/su27-flanker-reborn-<version>-macos.zip; --dirty also from a tree with
#                              changes that are not committed (else refused)
# REBORN_MAC_SSH: more options for ssh (tools/mac-common.sh). On the Mac it works in ~/reborn-check/package.
# The zip holds one folder of its own name with "Su-27 Flanker Reborn.app", README.txt, LICENSE.txt and THIRD-PARTY.txt,
# nothing of the game. Ends with 1 when anything does not hold.
set -euo pipefail
host=${1:?USER@HOST}
shift
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"
. tools/mac-common.sh

fail() { echo "package-mac: $*" >&2; exit 1; }

dirty=0
while [ $# -gt 0 ]; do
    case "$1" in
    --dirty) dirty=1; shift ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
    esac
done
if [ "$dirty" = 0 ] && [ -n "$(git status --porcelain)" ]; then
    git status --short >&2
    fail "the tree has changes that are not committed (--dirty packs it all the same)"
fi

version="$(sed -n 's/^project(Su27FlankerReborn VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
[ -n "$version" ] || fail "no version in CMakeLists.txt's project()"
name="su27-flanker-reborn-$version-macos"
app="Su-27 Flanker Reborn.app"

send_tree reborn-check/package/src
send_sdl reborn-check/package/build
# Built, stripped (which ends the linker's own signature), signed and checked there. The commands through zsh's input.
ssh_ 'zsh -l -s' <<COMMANDS || fail "the Mac's part failed"
set -eu
cd ~/reborn-check/package
fail() { echo "package-mac: \$*" >&2; exit 1; }
cmake -S src -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \\
    "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DREBORN_BUILD_APP=ON -DREBORN_BUILD_TESTS=OFF -DREBORN_BUILD_TOOLS=OFF \\
    > configure.log 2>&1 < /dev/null || { cat configure.log; exit 1; }
cmake --build build --target reborn > build.log 2>&1 < /dev/null || { tail -40 build.log; exit 1; }
rm -rf out && mkdir out
cp -R build/src/app/reborn.app "out/$app"
exe="out/$app/Contents/MacOS/reborn"
strip -S -x "\$exe" 2> strip.log || { cat strip.log; exit 1; }
codesign --force --sign - "out/$app"
codesign --verify --strict --deep "out/$app"
plutil -lint -s "out/$app/Contents/Info.plist"
[ "\$(plutil -extract CFBundleShortVersionString raw "out/$app/Contents/Info.plist")" = "$version" ] || fail "the version in Info.plist"
for arch in arm64 x86_64; do
    lipo "\$exe" -verify_arch \$arch || fail "reborn is not for \$arch"
    # The least system, and only the system's own libraries: SDL3 and what it holds are linked in.
    vtool -arch \$arch -show-build "\$exe" | grep -Eq '(minos|version) 11\\.0' || fail "\$arch is not for macOS 11.0"
    others=\$(otool -arch \$arch -L "\$exe" | tail -n +2 | awk '{ print \$1 }' | grep -vE '^(/usr/lib|/System/Library)/' || true)
    [ -z "\$others" ] || fail "\$arch needs \$others"
done
paths=\$(strings -a "\$exe" | grep -iE '/(Users|home)/' | head -5 || true)
[ -z "\$paths" ] || fail "reborn names folders of the Mac: \$paths"
COMMANDS

package=build/package
folder=$package/$name
rm -rf "$folder" "$package/$name.zip"
mkdir -p "$folder"
ssh_ 'cd ~/reborn-check/package/out && COPYFILE_DISABLE=1 tar c .' | tar x -C "$folder"
bash tools/package/readme.sh mac "$version" >"$folder/README.txt"
tr -d '\r' <LICENSE >"$folder/LICENSE.txt"
sdl=build/windows-msvc-x64/_deps/sdl3-src
[ -d "$sdl" ] || sdl="$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")/$sdl"
bash tools/package/third-party.sh "$sdl" "$version" >"$folder/THIRD-PARTY.txt"

# The zip: the files expected and nothing else, by name, their time the commit's; the program's own file may be run.
python - "$folder" "$package/$name.zip" "$app" "$(git log -1 --format=%ct)" <<'PY'
import os, sys, time, zipfile

folder, target, app, stamp = sys.argv[1:]
program = f"{app}/Contents/MacOS/reborn"
expected = sorted(["LICENSE.txt", "README.txt", "THIRD-PARTY.txt", program, f"{app}/Contents/Info.plist",
                   f"{app}/Contents/Resources/reborn.icns", f"{app}/Contents/_CodeSignature/CodeResources"])
found = sorted(os.path.relpath(os.path.join(at, name), folder).replace(os.sep, "/")
               for at, _, names in os.walk(folder) for name in names)
if found != expected:
    sys.exit(f"package-mac: {folder} holds {found}, not {expected}")
with zipfile.ZipFile(target, "w") as z:
    for name in expected:
        info = zipfile.ZipInfo(f"{os.path.basename(folder)}/{name}", time.gmtime(int(stamp))[:6])
        info.compress_type = zipfile.ZIP_DEFLATED
        info.create_system = 3  # Unix: the mode below
        info.external_attr = (0o100755 if name == program else 0o100644) << 16
        with open(os.path.join(folder, name), "rb") as f:
            z.writestr(info, f.read(), compresslevel=9)
with zipfile.ZipFile(target) as z:
    if z.testzip() is not None or z.namelist() != [f"{os.path.basename(folder)}/{n}" for n in expected]:
        sys.exit("package-mac: the zip does not read back")
PY

echo "package-mac: $(cygpath -w "$repo/$package/$name.zip")"
echo "package-mac: $(stat -c %s "$package/$name.zip") bytes, SHA-256 $(sha256sum "$package/$name.zip" | cut -d' ' -f1)"
[ "$dirty" = 0 ] || echo "package-mac: --dirty: changes that are not committed may be in it"
