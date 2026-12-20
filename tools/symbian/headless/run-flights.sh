#!/usr/bin/env bash
# M3's three flights flown by the headless simulation on Symbian, in EKA2L1 or on a phone: the game's files and the
# flights' scripted controls put into the program's folders on drive E: (architecture.md "Data"), the program run, its
# traces brought back and compared here with the references (tests/tools/SimFlight.cmake, the steps tests/tracks/
# names), the slowest step of each flight reported (verification.md "Performance"). Then M4's six flights of pictures
# (tests/frames/: the classic renderer's frames at the reference frames' steps, written under Test\Pictures\) and
# their digests compared with another build's, by default Windows x64 Release's (tools/compare-pictures.sh,
# verification.md "Determinism across builds"), the world's and the overlay's drawing timed. In WSL or on Linux.
#   run-flights.sh emulator TAG               TAG gcc14 or clang: build/symbian/reborn_headless_TAG.sisx in EKA2L1
#   run-flights.sh phone HOST:PORT NAME [TAG ...]
#                                             on a phone through CODA (both builds unless tags are given)
# Needs REBORN_GAME_DIR (the game folder), REBORN_TRACES_DIR (the references) and trace-diff built for this machine
# (REBORN_TRACE_DIFF, else the Linux GCC build's). Results: build/headless/<emulator|NAME>/<tag>/ (the program's log
# reborn-headless-<tag>.txt, Traces/, Pictures/: in the emulator the frames, from a phone their manifests and digests).
# The pictures' base: REBORN_PICTURES_BASE (a folder of <flight>/digests.txt), else the Windows x64 build's
# tests/frames/Release; REBORN_PICTURES=0 leaves the pictures out (so does a missing frames/ in the references).
# Ends with 1 unless every flight of every build ran and equals its reference (and its pictures the base's).
# Only E:\Data\Su27FlankerReborn\ is written on the drive: Game\ (only the files the flights need, put when missing or
# of another size), Test\ (the flights' list, the controls, the manifests, the traces, the pictures, the log).
set -euo pipefail
repo="$(cd "$(dirname "$0")/../../.." && pwd)"
mode=${1:?emulator or phone}
game="${REBORN_GAME_DIR:?the game folder}"
traces="${REBORN_TRACES_DIR:?the folder of the reference traces}"
diff="${REBORN_TRACE_DIFF:-$HOME/reborn-build/linux-gcc/tools/trace-diff/trace-diff}"
[ -f "$traces/manifest.txt" ] || { echo "no $traces/manifest.txt" >&2; exit 2; }
[ -x "$diff" ] || { echo "no trace-diff at $diff (REBORN_TRACE_DIFF)" >&2; exit 2; }
py=$(command -v python3 || command -v python) || { echo "no python3 or python" >&2; exit 2; }
flights=(AIR1 T_FREEF_TURNS T_FTOFF_CLIMB)
pictured=()
if [ "${REBORN_PICTURES:-1}" != 0 ]; then
    for flight in AIR1 AIR1-outside T_FTOFF_CLIMB T_FTOFF_CLIMB-outside T_FREEF_TURNS T_FREEF_TURNS-outside; do
        [ -f "$traces/frames/$flight/run1/manifest.txt" ] && pictured+=("$flight")
    done
fi
pictures_base="${REBORN_PICTURES_BASE:-$repo/build/windows-msvc-x64/tests/frames/Release}"

# The drive's part as it goes onto E: (the same on the phones and in EKA2L1).
stage="${REBORN_HEADLESS_STAGE:-$HOME/reborn-build/headless-card}"
base="$stage/Data/Su27FlankerReborn"
rm -rf "$stage"
mkdir -p "$base/Game/MISSION" "$base/Test/Controls" "$base/Test/Frames"
for file in FSIM.LBB SHPLIB.LBB MAP.LBB MAP0.LBB FS.LBB; do
    cp "$game/$file" "$base/Game/"
