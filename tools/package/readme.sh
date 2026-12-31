#!/usr/bin/env bash
# Writes a package's README.txt to the standard output, from tools/package/README.txt (.claude/docs/build.md "The
# package"): the lines of the platform (between "@if PLATFORM..." and "@end") and of all, @VERSION@ the version. Fails when
# it is not plain ASCII or a line is longer than 80 columns. windows-x64 and windows-arm64 have the lines of windows too.
#   tools/package/readme.sh windows-x64|windows-arm64|mac|linux|android VERSION
set -euo pipefail
platform=${1:?windows-x64, windows-arm64, mac, linux or android}
version=${2:?the version}
text="$(tr -d '\r' < "$(dirname "$0")/README.txt" | awk -v platform="$platform" -v version="$version" '
    /^@if / { if (inside) { bad = 1 } inside = 1; mine = 0
             for (i = 2; i <= NF; ++i) { seen[$i] = 1; if ($i == platform || index(platform, $i "-") == 1) { mine = 1 } } next }
    /^@end$/ { if (!inside) { bad = 1 } inside = 0; next }
    !inside || mine { gsub(/@VERSION@/, version); print }
    END { exit (bad || inside || !(platform in seen)) ? 1 : 0 }')" || {
    echo "readme: README.txt has no lines for $platform, or its @if and @end do not match" >&2
    exit 1
}
if LC_ALL=C grep -n '[^ -~]' <<< "$text" >&2; then
    echo "readme: not plain ASCII" >&2
    exit 1
fi
if grep -nE '^.{81}|^@' <<< "$text" >&2; then
    echo "readme: a line longer than 80 columns or a mark left" >&2
    exit 1
fi
printf '%s\n' "$text"
