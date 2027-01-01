#!/usr/bin/env bash
# The local check before a commit that changes code: every build and test this machine can run, in one go. Run from
# Git Bash on the Windows development machine (setup.md); WSL does the Linux and Symbian parts.
#   tools/check.sh                    Windows MSVC x64 (Debug and Release) and x86, Linux GCC and Clang, the whole
#                                     program on Linux, Symbian B in EKA2L1, Android in its emulator when its tools
#                                     are here (left out with a line when not)
#   tools/check.sh --vm               also Symbian A in EKA2L1, built in the VM (its runner must be open); with the
#                                     Symbian tools in C:\\Symbian (build.md) A is built natively and runs without --vm
#   tools/check.sh --phone HOST:PORT NAME [--phone ...]
#                                     also both Symbian builds on a phone through CODA (after large steps only)
#   tools/check.sh --mac USER@HOST     also the portable part on a Mac with Apple Clang (tools/check-mac.sh)
#   tools/check.sh --only windows|vs|linux|symbian|android|vm|phones|mac
#   tools/check.sh --only PART         one part by its name in the table (linux-gcc, linux-clang, linux-app,
#                                     windows-msvc, windows-msvc-x86, symbian-a-emulator, symbian-b-emulator,
#                                     android-tests, android-app): parts that share no build folder can run at the same
#                                     time, each in a call of its own (an emulator's one at a time)
# The Windows part also checks the Visual Studio solution: vs/ regenerated (tools/vs/generate.py) must equal the
# committed one, and the solution builds (x64 Debug) with the newest Visual Studio's MSBuild.
# With the game folder (REBORN_GAME_DIR, else the Windows x64 build folder's) and the reference traces, every part
# also flies the reference flights (sim-* on the desktop, tools/symbian/headless/run-flights.sh on Symbian, there also
# the budget's TB_VS_MB tracks timed) and, with the reference frames, the registered flights of pictures (frame-*),
# each build's frames compared byte for byte with Windows x64 Release's (tools/compare-pictures.sh; verification.md
# "Determinism across builds").
# The flights in the window (app-window-*, the independence tests: M5's gate) run in the Windows part's ctest and, drawn
# by the processor, in linux-app (tools/linux/check-app.sh, in a container); linux-gcc and linux-clang build no app.
# Each part's output goes to build/check/<part>.log; the end is a table of the parts. Ends with 1 if any failed.
set -uo pipefail
# At most 4 jobs in a build or a test run: the notebook stays usable (the developer works on it meanwhile).
export CMAKE_BUILD_PARALLEL_LEVEL=4 CTEST_PARALLEL_LEVEL=4
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"
logs="$repo/build/check"
mkdir -p "$logs"

with_vm=0
only=""
phones=()
mac=""
while [ $# -gt 0 ]; do
    case "$1" in
    --vm) with_vm=1; shift ;;
    --phone) phones+=("$2 $3"); shift 3 ;;
    --mac) mac=$2; shift 2 ;;
    --only) only=$2; shift 2 ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
    esac
done

