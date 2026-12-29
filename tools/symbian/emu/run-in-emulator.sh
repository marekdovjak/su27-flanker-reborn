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
#
# Drive E: (the memory card): REBORN_EMU_PUT_E names a local folder whose contents are copied into E: before the run
# (the game's files in Data/Su27FlankerReborn/Game, a test's inputs); REBORN_EMU_GET_E a folder of E: (such as
# Data/Su27FlankerReborn/Test) copied into OUT_DIR after it; REBORN_EMU_UNTIL_E="FILE LINE" ends the run early once
# that file of E: holds that whole line (the program's last line of its report). At that line, before the end, through
# the emulator's control socket: REBORN_EMU_CAPTURE=NAME saves the guest's screen as OUT_DIR/NAME.png;
# REBORN_EMU_GESTURES="STEP; STEP; ..." plays a finger's gestures one after another, each STEP one of `press X Y`,
# `move X Y`, `release X Y`, `wait SECONDS` and `capture NAME` (one finger: the control socket has no second one, and
# EKA2L1 0.1.0 refuses a move: a finger let go at another place is a move there); then
# REBORN_EMU_KEY=KEY (a key of symbian emu key: back, menu, select, ...; EKA2L1 0.1.0 does not take keys yet) or
# REBORN_EMU_TAP="X Y" (a tap at the screen's pixel) presses and lets go, then waits up to 20 s for
# REBORN_EMU_KEY_UNTIL_E="FILE LINE" (the program's last line after it) and says whether it came (OUT_DIR/key.txt:
# "ended" or "not ended").
# The emulator's OpenGL is drawn by the PC's processor (Mesa's llvmpipe), so another program at the PC's graphics card
# does not hold it up; REBORN_EMU_GL=card gives it the card. Its times are not a phone's either way.
# REBORN_EMU_SVC=true logs each of the program's calls into the kernel (run.log grows by GBs with a program that draws
# all the time).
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
until_file="" until_line=""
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
    local status=0 early=0
    if [ -n "$until_file" ]; then
        # Until the program's report ends (then a second for the emulator to write it), or the emulator ends: then
        # TERM, which timeout passes on, and KILL to whatever is left 5 s later.
        while kill -0 "$child" 2>/dev/null; do
            if [ -f "$until_file" ] && grep -qxF "$until_line" "$until_file"; then
                sleep 1
                early=1
                at_until
                echo "the report is complete: the emulator is ended"
                kill "$child" 2>/dev/null || true
                for _ in 1 2 3 4 5; do kill -0 "$child" 2>/dev/null || break; sleep 1; done
                if kill -0 "$child" 2>/dev/null; then
                    pkill -KILL -P "$child" 2>/dev/null || true
                    kill -KILL "$child" 2>/dev/null || true
                fi
                break
            fi
            sleep 1
        done
    fi
    wait "$child" || status=$?
    [ "$early" = 0 ] || status=0
    child=""
    return "$status"
}