done
# The pictures' own: the cockpit's pictures, the player's settings (the objects' detail).
if [ ${#pictured[@]} -gt 0 ]; then
    for file in SW00.IMG SW01.IMG SW02.IMG SW03.IMG SW04.IMG SW05.IMG SW06.IMG SW07.IMG su27.ini; do
        [ -f "$game/$file" ] && cp "$game/$file" "$base/Game/"
    done
fi
: > "$base/Test/flights.txt"
for flight in "${flights[@]}"; do
    reference=$(tr -d '\r' < "$traces/manifest.txt" | awk -v f="$flight" '$1 == f { print $2 }')
    [ -n "$reference" ] || { echo "$flight: not in the manifest" >&2; exit 2; }
    args=$(tr -d '\r' < "$repo/tests/tracks/$flight.txt" | sed -n 's/^args //p')
    # The flight's own file (--play or --mission) from the game's MISSION folder.
    file=$(printf '%s\n' $args | awk 'previous == "--play" || previous == "--mission" { print } { previous = $0 }')
    cp "$game/MISSION/$file" "$base/Game/MISSION/"
    # The reference's head (its blocks before the first step): the scripted controls, without the recorded steps.
    "$py" -I - "$traces/$reference" "$base/Test/Controls/$flight.trace" <<'PYTHON'
import struct, sys
data = open(sys.argv[1], "rb").read()
at = 12
while at + 8 <= len(data) and data[at:at + 4] != b"STEP":
    at += 8 + struct.unpack_from("<I", data, at + 4)[0]
open(sys.argv[2], "wb").write(data[:at])
PYTHON
    echo "${args//@reference/Controls\\$flight.trace} --trace Traces\\$flight.trace --time" >> "$base/Test/flights.txt"
done
for flight in "${pictured[@]}"; do
    args=$(tr -d '\r' < "$repo/tests/frames/$flight.txt" | sed -n 's/^args //p')
    file=$(printf '%s\n' $args | awk 'previous == "--play" || previous == "--mission" { print } { previous = $0 }')
    cp "$game/MISSION/$file" "$base/Game/MISSION/"
    tr -d '\r' < "$traces/frames/$flight/run1/manifest.txt" > "$base/Test/Frames/$flight.txt"
    echo "$args --pictures Pictures\\$flight --picture-steps Frames\\$flight.txt --time" >> "$base/Test/flights.txt"
done

# The traces of one build compared, its slowest steps shown; 0 when all are the same as their references.
compare() { # OUT_DIR TAG
    local out=$1 tag=$2 status=0 log="$1/reborn-headless-$2.txt"
    if [ ! -f "$log" ]; then
        echo "$tag: no log" >&2
        return 1
    fi
    grep -E '^(headless\.(flight|result|failures|end|panic|error)=|Played|Flew|Steps timed|Pictures timed|Wrote [0-9]+ pictures)' "$log" |
        sed "s/^/$tag: /"
    grep -qx 'headless.failures=0' "$log" && grep -qx 'headless.end=ok' "$log" || status=1
    for flight in "${flights[@]}"; do
        if cmake -DDIFF="$diff" -DDIR="$traces" -DFLIGHT="$flight" -DTRACKS="$repo/tests/tracks" \
            -DTRACE="$out/Traces/$flight.trace" -P "$repo/tests/tools/SimFlight.cmake" > "$out/$flight.diff.txt" 2>&1; then
            echo "$tag: $flight the same as its reference ($(grep -m1 '^The same' "$out/$flight.diff.txt" || true))"
        else
            echo "$tag: $flight DIFFERS (see $out/$flight.diff.txt):" >&2
            tail -5 "$out/$flight.diff.txt" >&2
            status=1
        fi
    done
    if [ ${#pictured[@]} -gt 0 ]; then
        if [ -d "$pictures_base" ]; then
            bash "$repo/tools/compare-pictures.sh" "$pictures_base" "$out/Pictures" "${pictured[@]}" | sed "s/^/$tag: pictures /" ||
                status=1
        else
            echo "$tag: no pictures to compare with ($pictures_base): run the Windows x64 Release's frame-* first" >&2
            status=1
        fi
    fi
    return $status
}

status=0
case "$mode" in
emulator)
    tag=${2:?gcc14 or clang}
    out="$repo/build/headless/emulator/$tag"
    rm -rf "$out"
    mkdir -p "$out"
    REBORN_EMU_PUT_E="$stage" REBORN_EMU_GET_E="Data/Su27FlankerReborn/Test" \
        REBORN_EMU_UNTIL_E="Data/Su27FlankerReborn/Test/reborn-headless-$tag.txt headless.end=ok" \
        bash "$repo/tools/symbian/emu/run-in-emulator.sh" e7-belle-refresh \
        "$repo/build/symbian/reborn_headless_$tag.sisx" "reborn_headless_$tag.exe" 600 "$out" || status=1
    compare "$out" "$tag" || status=1
    ;;
phone)
    address=${2:?HOST:PORT}
    name=${3:?a name for the phone}
    shift 3
    tags=("$@")
    [ ${#tags[@]} -gt 0 ] || tags=(gcc14 clang)
    coda() { timeout 600 "$py" -I "$repo/tools/symbian/coda/coda.py" "$address" "$@"; }
    # The files: the game's when missing or of another size, the test's always.
    (cd "$stage" && find . -type f) | while read -r file; do
        remote="E:\\$(printf '%s' "${file#./}" | tr '/' '\\')"
        case "$file" in
        */Game/*) coda put "$stage/$file" "$remote" --skip-same-size < /dev/null ;;
        *) coda put "$stage/$file" "$remote" < /dev/null ;;
        esac
    done
    for tag in "${tags[@]}"; do
        coda install "$repo/build/symbian/reborn_headless_$tag.sisx"
    done
    # Installing keeps the phone busy for a while afterwards.
    sleep 10
    for tag in "${tags[@]}"; do
        out="$repo/build/headless/$name/$tag"
        rm -rf "$out"
        mkdir -p "$out/Traces"
        test="E:\\Data\\Su27FlankerReborn\\Test"
        coda remove "$test\\reborn-headless-$tag.txt" --missing-ok > /dev/null
        for flight in "${flights[@]}"; do
            coda remove "$test\\Traces\\$flight.trace" --missing-ok > /dev/null
        done
        for flight in "${pictured[@]}"; do
            coda remove "$test\\Pictures\\$flight\\manifest.txt" --missing-ok > /dev/null
            coda remove "$test\\Pictures\\$flight\\digests.txt" --missing-ok > /dev/null
        done
        # Nothing asked of the phone for the first 15 s (asking stalls it, which would show in the steps' times; the
        # flights take about 1 s on the E7).
        coda run "reborn_headless_$tag.exe" --timeout 600 --after 15 --poll 5 || status=1
        coda get "$test\\reborn-headless-$tag.txt" "$out/reborn-headless-$tag.txt" || status=1
        for flight in "${flights[@]}"; do
            coda get "$test\\Traces\\$flight.trace" "$out/Traces/$flight.trace" || status=1
        done
        # The pictures' manifests and digests (the frames stay on the phone).
        for flight in "${pictured[@]}"; do
            mkdir -p "$out/Pictures/$flight"
            for file in manifest.txt digests.txt; do
                coda get "$test\\Pictures\\$flight\\$file" "$out/Pictures/$flight/$file" || status=1
            done
        done
        compare "$out" "$tag" || status=1
    done
    ;;
*)
    echo "emulator or phone, not $mode" >&2
    exit 2
    ;;
esac
exit $status