wsl_repo="$(wsl.exe -e wslpath "$(cygpath -m "$repo")" | tr -d '\r')"
# The main checkout (a worktree is a folder below it): the VM's R:, and where the machine's local material is.
main_root="$(cd "$(git rev-parse --path-format=absolute --git-common-dir)/.." && pwd)"
vm_repo="R:$(printf '%s' "${repo#"$main_root"}" | tr '/' '\\')"
# The reference traces (local material, verification.md "The reference flights"): where this machine keeps them (this
# checkout's .claude/local, else the main checkout's), a new Windows build folder is configured with them and the
# Linux builds get them; elsewhere their tests are skipped.
traces="$repo/.claude/local/traces/reference"
[ -f "$traces/manifest.txt" ] || traces="$main_root/.claude/local/traces/reference"
traces_win="" traces_wsl=""
if [ -f "$traces/manifest.txt" ]; then
    traces_win="-DREBORN_TRACES_DIR=$(cygpath -m "$traces")"
    traces_wsl="$(wsl.exe -e wslpath "$(cygpath -m "$traces")" | tr -d '\r')"
else
    traces=""
fi
# The game folder: REBORN_GAME_DIR, else the one the Windows x64 build folder was configured with. A new Windows build
# folder, the Linux builds, the Mac and the Symbian flights get it; without it their tests that need it are skipped
# (the Symbian flights too).
game="${REBORN_GAME_DIR:-}"
if [ -z "$game" ] && [ -f build/windows-msvc-x64/CMakeCache.txt ]; then
    game="$(sed -n 's/^REBORN_GAME_DIR:PATH=//p' build/windows-msvc-x64/CMakeCache.txt | tr -d '\r')"
fi
game_win="" game_wsl=""
if [ -n "$game" ] && [ -f "$game/FSIM.LBB" ]; then
    game_win="-DREBORN_GAME_DIR=$(cygpath -m "$game")"
    game_wsl="$(wsl.exe -e wslpath "$(cygpath -m "$game")" | tr -d '\r')"
else
    game=""
fi
# The flights on Symbian need both (tools/symbian/headless/run-flights.sh) and trace-diff of linux-gcc's build.
flights_env="REBORN_GAME_DIR='$game_wsl' REBORN_TRACES_DIR='$traces_wsl'"
with_flights() { [ -n "$game" ] && [ -n "$traces" ]; }
in_wsl() { wsl.exe -e bash -lc "cd '$wsl_repo' && $1"; }
msvc() { cmd.exe //c "tools\\msvc.cmd $*"; }

# A Symbian report passes with every case passed and its end written.
report_ok() { grep -qx 'unit.failures=0' "$1" && grep -qx 'unit.end=ok' "$1"; }

msvc_x86() { cmd.exe //c "tools\\msvc-x86.cmd $*"; }
# A build through MSVC, once more when the linker found a library it had just written corrupt (LNK1235, seen now and
# then on this machine's NTFS while other builds run): that library is deleted and the build run again.
msvc_build() { # RUNNER ARGS...
    local runner=$1 out; shift
    out=$(mktemp)
    "$runner" "$@" 2>&1 | tee "$out"
    local rc=${PIPESTATUS[0]}
    if [ "$rc" != 0 ] && grep -q 'LNK1235' "$out"; then
        sed -n 's/^\(.*\.lib\) : fatal error LNK1235.*/\1/p' "$out" | tr -d '\r' | tr '\\' '/' | while read -r lib; do
            echo "check: $lib corrupt (LNK1235): deleted, built again"
            rm -f "build/windows-msvc-x64/$lib" "build/windows-msvc-x86/$lib"
        done
        "$runner" "$@"; rc=$?
    fi
    rm -f "$out"
    return "$rc"
}

# The pictures of Windows x64 Release (frame-*), the base every other build's are compared with.
pictures_base=build/windows-msvc-x64/tests/frames/Release
with_pictures() { [ -n "$game" ] && [ -n "$traces" ] && [ -f "$traces/frames/manifest.txt" ]; }
compare_pictures() { # OTHER FOLDER (in this shell's paths): its frames against the base's
    if with_pictures; then
        bash tools/compare-pictures.sh "$pictures_base" "$1"
    else
        echo "the pictures not compared: no game folder or no reference frames"
    fi
}
part_windows() {
    [ -f build/windows-msvc-x64/CMakeCache.txt ] ||
        msvc cmake --preset windows-msvc-x64 $traces_win $game_win || return 1
    # Release first: its pictures are the base.
    for config in release debug; do
        msvc_build msvc cmake --build --preset windows-msvc-x64-$config || return 1
        msvc ctest --preset windows-msvc-x64-$config -j 4 || return 1
    done
    compare_pictures build/windows-msvc-x64/tests/frames/Debug
}
# x86: the portable libraries in 32 bits, and core's math against the original's routines when the build folder was
# configured with REBORN_GAME_DIR (build.md "The local check"). Release only: the comparison runs millions of calls.
part_windows_x86() {
    # Anew also over a build folder that has the 32-bit compiler still (build.md "x86").
    grep -qs 'Hostx64/x86/cl.exe' build/windows-msvc-x86/CMakeFiles/*/CMakeCXXCompiler.cmake ||
        msvc_x86 cmake --fresh --preset windows-msvc-x86 $traces_win $game_win || return 1
    msvc_build msvc_x86 cmake --build --preset windows-msvc-x86-release || return 1
    msvc_x86 ctest --preset windows-msvc-x86-release -j 4
}
# The joystick's flight (joystick-flight, tests/joystick/T_FREEF.txt) of a Linux build (the Mac's: part_mac) against Windows x64 Release's,
# byte for byte by trace-diff (verification.md "Determinism across builds"); skipped without the game or the base.
joystick_base=build/windows-msvc-x64/tests/joystick/joystick.trace
compare_joystick() { # BUILD FOLDER in WSL's paths
    if [ -z "$game" ] || [ ! -f "$joystick_base" ]; then
        echo "the joystick's flight not compared: no game folder or no $joystick_base"
        return 0
    fi
    in_wsl "$1/tools/trace-diff/trace-diff '$joystick_base' $1/tests/joystick/joystick.trace" &&
        echo "the joystick's flight the same as Windows x64 Release's"
}
part_linux() { # gcc|clang
    in_wsl "$flights_env bash tools/check-linux.sh $1" || return 1
    compare_joystick "\$HOME/reborn-build/linux-$1" || return 1
    with_pictures || { compare_pictures; return 0; }
    in_wsl "bash tools/compare-pictures.sh '$pictures_base' \$HOME/reborn-build/linux-$1/tests/frames/Release"
}
part_linux_gcc() { part_linux gcc; }
part_linux_clang() { part_linux clang; }
# The whole program with GCC in a container, its tests with a window and a flight on Wayland (build.md "Building for Linux").
part_linux_app() { in_wsl "$flights_env REBORN_JOBS=${REBORN_JOBS:-6} REBORN_TEST_JOBS=${REBORN_TEST_JOBS:-${REBORN_JOBS:-6}} bash tools/linux/check-app.sh"; }
emulate() { # TAG: the unit tests (build/symbian/reborn_unit_TAG.sisx) in EKA2L1 with its window (off screen it runs
    # nothing), then the flights of the headless program, when the game and the references are here
    rm -f "build/unit/emu/$1/reborn-unit-$1.txt"
    in_wsl "bash tools/symbian/emu/run-in-emulator.sh e7-belle-refresh build/symbian/reborn_unit_$1.sisx reborn_unit_$1.exe 60 build/unit/emu/$1 -quiet" || true
    grep -E '^unit\.(cases|checks|failures)=|^unit\.fail=' "build/unit/emu/$1/reborn-unit-$1.txt"
    report_ok "build/unit/emu/$1/reborn-unit-$1.txt" || return 1
    if with_flights; then
        in_wsl "$flights_env bash tools/symbian/headless/run-flights.sh emulator $1" || return 1
    else
        echo "the flights skipped: no game folder or no reference traces"
    fi
}
# Both Symbian parts first check compiler A's hand-written source lists against CMake's (a second's work), so a source
# added in CMake only fails here even where A is not built.
part_symbian_b() { bash tools/symbian/check-gcc14-lists.sh && in_wsl "bash tests/symbian/build-clang.sh" && emulate clang; }
# Symbian A natively on Windows 11 when the Symbian tools are in C:\\Symbian (build.md "Building for Symbian"), else
# in the VM through its runner (--vm).
native_symbian_a() { [ -f /c/Symbian/gcc-14.2.0/bin/arm-none-symbianelf-g++.exe ] &&
    [ -f /c/Symbian/SymbianSR1Qt474/epoc32/tools/elf2e32.exe ]; }
part_symbian_a() {
    bash tools/symbian/check-gcc14-lists.sh || return 1
    if native_symbian_a; then
        cmd.exe //c "tests\\symbian\\build-gcc14.cmd" || return 1
    else
        echo "call $vm_repo\\tests\\symbian\\build-gcc14.cmd" | bash tools/symbian/vm/send.sh unit-gcc14 900 || return 1
    fi
    emulate gcc14
}
part_phone() {
    in_wsl "bash tests/symbian/run-on-phone.sh $1 $2" || return 1
    if with_flights; then
        in_wsl "$flights_env bash tools/symbian/headless/run-flights.sh phone $1 $2"
    else
        echo "the flights skipped: no game folder or no reference traces"
    fi
}
part_mac() {
    bash tools/check-mac.sh "$1" "$traces" "$game" || return 1
    with_pictures || { compare_pictures; return 0; }
    # The Mac's joystick flight, manifests and digests brought back (the frames stay there).
    rm -rf build/check/mac-frames build/check/mac-joystick
    mkdir -p build/check/mac-frames build/check/mac-joystick
    # shellcheck disable=SC2086 # the options are words
    ssh -o BatchMode=yes -o ConnectTimeout=10 ${REBORN_MAC_SSH:-} "$1" \
        'cd ~/reborn-check/build/tests/frames/Release && tar c */manifest.txt */digests.txt' | tar x -C build/check/mac-frames ||
        return 1
    # shellcheck disable=SC2086
    ssh -o BatchMode=yes -o ConnectTimeout=10 ${REBORN_MAC_SSH:-} "$1" 'cat ~/reborn-check/build/tests/joystick/joystick.trace' \
        > build/check/mac-joystick/joystick.trace || return 1
    if [ -f "$joystick_base" ]; then # by Windows' own trace-diff, built beside the base
        build/windows-msvc-x64/tools/trace-diff/Release/trace-diff.exe "$joystick_base" \
            build/check/mac-joystick/joystick.trace || return 1
        echo "the joystick's flight the same as Windows x64 Release's"
    fi
    bash tools/compare-pictures.sh "$pictures_base" build/check/mac-frames
}

# The Visual Studio solution: up to date with CMake's build and building (build.md "A Visual Studio solution").
part_vs() {
    python tools/vs/generate.py || return 1
    if ! git diff --quiet -- vs || [ -n "$(git ls-files --others --exclude-standard -- vs)" ]; then
        echo "vs/ is not up to date: commit the regenerated files (git status vs)"
        return 1
    fi
    local vswhere="/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" msbuild
    msbuild=$("$vswhere" -latest -prerelease -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\amd64\MSBuild.exe' | head -1 | tr -d '\r')
    [ -n "$msbuild" ] || { echo "no MSBuild found by vswhere"; return 1; }
    echo "MSBuild: $msbuild"
    local out=build/check/windows-vs-msbuild.txt lib
    "$msbuild" vs/Su27FlankerReborn.slnx -m:1 -p:CL_MPCount=4 -nodeReuse:false -p:Configuration=Debug -p:Platform=x64 -v:m -nologo > "$out" 2>&1 &&
        { cat "$out"; return 0; }
    cat "$out"
    # A .lib MSVC wrote damaged (LNK1235, build.md "Traps"): delete it and build once more.
    lib=$(grep -o '[^ ]*\.lib : fatal error LNK1235' "$out" | head -1 | sed 's/ : fatal.*//' | tr '\\' '/')
    [ -n "$lib" ] || return 1
    echo "LNK1235 in $lib: deleted, building again"
    rm -f "$lib"
    "$msbuild" vs/Su27FlankerReborn.slnx -m:1 -p:CL_MPCount=4 -nodeReuse:false -p:Configuration=Debug -p:Platform=x64 -v:m -nologo
}
# Android in this project's emulator, which the first of the two starts and the end of this script stops, also after a
# failure or Ctrl+C; one that ran before is left running (tools/android/part.sh; build.md "The local check").
android_env() { REBORN_GAME_DIR="$game" REBORN_TRACES_DIR="$traces" bash tools/android/part.sh "$@"; }
part_android_tests() {
    android_env tests || return 1
    if [ -n "$game" ] && [ -f "$joystick_base" ]; then
        build/windows-msvc-x64/tools/trace-diff/Release/trace-diff.exe "$joystick_base" \
            build/android-x64/tests/joystick/joystick.trace || return 1
        echo "the joystick's flight the same as Windows x64 Release's"
    else
        echo "left out: the joystick's flight against Windows' (no game folder or no $joystick_base)"
    fi
    if [ -d "$pictures_base" ]; then
        compare_pictures build/android-x64/tests/frames/Release
    else
        echo "left out: the pictures against Windows' (no $pictures_base: windows-msvc draws them)"
    fi
}
part_android_app() { android_env app; }
names=()
results=()
run() { # NAME FUNCTION [ARGS]: one part, its log, its line in the table
    local name=$1 start=$SECONDS status
    shift
    printf '%-22s ' "$name"
    "$@" > "$logs/$name.log" 2>&1
    status=$?
    local verdict=passed
    [ $status -eq 0 ] || verdict="FAILED (build/check/$name.log)"
    echo "$verdict, $((SECONDS - start)) s"
    grep '^left out: ' "$logs/$name.log" | sed 's/^/                       /' || true
    names+=("$name")
    results+=("$status")
}
wanted() { [ -z "$only" ] || [ "$only" = "$1" ] || [ "$only" = "${2:-}" ]; } # GROUP [PART]

wanted windows windows-msvc && run windows-msvc part_windows
wanted windows windows-msvc-x86 && run windows-msvc-x86 part_windows_x86
{ wanted windows || [ "$only" = vs ]; } && run windows-vs part_vs
wanted linux linux-gcc && run linux-gcc part_linux_gcc
wanted linux linux-clang && run linux-clang part_linux_clang
wanted linux linux-app && run linux-app part_linux_app
wanted symbian symbian-b-emulator && run symbian-b-emulator part_symbian_b
{ [ $with_vm = 1 ] || [ "$only" = vm ] || { native_symbian_a && wanted symbian symbian-a-emulator; }; } &&
    run symbian-a-emulator part_symbian_a
if wanted android android-tests || wanted android android-app; then
    if missing=$(bash tools/android/part.sh ready 2>&1); then
        trap 'bash tools/android/part.sh stop' EXIT
        trap 'exit 130' INT TERM
        wanted android android-tests && run android-tests part_android_tests
        wanted android android-app && run android-app part_android_app
        bash tools/android/part.sh stop
    else
        printf '%-22s left out: %s\n' android "$missing"
    fi
fi
if [ ${#phones[@]} -gt 0 ] && { [ -z "$only" ] || [ "$only" = phones ]; }; then
    for phone in "${phones[@]}"; do
        set -- $phone
        run "phone-$2" part_phone "$1" "$2"
    done
fi
[ -n "$mac" ] && { [ -z "$only" ] || [ "$only" = mac ]; } && run mac-apple-clang part_mac "$mac"

failed=0
for status in "${results[@]}"; do [ "$status" -eq 0 ] || failed=1; done
[ $failed = 0 ] && echo "all passed" || echo "some FAILED"
exit $failed