# The control socket's requests at the until-line (REBORN_EMU_CAPTURE, REBORN_EMU_KEY, REBORN_EMU_TAP).
control() {
    symbian emu "$@" --endpoint "$run/control.sock" --timeout 10
}
capture() { # NAME: the guest's screen as OUT_DIR/NAME.png
    touch "$run/capture.mark"
    if control screenshot --name "$1" > "$run/capture.log" 2>&1; then
        local png
        png="$(find "$run" -maxdepth 3 -name "*.png" -newer "$run/capture.mark" | head -1)"
        if [ -n "$png" ]; then
            cp -- "$png" "$out/$1.png" && echo "the screen captured: $out/$1.png"
        else
            echo "the capture made no picture (capture.log)" >&2
        fi
    else
        echo "the capture failed: $(tail -3 "$run/capture.log")" >&2
    fi
    cp -- "$run/capture.log" "$out/" || true
}
gestures() { # a request the emulator is too busy for is made again, up to ten times; gestures.txt: "all made" or not
    local step what a b try missed=0
    while IFS= read -r step; do
        read -r what a b <<< "$step" || true
        case "$what" in
            '') ;;
            press|move|release)
                for try in 1 2 3 4 5 6 7 8 9 10; do
                    if control pointer "$a" "$b" "$what" > "$run/gesture.log" 2>&1; then
                        try=0
                        break
                    fi
                    grep -q busy "$run/gesture.log" || break
                    sleep 0.2
                done
                cat "$run/gesture.log" >> "$run/gestures.log"
                if [ "$try" != 0 ]; then
                    missed=$((missed + 1))
                    echo "the gesture \"$step\" not made: $(tail -2 "$run/gesture.log")" >&2
                fi ;;
            wait) sleep "$a" ;;
            capture) capture "$a" ;;
            *) echo "no such gesture: $step" >&2 ;;
        esac
    done < <(printf '%s\n' "$REBORN_EMU_GESTURES" | tr ';' '\n')
    [ -f "$run/gestures.log" ] && cp -- "$run/gestures.log" "$out/"
    if [ "$missed" = 0 ]; then echo "all made"; else echo "$missed not made"; fi > "$out/gestures.txt"
    echo "the gestures played, $missed not made"
}
at_until() {
    if [ -n "${REBORN_EMU_CAPTURE:-}" ]; then
        capture "$REBORN_EMU_CAPTURE"
    fi
    if [ -n "${REBORN_EMU_GESTURES:-}" ]; then
        gestures
    fi
    if [ -n "${REBORN_EMU_KEY:-}${REBORN_EMU_TAP:-}" ]; then
        local key_file="$drive_e/${REBORN_EMU_KEY_UNTIL_E%% *}" key_line="${REBORN_EMU_KEY_UNTIL_E#* }" result="not ended"
        if [ -n "${REBORN_EMU_KEY:-}" ]; then
            control key "$REBORN_EMU_KEY" press > "$run/key.log" 2>&1 ||
                echo "the key $REBORN_EMU_KEY not pressed: $(tail -2 "$run/key.log")" >&2
            sleep 0.2
            control key "$REBORN_EMU_KEY" release >> "$run/key.log" 2>&1 || true
        else
            # shellcheck disable=SC2086
            control pointer $REBORN_EMU_TAP press > "$run/key.log" 2>&1 ||
                echo "the tap not made: $(tail -2 "$run/key.log")" >&2
            sleep 0.2
            # shellcheck disable=SC2086
            control pointer $REBORN_EMU_TAP release >> "$run/key.log" 2>&1 || true
        fi
        cp -- "$run/key.log" "$out/" || true
        for _ in $(seq 1 40); do
            if [ -f "$key_file" ] && grep -qxF "$key_line" "$key_file"; then
                result="ended"
                break
            fi
            sleep 0.5
        done
        echo "$result" > "$out/key.txt"
        echo "after the key or tap ${REBORN_EMU_KEY:-$REBORN_EMU_TAP}: $result"
    fi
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
log-svc: ${REBORN_EMU_SVC:-false}
CONFIG

export EKA2L1_DATA_ROOT="$instance"
[ "${REBORN_EMU_OFFSCREEN:-0}" = 1 ] && export QT_QPA_PLATFORM=offscreen
if [ "${REBORN_EMU_GL:-processor}" != card ]; then
    export LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe LP_NUM_THREADS="${LP_NUM_THREADS:-2}"
fi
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
drive_e="$drives_root/e"
if [ -n "${REBORN_EMU_PUT_E:-}" ]; then
    mkdir -p "$drive_e"
    cp -r -- "$REBORN_EMU_PUT_E"/. "$drive_e"/
fi
if [ -n "${REBORN_EMU_UNTIL_E:-}" ]; then
    until_file="$drive_e/${REBORN_EMU_UNTIL_E%% *}"
    until_line="${REBORN_EMU_UNTIL_E#* }"
fi
# The control socket only for the program's run (not the installation's).
if [ -n "${REBORN_EMU_CAPTURE:-}${REBORN_EMU_GESTURES:-}${REBORN_EMU_KEY:-}${REBORN_EMU_TAP:-}" ]; then
    rm -f "$run/control.sock"
    export EKA2L1_RESEARCH_CONTROL_SOCKET="$run/control.sock"
fi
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
if [ -n "${REBORN_EMU_GET_E:-}" ] && [ -d "$drive_e/$REBORN_EMU_GET_E" ]; then
    cp -r -- "$drive_e/$REBORN_EMU_GET_E"/. "$out"/ || copied=1
fi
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
