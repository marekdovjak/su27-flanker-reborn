#!/usr/bin/env bash
# Installs both probe packages on a phone through CODA (WLAN), runs each without hands (-quiet), and fetches the
# reports into build/probe/phone/<name>/; then compares them with the PC's reference.
#   tools/symbian/probe/run-on-phone.sh HOST:PORT NAME        e.g. 192.168.1.90:1534 e7
set -euo pipefail
address=$1
name=$2
repo=$(cd "$(dirname "$0")/../../.." && pwd)
coda="$repo/tools/symbian/coda/coda.py"
out="$repo/build/probe/phone/$name"
mkdir -p "$out"
for tag in gcc14 clang; do
    python -I "$coda" "$address" install "$repo/build/symbian/reborn_probe_$tag.sisx"
    python -I "$coda" "$address" remove "C:\\Data\\reborn-probe-$tag.txt" --missing-ok > /dev/null
    python -I "$coda" "$address" run "reborn_probe_$tag.exe" -quiet --timeout 60
    python -I "$coda" "$address" get "C:\\Data\\reborn-probe-$tag.txt" "$out/reborn-probe-$tag.txt"
done
python -I "$repo/tools/symbian/probe/compare.py" "$repo/build/probe/host/msvc-x64.txt" "$out"/reborn-probe-*.txt
