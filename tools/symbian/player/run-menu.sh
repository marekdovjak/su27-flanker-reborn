#!/usr/bin/env bash
# The player's menu in EKA2L1 used by a script's finger (player.md "The menu", "Checking it"), in WSL or on Linux:
#   run-menu.sh TAG
# TAG gcc14 or clang (build/symbian/reborn_player_TAG.sisx). The missions' page and a briefing, a recording watched and
# ended by its buttons, then one mission flown ten times one after another, each ended by its menu; the page after it,
# the first page and QUIT. Fails unless every flight ended so, the tenth left no more memory in use than the first, the
# first flight's trace is the PC's of the same controls at every step (reborn-headless and trace-diff: REBORN_HEADLESS,
# REBORN_TRACE_DIFF, else the Linux GCC build's) and the program ended by QUIT. The pages' pictures stay for the eye.
# Needs REBORN_GAME_DIR (the game folder). Results: build/player/emulator/<tag>/menu/.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../../.." && pwd)"
tag=${1:?gcc14 or clang}
game="${REBORN_GAME_DIR:?the game folder}"
tools="$HOME/reborn-build/linux-gcc/tools"
headless="${REBORN_HEADLESS:-$tools/headless/reborn-headless}"
diff="${REBORN_TRACE_DIFF:-$tools/trace-diff/trace-diff}"
[ -x "$headless" ] && [ -x "$diff" ] || { echo "no $headless or $diff" >&2; exit 2; }
package="$repo/build/symbian/reborn_player_$tag.sisx"
[ -f "$package" ] || { echo "no $package" >&2; exit 2; }
out="$repo/build/player/emulator/$tag/menu"
rm -rf "$out"
mkdir -p "$out"

stage="${REBORN_MENU_STAGE:-$HOME/reborn-build/menu-stage-$tag}"
base="$stage/Data/Su27FlankerReborn"
rm -rf "$stage"
mkdir -p "$base/Game/MISSION"
for file in FSIM.LBB SHPLIB.LBB MAP.LBB MAP0.LBB FS.LBB SW00.IMG SW01.IMG SW02.IMG SW03.IMG SW04.IMG SW05.IMG SW06.IMG \
    SW07.IMG su27.ini SU27.EXE; do
    [ -f "$game/$file" ] && cp "$game/$file" "$base/Game/"
done
mkdir -p "$base/User"
printf '%s\n' "settings-version = 2" "sound-volume = 0" > "$base/User/reborn.ini" # as ever, but not heard here
cp "$game/MISSION/T_FREEF.MIS" "$game/MISSION/T_FTOFF.MIS" "$game/MISSION/AEROS_D.TRK" "$base/Game/MISSION/"
printf '%s\n' '-menu -trace E:\Data\Su27FlankerReborn\User\menu.trace' > "$base/player.txt"

# The picture's places (640 x 360, landscape) on the emulator's screen (360 x 640: the picture turned clockwise).
script=""
step() { script="$script$*; "; }
tap() { step press $((359 - $2)) "$1"; step wait 0.2; step release $((359 - $2)) "$1"; step wait 0.6; }
flights=10
step wait 1
step capture first
tap 98 175 # MISSIONS
step capture missions
tap 98 120 # the first line
step capture briefing
tap 55 28 # BACK, MENU
tap 55 28
tap 262 175 # RECORDINGS
tap 98 120
tap 540 28 # PLAY
step wait 2
step capture recording
tap 40 27 # the menu, END FLIGHT
tap 142 31
step wait 2
tap 320 198 # BACK TO THE RECORDINGS, MENU
tap 55 28
tap 180 105 # the large button: the mission no one flew yet, the first flight
for ((i = 1; i <= flights; ++i)); do
    [ $i = 1 ] || tap 320 132 # FLY AGAIN
    step wait 1
    if [ $i = 1 ]; then
        step wait 2
        step capture flight
    fi
    tap 40 27
    tap 142 31
    step wait 0.6
done
step capture after
tap 320 254 # DEBRIEFING
step capture debriefing
tap 55 28
tap 320 198 # BACK TO THE MISSIONS, MENU
tap 55 28
step capture last

log="Data/Su27FlankerReborn/User/reborn-player-$tag.txt"
status=0
REBORN_EMU_PUT_E="$stage" REBORN_EMU_GET_E="Data/Su27FlankerReborn/User" \
    REBORN_EMU_UNTIL_E="$log player.menu=yes" REBORN_EMU_GESTURES="$script" \
    REBORN_EMU_TAP="$((359 - 288)) 98" REBORN_EMU_KEY_UNTIL_E="$log player.end=ok" \
    bash "$repo/tools/symbian/emu/run-in-emulator.sh" e7-belle-refresh "$package" "reborn_player_$tag.exe" 300 "$out" \
    > "$out/run.log" 2>&1 || { echo "$tag menu: the emulator failed ($out/run.log)" >&2; status=1; }
rm -rf "$stage"
report="$out/reborn-player-$tag.txt"
[ -f "$report" ] || { echo "$tag menu: no log" >&2; exit 1; }
grep -E '^(player\.(files|lines_read|flight_end|trace|exit|error|thread)=|Played|Flew)' "$report" | sed "s/^/$tag menu: /" || true
[ "$(cat "$out/key.txt" 2>/dev/null)" = ended ] || { echo "$tag menu: not ended by QUIT" >&2; status=1; }
[ "$(cat "$out/gestures.txt" 2>/dev/null)" = "all made" ] || { echo "$tag menu: not every gesture made" >&2; status=1; }
flown="$(grep -c '^Flew T_FREEF.MIS' "$report" || true)"
[ "$flown" = "$flights" ] || { echo "$tag menu: $flown flights of $flights" >&2; status=1; }
grep -q '^Played AEROS_D.TRK' "$report" || { echo "$tag menu: the recording was not played" >&2; status=1; }
used() { sed -n 's/^player\.flight_end=.* \([0-9]*\) KB of it used.*/\1/p' "$report" | sed -n "$1p"; }
first="$(used 2)" # after the recording's
last="$(used $((flights + 1)))"
echo "$tag menu: KB in use after the first flight ${first:-?}, after the last ${last:-?}"
[ -n "$first" ] && [ -n "$last" ] && [ "$last" -le "$first" ] || { echo "$tag menu: memory kept" >&2; status=1; }
if [ -s "$out/menu.trace.head" ] && [ -s "$out/menu.trace" ]; then
    cat "$out/menu.trace.head" "$out/menu.trace" > "$out/phone.trace"
    timeout 120 "$headless" --game "$game" --mission T_FREEF.MIS --controls-from "$out/phone.trace" \
        --trace "$out/pc.trace" > "$out/pc.log" 2>&1 || { echo "$tag menu: the PC's flight failed (pc.log)" >&2; status=1; }
    timeout 120 "$diff" "$out/phone.trace" "$out/pc.trace" | sed "s/^/$tag menu: the phone and the PC: /" || status=1
else
    echo "$tag menu: no trace" >&2
    status=1
fi
exit $status
