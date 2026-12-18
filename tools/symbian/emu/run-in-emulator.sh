#!/usr/bin/env bash
# Runs one of this project's packages in EKA2L1 as symbian-platform installs it (symbian emu install), on firmware
# imported with symbian firmware import (the player's own phone's firmware: never in the repository), in WSL or on
# Linux. Each run gets a fresh whole copy of the firmware's instance (about 240 MB): the package is installed
# (--install), the program is started (--run) and ended after the given seconds; then the files it wrote to
# C:\Data and the emulator's logs are copied out and the copy is deleted (kept with REBORN_EMU_KEEP=1, or when the
# results could not be copied out).
#
#   run-in-emulator.sh FIRMWARE PACKAGE.sis[x] EXE SECONDS OUT_DIR [ARGUMENTS]
#
# FIRMWARE is an alias or sha256:ID of symbian firmware list. OUT_DIR's old reborn-* reports are deleted first. The
# window shows on the desktop (WSLg); with REBORN_EMU_OFFSCREEN=1 it is drawn off screen, but then the emulator does
# not start the program at all (seen 2026-12-18): leave it off. Ends with 0 when the
# program ran to its end or to the time limit and the results were copied out.
set -euo pipefail

if [ $# -lt 5 ]; then
    sed -n '2,13p' "$0" >&2
    exit 2
fi
firmware="$1"; seconds="$4"; arguments="${6:-}"; exe="$3"
case "$seconds" in ''|*[!0-9]*) echo "SECONDS must be a whole number" >&2; exit 2 ;; esac
[ "$((10#$seconds))" -gt 0 ] || { echo "SECONDS must be more than 0" >&2; exit 2; }
case "$exe" in ''|*/*|*\\*) echo "EXE must be a file name" >&2; exit 2 ;; esac
[ -f "$2" ] || { echo "no package $2" >&2; exit 2; }
# Absolute paths before anything changes the directory.
package="$(realpath "$2")"
out="$(realpath -m "$5")"
runs="$(realpath -m "${REBORN_EMU_RUNS:-$HOME/reborn-emu-runs}")"

venv="${SYMBIAN_VENV:-$HOME/symbian/venv}"
# shellcheck disable=SC1091
. "$venv/bin/activate"
# One value a line, so a folder with spaces stays whole.
mapfile -t found < <(symbian firmware inspect "$firmware" --output-format json | python3 -c '
import json, os, sys
r = json.load(sys.stdin)["result"]
store = os.environ.get("REBORN_FIRMWARE_STORE", os.path.expanduser("~/.symbian/firmware"))
print(os.path.join(store, "objects", r["identity"], "instance"))
print(r["device"]["firmware_code"])
print(r["device"]["c_drive"])
')
[ "${#found[@]}" = 3 ] || { echo "firmware $firmware: not found" >&2; exit 1; }
golden="${found[0]}"; device="${found[1]}"; c_drive="${found[2]}"
emulator="$(python3 -c '
import json, sys
print(json.load(open(sys.argv[1]))["settings"]["emulator"])
' "$HOME/.symbian/config/emulator.json" 2>/dev/null || true)"
[ -x "$emulator" ] || emulator="$(ls -d "$HOME"/.symbian/emulators/*/bin/eka2l1_qt 2>/dev/null | tail -1)"
[ -d "$golden" ] && [ -x "$emulator" ] || { echo "firmware or emulator missing" >&2; exit 1; }

mkdir -p "$runs" "$out"
find "$out" -maxdepth 1 -type f -name 'reborn-*' -delete
run="$(mktemp -d "$runs/run-XXXXXX")"
instance="$run/instance"
child=""
keep="${REBORN_EMU_KEEP:-0}"
# Whatever happens, no emulator is left running and the copy of the firmware goes (unless kept); the logs stay.
finish() {
    if [ -n "$child" ] && kill -0 "$child" 2>/dev/null; then
        kill "$child" 2>/dev/null || true
        wait "$child" 2>/dev/null || true
    fi
    if [ "$keep" = 1 ]; then
        echo "kept: $run"
    else
        rm -rf "${instance:?}"
    fi
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM HUP

# Runs the emulator for at most $1 seconds (then SIGTERM, and SIGKILL 5 s later: it does not always end on SIGTERM).
emulate() {
    local limit="$1" log="$2"
    shift 2
    timeout -k 5 "$limit" "$emulator" --device "$device" "$@" > "$log" 2>&1 &
    child=$!
    local status=0
    wait "$child" || status=$?
    child=""
    return "$status"
}

# A whole copy: the emulator writes into the firmware's files too (hard links changed the imported original).
cp -a "$golden" "$instance"
cat > "$instance/config.yml" <<CONFIG
data-storage: data
cpu: dynarmic
device: 0
language: 1
enable-gdb-stub: false
gdb-port: 24689
log-svc: true
CONFIG

export EKA2L1_DATA_ROOT="$instance"
[ "${REBORN_EMU_OFFSCREEN:-0}" = 1 ] && export QT_QPA_PLATFORM=offscreen
cd "$run"
echo "run folder: $run"
drives_root="$instance/$(dirname "$c_drive")"
before="$(find "$drives_root" -type f -path "*/sys/bin/$exe" 2>/dev/null | wc -l)"
[ "$before" = 0 ] || { echo "the firmware already has $exe" >&2; exit 1; }
# The window stays open after an installation (and says "Installation of SIS failed" although the log says
# "Installation done!"), so it is ended by time.
emulate 120 install.log --install "$package" || true
# The package's "!:" drive becomes E: in the emulator; the program is run from where it was put.
mapfile -t installed < <(find "$drives_root" -type f -path "*/sys/bin/$exe" 2>/dev/null)
if [ "${#installed[@]}" != 1 ]; then
    echo "the installation put ${#installed[@]} copies of $exe (install.log)" >&2
    cp install.log "$out/" || true
    exit 1
fi
letter="$(basename "$(dirname "$(dirname "$(dirname "${installed[0]}")")")" | tr '[:lower:]' '[:upper:]')"
case "$letter" in [A-Z]) ;; *) echo "not a drive: $letter" >&2; exit 1 ;; esac
echo "installed on drive $letter:"
status=0
if [ -n "$arguments" ]; then
    emulate "$seconds" run.log --run "$letter:\\sys\\bin\\$exe" "$arguments" || status=$?
else
    emulate "$seconds" run.log --run "$letter:\\sys\\bin\\$exe" || status=$?
fi
case "$status" in
    0) echo "the emulator ended by itself" ;;
    124|137) echo "ended after $seconds s" ;;
    *) echo "the emulator ended with $status" ;;
esac

# C:\Data is the folder "Data" in the instance's drive C (case kept). A copy that fails keeps the instance.
copied=0
find "$instance/$c_drive" -maxdepth 2 -ipath '*/data/reborn-*' -type f -exec cp -t "$out" -- {} + || copied=1
for log in run.log install.log "$instance/EKA2L1.log"; do
    [ -f "$log" ] && { cp -- "$log" "$out/" || copied=1; }
done
if [ "$copied" != 0 ]; then
    keep=1
    echo "copying the results to $out failed" >&2
    exit 1
fi
ls -la "$out"
case "$status" in 0|124|137) exit 0 ;; *) exit "$status" ;; esac
