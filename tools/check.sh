#!/usr/bin/env bash
# The local check before a commit that changes code: every build and test this machine can run, in one go. Run from
# Git Bash on the Windows development machine (setup.md); WSL does the Linux and Symbian parts.
#   tools/check.sh                    Windows MSVC x64 (Debug and Release) and x86, Linux GCC and Clang,
#                                     Symbian B in EKA2L1
#   tools/check.sh --vm               also Symbian A, built in the VM (its runner must be open) and run in EKA2L1
#   tools/check.sh --phone HOST:PORT NAME [--phone ...]
#                                     also both Symbian builds on a phone through CODA (after large steps only)
#   tools/check.sh --mac USER@HOST     also the portable part on a Mac with Apple Clang (tools/check-mac.sh)
#   tools/check.sh --only windows|linux|symbian|vm|phones|mac
# Each part's output goes to build/check/<part>.log; the end is a table of the parts. Ends with 1 if any failed.
set -uo pipefail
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
# The reference traces (local material, verification.md "The reference flights"): where this machine keeps them, a new
# Windows build folder is configured with them and the Linux builds get them; elsewhere their tests are skipped.
traces="$repo/.claude/local/traces/reference"
traces_win="" traces_wsl=""
if [ -f "$traces/manifest.txt" ]; then
    traces_win="-DREBORN_TRACES_DIR=$(cygpath -m "$traces")"
    traces_wsl="$wsl_repo/.claude/local/traces/reference"
fi
in_wsl() { wsl.exe -e bash -lc "cd '$wsl_repo' && $1"; }
msvc() { cmd.exe //c "tools\\msvc.cmd $*"; }

# A Symbian report passes with every case passed and its end written.
report_ok() { grep -qx 'unit.failures=0' "$1" && grep -qx 'unit.end=ok' "$1"; }

msvc_x86() { cmd.exe //c "tools\\msvc-x86.cmd $*"; }

part_windows() {
    [ -f build/windows-msvc-x64/CMakeCache.txt ] || msvc cmake --preset windows-msvc-x64 $traces_win || return 1
    for config in debug release; do
        msvc cmake --build --preset windows-msvc-x64-$config || return 1
        msvc ctest --preset windows-msvc-x64-$config || return 1
    done
}
# x86: the portable libraries in 32 bits, and core's math against the original's routines when the build folder was
# configured with REBORN_GAME_DIR (build.md "The local check"). Release only: the comparison runs millions of calls.
part_windows_x86() {
    [ -f build/windows-msvc-x86/CMakeCache.txt ] || msvc_x86 cmake --preset windows-msvc-x86 $traces_win || return 1
    msvc_x86 cmake --build --preset windows-msvc-x86-release || return 1
    msvc_x86 ctest --preset windows-msvc-x86-release
}
part_linux_gcc() { in_wsl "REBORN_TRACES_DIR='$traces_wsl' bash tools/check-linux.sh gcc"; }
part_linux_clang() { in_wsl "REBORN_TRACES_DIR='$traces_wsl' bash tools/check-linux.sh clang"; }
emulate() { # TAG: runs build/symbian/reborn_unit_TAG.sisx in EKA2L1 with its window (off screen it runs nothing)
    rm -f "build/unit/emu/$1/reborn-unit-$1.txt"
    in_wsl "bash tools/symbian/emu/run-in-emulator.sh e7-belle-refresh build/symbian/reborn_unit_$1.sisx reborn_unit_$1.exe 60 build/unit/emu/$1 -quiet" || true
    grep -E '^unit\.(cases|checks|failures)=|^unit\.fail=' "build/unit/emu/$1/reborn-unit-$1.txt"
    report_ok "build/unit/emu/$1/reborn-unit-$1.txt"
}
part_symbian_b() { in_wsl "bash tests/symbian/build-clang.sh" && emulate clang; }
part_symbian_a() {
    echo 'call R:\tests\symbian\build-gcc14.cmd' | bash tools/symbian/vm/send.sh unit-gcc14 900 || return 1
    emulate gcc14
}
part_phone() { in_wsl "bash tests/symbian/run-on-phone.sh $1 $2"; }
part_mac() { bash tools/check-mac.sh "$1" "$traces"; }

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
    names+=("$name")
    results+=("$status")
}
wanted() { [ -z "$only" ] || [ "$only" = "$1" ]; }

wanted windows && run windows-msvc part_windows
wanted windows && run windows-msvc-x86 part_windows_x86
wanted linux && run linux-gcc part_linux_gcc
wanted linux && run linux-clang part_linux_clang
wanted symbian && run symbian-b-emulator part_symbian_b
{ [ $with_vm = 1 ] || [ "$only" = vm ]; } && run symbian-a-emulator part_symbian_a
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
