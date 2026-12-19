#!/usr/bin/env bash
# Runs commands in the Symbian build VM through its runner (tools/symbian/vm/runner.cmd) and prints their output.
#   tools/symbian/vm/send.sh <name> [timeout-seconds] < commands.cmd
# The commands are cmd.exe lines; the repository is R: in the VM. Prints the log, then "== exit <code>"; exits 124
# when the runner did not answer in time (is its window open in the VM?). Each call gets its own name in the queue,
# so a late answer to an earlier call never passes for this one's. The queue is the main checkout's build/vm (the VM's
# R:), also when this script runs from a worktree (its R: path is R:\<the worktree's folder below the checkout>).
set -euo pipefail
name="$1-$(date +%Y%m%d-%H%M%S)-$$"
timeout="${2:-600}"
queue="$(cd "$(git -C "$(dirname "$0")" rev-parse --path-format=absolute --git-common-dir)/.." && pwd)/build/vm"

mkdir -p "$queue/in" "$queue/out"
rm -f "$queue/out/$name.log" "$queue/out/$name.done"
{ echo '@echo off'; cat; } | sed 's/$/\r/' > "$queue/in/$name.tmp"
mv "$queue/in/$name.tmp" "$queue/in/$name.cmd"

for ((i = 0; i < timeout; i++)); do
    [ -f "$queue/out/$name.done" ] && break
    sleep 1
done

if [ ! -f "$queue/out/$name.done" ]; then
    echo "TIMEOUT after ${timeout}s: is the runner's window open in the VM?"
    exit 124
fi

cat "$queue/out/$name.log"
code="$(tr -d '\r\n ' < "$queue/out/$name.done")"
echo "== exit $code"

# cmd.exe's codes are 32-bit; bash keeps 8 bits, so every other code but 0 becomes 1.
if [ "$code" = 0 ]; then
    exit 0
elif [[ "$code" =~ ^[0-9]+$ ]] && [ "$code" -le 255 ]; then
    exit "$code"
fi
exit 1
