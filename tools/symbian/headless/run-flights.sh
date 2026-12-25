#!/usr/bin/env bash
# The reference flights flown by the headless simulation on Symbian, in EKA2L1 or on a phone: the game's files and the
# flights' scripted controls put into the program's folders on drive E: (architecture.md "Data"), the program run, its
# traces brought back and compared here with the references (tests/tools/SimFlight.cmake, the steps tests/tracks/
# names), the slowest step of each flight reported (verification.md "Performance"). The flights: every one of
# tests/tracks/ the references' manifest holds (M3's three, M6a's eleven; the clock's flights, recorded once beside
# them, are left out) and a few short ones of M6g's survey (tests/tracks/survey/: its whole is the desktop's), a track
# flown only one step past its gate (its `until`: the trace stays small). Then the flights of pictures (tests/frames/:
# the classic renderer's frames at the reference frames' steps, written under Test\Pictures\; the steps asked for as
# the desktop's tests ask, by the same tests/tools/FramesUntil.cmake) and their digests compared with another build's,
# by default Windows x64 Release's (tools/compare-pictures.sh, verification.md "Determinism across builds"), the
# world's and the overlay's drawing timed. Then the budget's flights: the New missions' TB_VS_MB tracks (736 units,
# about 120,000 steps each) played whole without a trace, their steps timed (verification.md "Performance"). Then the
# joystick's flight (tests/joystick/T_FREEF.txt: T_FREEF.MIS by a joystick's script and Ctrl+C) and its trace compared
# with Windows x64 Release's of joystick-flight, byte for byte (trace-diff: every field at every step). In WSL or on
# Linux.
#   run-flights.sh emulator TAG               TAG gcc14 or clang: build/symbian/reborn_headless_TAG.sisx in EKA2L1
#   run-flights.sh phone HOST:PORT NAME [TAG ...]
#                                             on a phone through CODA (both builds unless tags are given)
# Needs REBORN_GAME_DIR (the game folder), REBORN_TRACES_DIR (the references) and trace-diff built for this machine
# (REBORN_TRACE_DIFF, else the Linux GCC build's; frame-diff of the same build). Results:
# build/headless/<emulator|NAME>/<tag>/ (the program's log reborn-headless-<tag>.txt, Traces/, Pictures/: in the
# emulator the frames, from a phone their manifests and digests).
# REBORN_FLIGHTS: the flights to fly (names of tests/tracks/, survey/NAME or live/NAME of its folders; default as
# above, - none); REBORN_PICTURES=0 leaves the pictures out (so does a missing frames/ in the references),
# REBORN_BUDGET=0 the budget's flights (so do the tracks missing from the game folder), REBORN_JOYSTICK=0 the
# joystick's flight (so does its base trace missing: REBORN_JOYSTICK_BASE, else the Windows x64 build's
# tests/joystick/joystick.trace). The pictures' base: REBORN_PICTURES_BASE (a folder of <flight>/digests.txt), else
# the Windows x64 build's tests/frames/Release. REBORN_PHONE_QUIET: the seconds a phone is asked nothing after the
# start (default 15; CODA's questions stall the phone for about 16 ms, which shows as the slowest step of a longer
# run). REBORN_PHONE_TIMEOUT: the seconds a phone's run may take (default 3600; the E7 needs more than 1800 for the
# default pictures).
# Ends with 1 unless every flight of every build ran and equals its reference (and its pictures the base's), and every
# budget flight played to its track's end.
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
frame_diff="$(dirname "$(dirname "$diff")")/frame-diff/frame-diff"
[ -x "$frame_diff" ] || { echo "no frame-diff at $frame_diff" >&2; exit 2; }
py=$(command -v python3 || command -v python) || { echo "no python3 or python" >&2; exit 2; }
# The flights compared: those of tests/tracks/ whose reference the manifest names (a flight with a recording of its
# own, `reference` in its file, is the clock's: flown on the desktop only).
flights=()
if [ "${REBORN_FLIGHTS:-}" = - ]; then
    :
elif [ -n "${REBORN_FLIGHTS:-}" ]; then
    read -r -a flights <<< "$REBORN_FLIGHTS"
