#!/usr/bin/env bash
# A mission flown in the player in EKA2L1 by a script's finger, then the same flight on the PC (player.md "Checking
# it"), in WSL or on Linux:
#   run-flight.sh TAG [modern|classic]
# TAG gcc14 or clang (build/symbian/reborn_player_TAG.sisx); the look flown in (default modern). T_FTOFF.MIS from the runway: the throttle pushed to the
# afterburner, the stick pulled, the gear up, the outside view and back, the close combat, the gun fired, the menu's
# END FLIGHT; the screen captured on the way. The flight's trace (its head and its steps joined) replayed by reborn-headless from its
# controls and compared by trace-diff (REBORN_HEADLESS, REBORN_TRACE_DIFF, else the Linux GCC build's).
# Needs REBORN_GAME_DIR (the game folder). Results: build/player/emulator/<tag>/flight-<look>/. Ends with 1 unless the flight
# ended by its menu and the PC's trace is the same at every step.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../../.." && pwd)"
tag=${1:?gcc14 or clang}
look=${2:-modern}
game="${REBORN_GAME_DIR:?the game folder}"
tools="$HOME/reborn-build/linux-gcc/tools"
headless="${REBORN_HEADLESS:-$tools/headless/reborn-headless}"
diff="${REBORN_TRACE_DIFF:-$tools/trace-diff/trace-diff}"
[ -x "$headless" ] && [ -x "$diff" ] || { echo "no $headless or $diff" >&2; exit 2; }
package="$repo/build/symbian/reborn_player_$tag.sisx"
[ -f "$package" ] || { echo "no $package" >&2; exit 2; }
out="$repo/build/player/emulator/$tag/flight-$look"
rm -rf "$out"
mkdir -p "$out"

stage="${REBORN_FLIGHT_STAGE:-$HOME/reborn-build/flight-card}"
base="$stage/Data/Su27FlankerReborn"
rm -rf "$stage"
mkdir -p "$base/Game/MISSION"
for file in FSIM.LBB SHPLIB.LBB MAP.LBB MAP0.LBB FS.LBB SW00.IMG SW01.IMG SW02.IMG SW03.IMG SW04.IMG SW05.IMG SW06.IMG \
    SW07.IMG su27.ini; do
    [ -f "$game/$file" ] && cp "$game/$file" "$base/Game/"
done
cp "$game/MISSION/T_FTOFF.MIS" "$base/Game/MISSION/"
# The sound's thread and stream run, but nothing is heard of them here.
printf '%s\n' "--mission T_FTOFF.MIS --renderer $look --seed 1234 --split 0 --sound-volume 0" \
    '--trace E:\Data\Su27FlankerReborn\User\live.trace' | tr '\n' ' ' > "$base/player.txt"

# The picture's places (640 x 360, landscape) on the emulator's screen (360 x 640: the picture turned clockwise).
script=""
step() { script="$script$*; "; }
finger() { step "$1" $((359 - $3)) "$2"; } # press|move|release X Y
tap() { finger press "$1" "$2"; step wait 0.2; finger release "$1" "$2"; }
step capture start
# EKA2L1 0.1.0 takes no moves: a finger let go elsewhere went there at once. Twice, the second past the stop.
finger press 40 344
finger release 40 50
finger press 40 300
finger release 40 60
step capture throttle
step wait 14 # (at 20 a slow emulator ran past the runway's end)
finger press 556 304
step wait 9
step capture climb
finger release 556 276
step wait 1
tap 40 75 # GEAR
step wait 1
view() { finger press 600 30; step wait 1; finger release 600 30; tap "$1" "$2"; } # VIEW held: its list, one chosen
view 381 83 # OUTSIDE
step wait 2
step capture outside
finger press 300 110 # the camera turned by a finger beside the controls
finger release 420 110
step wait 1
step capture turned
view 381 31 # COCKPIT
tap 600 138 # MODES
step wait 1
step capture modes
tap 426 105 # the close combat, over the HUD
tap 40 123 # GUN
finger press 128 232 # FIRE
step wait 2
step capture fire
finger release 128 232
tap 40 27 # MENU
step wait 1
step capture menu
finger press 142 31 # END FLIGHT, let go by the tap below

log="Data/Su27FlankerReborn/User/reborn-player-$tag.txt"
status=0
REBORN_EMU_PUT_E="$stage" REBORN_EMU_GET_E="Data/Su27FlankerReborn/User" \
    REBORN_EMU_UNTIL_E="$log player.flying=yes" REBORN_EMU_GESTURES="$script" \
    REBORN_EMU_TAP="$((359 - 31)) 142" REBORN_EMU_KEY_UNTIL_E="$log player.end=ok" \
    bash "$repo/tools/symbian/emu/run-in-emulator.sh" e7-belle-refresh "$package" "reborn_player_$tag.exe" 300 "$out" ||
    status=1
report="$out/reborn-player-$tag.txt"
[ -f "$report" ] || { echo "$tag flight: no log" >&2; exit 1; }
grep -E '^player\.(flight|look|screen|controls|made|first_picture|played|orders|chip|picture|input|sound|sound_end|trace|flight_end|drawn_with|exit|error|thread)=' "$report" |
    sed "s/^/$tag flight: /" || true
[ "$(cat "$out/key.txt" 2>/dev/null)" = ended ] || { echo "$tag flight: not ended by its menu" >&2; status=1; }
[ "$(cat "$out/gestures.txt" 2>/dev/null)" = "all made" ] || { echo "$tag flight: not every gesture made" >&2; status=1; }
grep -q '^player\.sound_end=opened 1 times' "$report" || { echo "$tag flight: the sound's stream did not open" >&2; status=1; }
if [ -s "$out/live.trace.head" ] && [ -s "$out/live.trace" ]; then
    cat "$out/live.trace.head" "$out/live.trace" > "$out/phone.trace"
    timeout 120 "$headless" --game "$game" --mission T_FTOFF.MIS --seed 1234 --split 0 --controls-from "$out/phone.trace" \
        --trace "$out/pc.trace" > "$out/pc.log" 2>&1 || { echo "$tag flight: the PC's flight failed (pc.log)" >&2; status=1; }
    # What the fingers did, by the flight's last step: the gun's 150 rounds begun (0: destroyed).
    last="$(sed -n 's/^player\.trace=\([0-9]*\) steps$/\1/p' "$report")"
    rounds="$(timeout 60 "$diff" --dump "$out/phone.trace" --steps "$((${last:-1} - 1))" | sed -n 's/.* fc\.rounds=\([0-9]*\).*/\1/p' | head -1)"
    echo "$tag flight: rounds left: ${rounds:-?}"
    [ -n "$rounds" ] && [ "$rounds" -gt 0 ] && [ "$rounds" -lt 150 ] ||
        { echo "$tag flight: the gun did not fire, or the aircraft was lost" >&2; status=1; }
    timeout 120 "$diff" "$out/phone.trace" "$out/pc.trace" | sed "s/^/$tag flight: the phone and the PC: /" || status=1
else
    echo "$tag flight: no trace" >&2
    status=1
fi
exit $status
