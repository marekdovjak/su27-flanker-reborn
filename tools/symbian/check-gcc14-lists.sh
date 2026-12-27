#!/usr/bin/env bash
# Checks that compiler A's build (tests/symbian/build-gcc14.cmd) compiles the same portable sources as CMake: its
# list of the libraries' sources against the .cpp files of src/{data,sim,scene,render/classic,render/modern,audio}'s
# CMakeLists.txt (without the app's own, inside if(REBORN_BUILD_APP)) and the menu's list, its list of the tests
# against compiler B's program (tests/symbian/CMakeLists.txt). Prints what one side has and the other lacks; ends
# with 1 then.
# Run by tools/check.sh before Symbian A's build (build.md "The local check").
set -euo pipefail
repo="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$repo"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# CMake's portable sources: every NAME.cpp outside an if(REBORN_BUILD_APP) block, as src/DIR/NAME.
for dir in data sim scene render/classic render/modern audio; do
    awk '/^[[:space:]]*if\(REBORN_BUILD_APP\)/ { app = 1 } !app { print } /^[[:space:]]*endif\(\)/ { app = 0 }' \
        "src/$dir/CMakeLists.txt" | tr -d '\r' | grep -o '[A-Za-z0-9_]*\.cpp' | sed "s|^|src/$dir/|; s|\.cpp$||"
done > "$tmp/cmake-lib"
# Of the menu only its list: the pages (and `ui` below them) are for a program with a window.
tr -d '\r' < src/menu/CMakeLists.txt | grep -o 'MissionList\.cpp' | sed 's|^|src/menu/|; s|\.cpp$||' >> "$tmp/cmake-lib"
sort -o "$tmp/cmake-lib" "$tmp/cmake-lib"
tr -d '\r' < tests/symbian/CMakeLists.txt | grep -o '{PROJECT_SOURCE_DIR}/tests/unit/[A-Za-z0-9_/]*\.cpp' |
    sed 's|^{PROJECT_SOURCE_DIR}/||; s|\.cpp$||' | sort > "$tmp/cmake-tests"

# build-gcc14.cmd's lists: the for-loops' sets, the one of src\ and the one of tests\unit\.
cmd_list() { # PREFIX: the words of the for-loop over PREFIX's sources, as paths with slashes
    tr -d '\r' < tests/symbian/build-gcc14.cmd | grep "^for %%f in ($1" | sed 's/^for %%f in (//; s/) do (.*$//' |
        tr ' ' '\n' | tr '\\' '/' | grep -v '^$' | sort
}
cmd_list 'src\\' > "$tmp/cmd-lib"
cmd_list 'tests\\unit\\' > "$tmp/cmd-tests"

status=0
compare() { # WHAT CMAKE-FILE CMD-FILE
    local missing extra
    missing=$(comm -23 "$2" "$3")
    extra=$(comm -13 "$2" "$3")
    if [ -n "$missing" ]; then
        echo "build-gcc14.cmd lacks these $1 of CMake's:"; echo "$missing" | sed 's/^/  /'; status=1
    fi
    if [ -n "$extra" ]; then
        echo "build-gcc14.cmd has these $1 that CMake has not:"; echo "$extra" | sed 's/^/  /'; status=1
    fi
}
[ -s "$tmp/cmd-lib" ] && [ -s "$tmp/cmd-tests" ] || { echo "build-gcc14.cmd's lists not found"; exit 1; }
compare sources "$tmp/cmake-lib" "$tmp/cmd-lib"
compare tests "$tmp/cmake-tests" "$tmp/cmd-tests"
[ $status = 0 ] && echo "build-gcc14.cmd's lists match CMake's ($(wc -l < "$tmp/cmd-lib") sources, $(wc -l < "$tmp/cmd-tests") tests)"
exit $status
