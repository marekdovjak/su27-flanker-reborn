#!/usr/bin/env bash
# The package for a player on Linux: the program built in a container in WSL, checked, packed here. Run from Git Bash on
# the Windows development machine (.claude/docs/build.md "The package").
#   tools/package-linux.sh [--dirty]
#                     build/package/su27-flanker-reborn-<version>-linux-x64.tar.gz; --dirty also from a tree with changes
#                     that are not committed (else refused)
# The archive holds one folder of its own name with su27-flanker-reborn, icon.png, add-to-menu.sh, README.txt,
# LICENSE.txt and THIRD-PARTY.txt, nothing of the game. Ends with 1 when anything does not hold.
set -euo pipefail
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"

fail() { echo "package-linux: $*" >&2; exit 1; }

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
name="su27-flanker-reborn-$version-linux-x64"
package=build/package
folder=$package/$name
rm -rf "$folder" "$package/$name.tar.gz"
mkdir -p "$folder"

wsl_repo="$(wsl.exe -e wslpath "$(cygpath -m "$repo")" | tr -d '\r')"
wsl.exe -e bash -lc "cd '$wsl_repo' && REBORN_JOBS=${REBORN_JOBS:-4} bash tools/linux/build-program.sh '$folder/su27-flanker-reborn' $version" ||
    fail "the program was not built"
cp src/app/linux/icon.png "$folder/icon.png"
tr -d '\r' <tools/package/linux/add-to-menu.sh >"$folder/add-to-menu.sh"
bash tools/package/readme.sh linux "$version" >"$folder/README.txt"
tr -d '\r' <LICENSE >"$folder/LICENSE.txt"
sdl=build/windows-msvc-x64/_deps/sdl3-src
[ -d "$sdl" ] || sdl="$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")/$sdl"
bash tools/package/third-party.sh "$sdl" "$version" linux >"$folder/THIRD-PARTY.txt"

# The archive: the files expected and nothing else, by name, their time the commit's, of no user of this machine.
python - "$folder" "$package/$name.tar.gz" "$(git log -1 --format=%ct)" <<'PY'
import gzip, os, sys, tarfile

folder, target, stamp = sys.argv[1:]
run = {"su27-flanker-reborn", "add-to-menu.sh"}
expected = sorted(run | {"icon.png", "README.txt", "LICENSE.txt", "THIRD-PARTY.txt"})
if sorted(os.listdir(folder)) != expected:
    sys.exit(f"package-linux: {folder} holds {sorted(os.listdir(folder))}, not {expected}")
with open(os.path.join(folder, "su27-flanker-reborn"), "rb") as f:
    head = f.read(20)
if head[:5] != b"\x7fELF\x02" or head[18:20] != b"\x3e\x00":
    sys.exit("package-linux: the program is not for a 64-bit PC")
root = os.path.basename(folder)
with open(target, "wb") as raw, gzip.GzipFile("", "wb", 9, raw, int(stamp)) as packed, \
        tarfile.open(fileobj=packed, mode="w", format=tarfile.USTAR_FORMAT) as tar:
    for name in ["", *expected]:
        info = tarfile.TarInfo(f"{root}/{name}" if name else root)
        info.mtime, info.mode = int(stamp), 0o755 if not name or name in run else 0o644
        if not name:
            info.type = tarfile.DIRTYPE
            tar.addfile(info)
            continue
        path = os.path.join(folder, name)
        info.size = os.path.getsize(path)
        with open(path, "rb") as f:
            tar.addfile(info, f)
with tarfile.open(target) as tar:
    if tar.getnames() != [root] + [f"{root}/{n}" for n in expected]:
        sys.exit("package-linux: the archive does not read back")
PY

echo "package-linux: $(cygpath -w "$repo/$package/$name.tar.gz")"
echo "package-linux: $(stat -c %s "$package/$name.tar.gz") bytes, SHA-256 $(sha256sum "$package/$name.tar.gz" | cut -d' ' -f1)"
[ "$dirty" = 0 ] || echo "package-linux: --dirty: changes that are not committed may be in it"