else
    for file in "$repo"/tests/tracks/*.txt; do
        flight=$(basename "$file" .txt)
        grep -q '^reference ' "$file" && continue
        tr -d '\r' < "$traces/manifest.txt" | awk -v f="$flight" '$1 == f { found = 1 } END { exit !found }' &&
            flights+=("$flight")
    done
    for flight in MIN AIR2 TAIR6 SURVLNCE; do
        [ -f "$traces/m6g/$flight-a.trace" ] && flights+=("survey/$flight")
    done
fi
# A flight's folder of tests/tracks/ (survey, live), then its name alone: the traces' files, the manifest's line.
declare -A tracks_of=()
for i in "${!flights[@]}"; do
    flight=$(basename "${flights[$i]}")
    tracks_of[$flight]="$repo/tests/tracks/$(dirname "${flights[$i]}")"
    flights[$i]=$flight
done
pictured=()
if [ "${REBORN_PICTURES:-1}" != 0 ]; then
    for file in "$repo"/tests/frames/*.txt; do
        flight=$(basename "$file" .txt)
        [ -f "$traces/frames/$flight/run1/manifest.txt" ] && pictured+=("$flight")
    done
fi
# The budget's flights: the largest missions of the game (New missions' TB_VS_MB, 736 units), whole, no trace.
budget_folder="New missions/MISSIONS/CAMPAIGN/EMAILCAM/TB_VS_MB"
budgeted=()
if [ "${REBORN_BUDGET:-1}" != 0 ] && [ -d "$game/$budget_folder" ]; then
    for file in "$game/$budget_folder"/*.TRK; do
        [ -f "$file" ] && budgeted+=("$(basename "$file" .TRK)")
    done
fi
pictures_base="${REBORN_PICTURES_BASE:-$repo/build/windows-msvc-x64/tests/frames/Release}"
# The joystick's flight: its trace against the desktop's (joystick-flight's, tests/tools/JoystickFlight.cmake).
joystick_base="${REBORN_JOYSTICK_BASE:-$repo/build/windows-msvc-x64/tests/joystick/joystick.trace}"
joystick=0
[ "${REBORN_JOYSTICK:-1}" != 0 ] && [ -f "$joystick_base" ] && [ -f "$game/MISSION/T_FREEF.MIS" ] && joystick=1
joystick_word() { tr -d '\r' < "$repo/tests/joystick/T_FREEF.txt" | sed -n "s/^$1 //p"; } # NAME: its line's word

# A flight's command line (the args of its tests/tracks/ or tests/frames/ file) as the headless program on Symbian
# takes it: its flight's file (--play or --mission; a path in the game folder or a name in its MISSION folder) copied
# into Game\MISSION\ and named there by its own name (the program splits its line at spaces and takes no quotes), a
# track flown to STEPS when given (no --steps of its own). Prints the line.
symbian_line() { # ARGS [STEPS]
    local words=() word previous="" line="" own_steps=0 file
    eval "words=($1)"
    for word in "${words[@]}"; do
        [ "$word" = --steps ] && own_steps=1
    done
    for word in "${words[@]}"; do
        if [ "$previous" = --play ] || [ "$previous" = --mission ]; then
            file="$game/$word"
            [ -f "$file" ] || file="$game/MISSION/$word"
            [ -f "$file" ] || { echo "$word: not in the game folder" >&2; return 2; }
            cp "$file" "$base/Game/MISSION/"
            line+=" $(basename "$word")"
            [ "$previous" = --play ] && [ -n "${2:-}" ] && [ $own_steps = 0 ] && line+=" --steps $2"
        else
            line+="${line:+ }$word"
        fi
        previous=$word
    done
    printf '%s\n' "$line"
}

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
    args=$(tr -d '\r' < "${tracks_of[$flight]}/$flight.txt" | sed -n 's/^args //p')
    until=$(tr -d '\r' < "${tracks_of[$flight]}/$flight.txt" | sed -n 's/^until //p')
    # One step past the gate: a track whose gate is its whole length (AEROS_D) then ends by itself, as its reference.
    line=$(symbian_line "$args" "${until:+$((until + 1))}") || exit 2
    if [ "${line/@reference/}" != "$line" ]; then
        # The reference's scripted controls and its clock alone (trace.md "The file"): of its steps only the fields
        # time.ms and pictures (--clock-from), no objects, so the file is small (the phone reads it whole).
        "$py" -I - "$traces/$reference" "$base/Test/Controls/$flight.trace" <<'PYTHON'
import struct, sys
data = open(sys.argv[1], "rb").read()
out = [data[:12]]
def block(tag, body):
    out.append(tag + struct.pack("<I", len(body)) + body)
def table(body, at):  # its fields: name, type, size, where in the record
    count, = struct.unpack_from("<H", body, at)
    at += 2
    fields, offset = [], 0
    for _ in range(count):
        length, = struct.unpack_from("<H", body, at)
        name = body[at + 2:at + 2 + length]
        kind, size = body[at + 2 + length], body[at + 3 + length]
        fields.append((name, kind, size, offset))
        offset += size
        at += 4 + length
    return fields, at
at, kept = 12, []
while at + 8 <= len(data):
    tag, size = data[at:at + 4], struct.unpack_from("<I", data, at + 4)[0]
    body = data[at + 8:at + 8 + size]
    if len(body) < size:
        break
    if tag == b"FLDS":
        fields, _ = table(body, 0)
        kept = [f for f in fields if f[0] in (b"time.ms", b"pictures")]
        block(tag, struct.pack("<H", len(kept)) +
              b"".join(struct.pack("<H", len(n)) + n + bytes((k, s)) for n, k, s, _ in kept) + struct.pack("<H", 0))
    elif tag == b"STEP":
        if not kept:
            break
        block(tag, body[:4] + b"".join(body[4 + o:4 + o + s] for _, _, s, o in kept) + struct.pack("<I", 0))
    else:
        block(tag, body)
    at += 8 + size
open(sys.argv[2], "wb").write(b"".join(out))
PYTHON
    fi
    echo "${line//@reference/Controls\\$flight.trace} --trace Traces\\$flight.trace --time" >> "$base/Test/flights.txt"
done
asked=$(mktemp -d)
trap 'rm -rf "$asked"' EXIT
cat > "$asked/frames.cmake" <<'CMAKE'
include("${REPO}/tests/tools/FramesUntil.cmake")
frames_until("${FRAMES}" "${MANIFEST}" "${FOLDER}" manifest)
file(READ "${manifest}" text)
string(REPLACE "\r" "" text "${text}")
file(WRITE "${TO}" "${text}")
file(REMOVE_RECURSE "${FOLDER}")
CMAKE
for flight in "${pictured[@]}"; do
    args=$(tr -d '\r' < "$repo/tests/frames/$flight.txt" | sed -n 's/^args //p')
    line=$(symbian_line "$args") || exit 2
    # The steps as the desktop's tests ask for them, by the same code (tests/tools/FramesUntil.cmake).
    cmake -DDIFF="$frame_diff" -DFRAMES="$repo/tests/frames/$flight.txt" -DFOLDER="$asked/$flight" \
        -DMANIFEST="$traces/frames/$flight/run1/manifest.txt" -DTO="$base/Test/Frames/$flight.txt" \
        -DREPO="$repo" -P "$asked/frames.cmake" || exit 2
    echo "$line --pictures Pictures\\$flight --picture-steps Frames\\$flight.txt --time" >> "$base/Test/flights.txt"
done
for flight in "${budgeted[@]}"; do
    line=$(symbian_line "--play \"$budget_folder/$flight.TRK\"") || exit 2
    echo "$line --time" >> "$base/Test/flights.txt"
done
if [ $joystick = 1 ]; then
    line=$(symbian_line "--mission $(joystick_word mission) --steps $(joystick_word steps) --joystick $(joystick_word joystick) --keys $(joystick_word keys)") || exit 2
    echo "$line --trace Traces\\joystick.trace" >> "$base/Test/flights.txt"
else
    echo "the joystick's flight left out: no $joystick_base (the Windows x64 Release's joystick-flight) or no T_FREEF.MIS"
fi

# The traces of one build compared, its slowest steps shown; 0 when all are the same as their references.
compare() { # OUT_DIR TAG
    local out=$1 tag=$2 status=0 log="$1/reborn-headless-$2.txt"
    if [ ! -f "$log" ]; then
        echo "$tag: no log" >&2
        return 1
    fi
    grep -E '^(headless\.(flight|result|failures|end|panic|error)=|Played|Flew|Steps timed|Pictures timed|Wrote [0-9]+ pictures)' "$log" |
        sed "s/^/$tag: /"
    if ! grep -qx 'headless.end=ok' "$log"; then
        echo "$tag: the log has no end after $(grep -c '^headless.result=' "$log" || true) of $(grep -c . "$base/Test/flights.txt") flights: the program did not finish in time or died" >&2
        status=1
    fi
    grep -qx 'headless.failures=0' "$log" || status=1
    for flight in "${flights[@]}"; do
        if cmake -DDIFF="$diff" -DDIR="$traces" -DFLIGHT="$flight" -DTRACKS="${tracks_of[$flight]}" \
            -DTRACE="$out/Traces/$flight.trace" -P "$repo/tests/tools/SimFlight.cmake" > "$out/$flight.diff.txt" 2>&1; then
            echo "$tag: $flight the same as its reference ($(grep -m1 '^The same' "$out/$flight.diff.txt" || true))"
        else
            echo "$tag: $flight DIFFERS (see $out/$flight.diff.txt):" >&2
            tail -5 "$out/$flight.diff.txt" >&2
            status=1
        fi
    done
    for flight in "${budgeted[@]}"; do
        if grep -q "^Played $flight.TRK: .*ended by the track's end" "$log"; then
            echo "$tag: $flight played to its end"
        else
            echo "$tag: $flight NOT played to its end" >&2
            status=1
        fi
    done
    if [ $joystick = 1 ]; then
        if "$diff" "$joystick_base" "$out/Traces/joystick.trace" > "$out/joystick.diff.txt" 2>&1; then
            echo "$tag: the joystick's flight the same as Windows x64 Release's ($(head -1 "$out/joystick.diff.txt"))"
        else
            echo "$tag: the joystick's flight DIFFERS from Windows x64 Release's (see $out/joystick.diff.txt):" >&2
            tail -5 "$out/joystick.diff.txt" >&2
            status=1
        fi
    fi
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
        "$repo/build/symbian/reborn_headless_$tag.sisx" "reborn_headless_$tag.exe" 1800 "$out" || status=1
    compare "$out" "$tag" || status=1
    ;;
phone)
    address=${2:?HOST:PORT}
    name=${3:?a name for the phone}
    shift 3
    tags=("$@")
    [ ${#tags[@]} -gt 0 ] || tags=(gcc14 clang)
    limit=${REBORN_PHONE_TIMEOUT:-3600}
    coda() { timeout $((limit + 300)) "$py" -I "$repo/tools/symbian/coda/coda.py" "$address" "$@"; }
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
        for flight in "${flights[@]}" joystick; do
            coda remove "$test\\Traces\\$flight.trace" --missing-ok > /dev/null
        done
        for flight in "${pictured[@]}"; do
            coda remove "$test\\Pictures\\$flight\\manifest.txt" --missing-ok > /dev/null
            coda remove "$test\\Pictures\\$flight\\digests.txt" --missing-ok > /dev/null
        done
        # Nothing asked of the phone for the first REBORN_PHONE_QUIET seconds (asking stalls it, which shows in the
        # steps' times: a step of about 16 ms on the 808), then every 10 s.
        coda run "reborn_headless_$tag.exe" --timeout "$limit" --after "${REBORN_PHONE_QUIET:-15}" --poll 10 || status=1
        coda get "$test\\reborn-headless-$tag.txt" "$out/reborn-headless-$tag.txt" || status=1
        for flight in "${flights[@]}"; do
            coda get "$test\\Traces\\$flight.trace" "$out/Traces/$flight.trace" || status=1
        done
        [ $joystick = 0 ] || coda get "$test\\Traces\\joystick.trace" "$out/Traces/joystick.trace" || status=1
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
