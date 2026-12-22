#!/usr/bin/env bash
# The pictures of one build against another's, byte for byte (verification.md "Determinism across builds"): each
# flight's frames as --pictures wrote them (manifest.txt, digests.txt with each frame's SHA-256, the frames), the
# base usually Windows x64 Release's (build/windows-msvc-x64/tests/frames/Release). The flights' manifests and digest
# lists must be the same; where the other folder holds the frames themselves, each is checked against its digest.
#   tools/compare-pictures.sh BASE OTHER [FLIGHT ...]
# By default the flights the frame tests register (frame-<flight>: those with tests/frames/<flight>.txt). A flight
# neither folder holds is skipped with a note (its reference frames are not on this machine); a folder of a flight not
# registered (left from an older build) is named and not compared. A line per flight; ends with 1 when a flight is in
# one folder only or differs, with 2 on a wrong call.
set -uo pipefail
base=${1:?the base folder (a flight per subfolder)}
other=${2:?the other folder}
shift 2
[ -d "$base" ] || { echo "no base folder $base" >&2; exit 2; }
flights=("$@")
if [ ${#flights[@]} = 0 ]; then
    registered="$(cd "$(dirname "$0")/.." && pwd)/tests/frames"
    for file in "$registered"/*.txt; do
        [ -f "$file" ] && flights+=("$(basename "$file" .txt)")
    done
    [ ${#flights[@]} -gt 0 ] || { echo "no registered flight in $registered" >&2; exit 2; }
    for folder in "$base"/*/ "$other"/*/; do
        [ -f "$folder/digests.txt" ] && [ ! -f "$registered/$(basename "$folder").txt" ] &&
            echo "$(basename "$folder"): not registered (no tests/frames/$(basename "$folder").txt), left from an older build in $folder: not compared"
    done
fi

status=0
compared=0
for flight in "${flights[@]}"; do
    a="$base/$flight" b="$other/$flight"
    if [ ! -f "$a/digests.txt" ] && [ ! -f "$b/digests.txt" ]; then
        echo "$flight: skipped: drawn by neither build (no reference frames of it here?)"
        continue
    fi
    if [ ! -f "$a/digests.txt" ] || [ ! -f "$b/digests.txt" ]; then
        echo "$flight: MISSING ($( [ -f "$a/digests.txt" ] || printf 'base ')$( [ -f "$b/digests.txt" ] || printf 'other '))"
        status=1
        continue
    fi
    frames=$(wc -l < "$a/digests.txt" | tr -d ' ')
    problem=""
    cmp -s <(tr -d '\r' < "$a/manifest.txt") <(tr -d '\r' < "$b/manifest.txt") || problem="the manifests differ"
    if [ -z "$problem" ] && ! cmp -s "$a/digests.txt" "$b/digests.txt"; then
        differing=$(diff <(sort -k2 "$a/digests.txt") <(sort -k2 "$b/digests.txt") | sed -n 's/^> [0-9a-f]*  //p' | tr '\n' ' ')
        problem="frames differ: ${differing:-(the lists differ)}"
    fi
    # The frames themselves, where they are here.
    if [ -z "$problem" ] && ls "$b"/*.bmp > /dev/null 2>&1; then
        (cd "$b" && sha256sum --quiet -c digests.txt > /dev/null 2>&1) || problem="a frame does not match its digest"
    fi
    if [ -n "$problem" ]; then
        echo "$flight: DIFFERS: $problem"
        status=1
    else
        echo "$flight: $frames frames the same"
        compared=$((compared + 1))
    fi
done
# Nothing drawn at all is a wrong call (the wrong folders), not a pass.
[ $status = 0 ] && [ $compared = 0 ] && { echo "no flight's pictures in $base or $other" >&2; exit 2; }
exit $status
