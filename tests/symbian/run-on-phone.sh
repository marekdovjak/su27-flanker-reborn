#!/usr/bin/env bash
# Installs both unit test packages (A and B) on a phone through CODA (WLAN), runs each without hands (-quiet) and
# fetches the reports into build/unit/phone/<name>/. Ends with 1 when a report is missing or not all passed.
#   tests/symbian/run-on-phone.sh HOST:PORT NAME        e.g. 192.168.1.90:1534 e7
set -euo pipefail
address=$1
name=$2
repo=$(cd "$(dirname "$0")/../.." && pwd)
coda="$repo/tools/symbian/coda/coda.py"
# WSL has python3 only; Git Bash on Windows may have python only.
py=$(command -v python3 || command -v python) || { echo "no python3 or python" >&2; exit 2; }
out="$repo/build/unit/phone/$name"
mkdir -p "$out"
# Installing keeps the phone busy for a while afterwards: both packages first, then a pause, then the runs.
for tag in gcc14 clang; do
    "$py" -I "$coda" "$address" install "$repo/build/symbian/reborn_unit_$tag.sisx"
done
sleep 10
status=0
for tag in gcc14 clang; do
    report="$out/reborn-unit-$tag.txt"
    rm -f "$report"
    "$py" -I "$coda" "$address" remove "C:\\Data\\reborn-unit-$tag.txt" --missing-ok > /dev/null
    "$py" -I "$coda" "$address" run "reborn_unit_$tag.exe" -quiet --timeout 60 --after 3 --poll 1
    "$py" -I "$coda" "$address" get "C:\\Data\\reborn-unit-$tag.txt" "$report"
    grep -E '^unit\.(cases|checks|failures)=|^unit\.fail=' "$report" | sed "s/^/$tag: /"
    if ! grep -qx 'unit.failures=0' "$report" || ! grep -qx 'unit.end=ok' "$report"; then
        echo "$tag: FAILED" >&2
        status=1
    fi
done
exit $status
