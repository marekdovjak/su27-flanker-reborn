#!/usr/bin/env bash
# The pictures the application draws on Android against those Windows draws in OpenGL ES 2.0, step by step
# (verification.md "The pictures on Android"): the modern and the classic smooth ones, and the classic flat frames
# beside them.
#   tools/android/pictures.sh TRACES [FLIGHT...]
# TRACES: the reference traces' folder (REBORN_TRACES_DIR); without flights every one Windows' tests drew. First: the
# application installed with the game beside it (app.sh check or check-copy), and on Windows
# ctest --preset windows-msvc-x64-release -R "^(modern-es2|smooth)-", whose pictures are taken from its build folder.
# A line a flight: the pictures, the lowest and the average share of pixels of the same colour (each channel within 3, the
# drivers' rounding), the classic frames that differ. Exit 1: a share under 98 % (the drivers decide apart between two of
# the ground's faces in one plane), a classic frame that differs, a run that failed.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tools/android/common.sh
traces=${1:?the reference traces\' folder}; shift
name=io.github.marekdovjak.su27flankerreborn
files=/sdcard/Android/data/$name/files
there=$files/Pictures
here=build/android/app/pictures
windows=build/windows-msvc-x64/tests
diff=$(find build/windows-msvc-x64/tools -path '*Release*' -name 'frame-diff.exe' | head -1)
[ -n "$diff" ] || { echo "no frame-diff built for Windows" >&2; exit 2; }
[ -d "$traces/frames" ] || { echo "no reference frames in $traces" >&2; exit 2; }
failed=0
mkdir -p "$here"
printf 'ground-distance = 1\nobject-distance = 1\ndetail = 1\nobject-detail = game\n' > "$here/reborn.ini"
device shell "rm -rf $there; mkdir -p $there/user"
device push "$here/reborn.ini" "$there/user/reborn.ini" > /dev/null 2>&1

gone() { [ -z "$(device shell pidof "$name" | tr -d '\r')" ]; }

# draw KIND FLIGHT FOLDER OPTION...: the flight's pictures drawn there and compared with Windows' folder of it.
draw() {
    local kind=$1 flight=$2 set=$3 steps line arguments out classic frames manifest left=240 result
    shift 3
    local from=$windows/$set/Release/$flight-es2
    [ -d "$from" ] || return 0
    steps=$windows/$set/Release-until/$flight/manifest.txt
    [ -f "$steps" ] || steps=$traces/frames/$flight/run1/manifest.txt
    [ -f "$steps" ] || { echo "$flight $kind: no steps in $steps"; failed=1; return 0; }
    line=$(sed -n 's/^args //p' "tests/frames/$flight.txt" | head -1 | tr -d '\r')
    read -r -a arguments <<< "$line"
    out=$here/$flight-$kind
    rm -rf "$out"
    device push "$(cygpath -m "$steps")" "$there/steps.txt" > /dev/null 2>&1
    device shell "rm -rf $there/out; mkdir $there/out"
    tools/android/app.sh start --game "$files/Game" "${arguments[@]}" --pictures "$there/out" \
        --picture-steps "$there/steps.txt" --user "$there/user" "$@" > /dev/null
    until gone; do
        left=$((left - 1))
        [ "$left" -gt 0 ] || { device shell am force-stop "$name"; echo "$flight $kind: no end in two minutes"; failed=1; return 0; }
        sleep 0.5
    done
    device pull -z zstd "$there/out" "$out" > /dev/null 2>&1
    read -r classic frames < <(python -I - "$from" "$out" << 'END' | tr -d '\r'
import os, re, sys
windows, android = sys.argv[1:]
drawn = re.compile(r"-(modern|modern-overlay|smooth|smooth-[a-z0-9]+)\.bmp$")
names = [n for n in os.listdir(windows) if n.endswith(".bmp") and not drawn.search(n)]
def read(path):
    return open(path, "rb").read() if os.path.exists(path) else None
print(sum(read(f"{windows}/{n}") != read(f"{android}/{n}") for n in names), len(names))
END
    )
    [ "$classic" = 0 ] && [ "$frames" -gt 0 ] || failed=1
    for manifest in modern modern-overlay smooth; do
        [ -f "$from/$manifest.txt" ] || continue
        [ -f "$out/$manifest.txt" ] || { echo "$flight $manifest: not drawn"; failed=1; continue; }
        result=$("$diff" --rgb-both --within 3 --manifest --agree 98 "$from/$manifest.txt" "$out/$manifest.txt" | tr -d '\r' \
            | grep 'compared, the lowest' || true)
        [ -n "$result" ] || { result="not the same pictures"; failed=1; }
        case "$result" in *"; 0 below"*) ;; *) failed=1 ;; esac
        printf '%-22s %-15s %s classic frames that differ: %d of %d\n' "$flight" "$manifest" "$result" "$classic" "$frames"
    done
}

flights=("$@")
if [ ${#flights[@]} = 0 ]; then
    for flight in tests/frames/*.txt; do
        flight=${flight##*/}
        flights+=("${flight%.txt}")
    done
fi
for flight in "${flights[@]}"; do
    draw modern "$flight" modern-es2 --renderer modern --look flat --size 640x480
    draw smooth "$flight" smooth-pictures --renderer classic-smooth
done
device shell "rm -rf $there"
exit $failed
