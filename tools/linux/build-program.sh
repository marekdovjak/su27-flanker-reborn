#!/usr/bin/env bash
# The program for a player on Linux, built in the container, stripped and checked (.claude/docs/build.md "The package").
# In WSL or on a Linux machine with Docker, from the repository; tools/package-linux.sh calls it.
#   tools/linux/build-program.sh OUT_FILE VERSION
# The build folder is ~/reborn-build/linux-package. REBORN_JOBS: how many compilers at once (4).
set -euo pipefail
out=$(realpath -m "${1:?the file to write}")
version=${2:?the version}
cd "$(dirname "$0")/../.."
. tools/linux/common.sh
work="$HOME/reborn-build/linux-package"
exe="$work/su27-flanker-reborn"
fail() { echo "build-program: $*" >&2; exit 1; }

mkdir -p "$work/build"
give_archives "$work/build"
if [ -f "$work/build/CMakeCache.txt" ] && ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$PWD" "$work/build/CMakeCache.txt"; then
    rm -rf "$work/build/CMakeCache.txt" "$work/build/CMakeFiles"
fi
in_container "$work" -- cmake -S "$PWD" -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DREBORN_BUILD_TESTS=OFF \
    -DREBORN_BUILD_TOOLS=OFF > "$work/configure.log" 2>&1 || { cat "$work/configure.log"; exit 1; }
check_sdl_parts "$work/configure.log"
in_container "$work" -- cmake --build build -j "${REBORN_JOBS:-4}" --target reborn > "$work/build.log" 2>&1 ||
    { tail -40 "$work/build.log"; exit 1; }
in_container "$work" -- strip -o "$exe" build/src/app/reborn

# Of the system only its C library, 2.35 or later (Ubuntu 22.04): what else SDL3 wants it opens itself and does without.
needed="$(in_container "$work" -- objdump -p "$exe" | awk '$1 == "NEEDED" { print $2 }' |
    grep -vxE 'lib(c|m)\.so\.6|ld-linux-x86-64\.so\.2' || true)"
[ -z "$needed" ] || fail "the program needs $needed"
newest="$(in_container "$work" -- objdump -T "$exe" | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1)"
[ "$(printf '%s\n' "$newest" GLIBC_2.35 | sort -V | tail -1)" = GLIBC_2.35 ] || fail "the program needs $newest, newer than 2.35"
paths="$(strings -a "$exe" | grep -iE "/(users|home|mnt)/" | head -5 || true)"
[ -z "$paths" ] || fail "the program names folders of this machine: $paths"
[ "$(in_container "$work" -- "$exe" --version)" = "Su-27 Flanker Reborn $version" ] || fail "--version does not say $version"
cp "$exe" "$out"
echo "build-program: needs ${newest/_/ }"
