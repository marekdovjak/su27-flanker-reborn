#!/usr/bin/env bash
# Another program in front of the player in EKA2L1, by a script's hand (player.md "Another program in front"), in WSL or
# on Linux:
#   run-away.sh TAG
# TAG gcc14 or clang (build/symbian/reborn_player_TAG.sisx). Another window comes in front over the menu for 3 s, then
# twice over a flight of T_FREEF.MIS, for 8 and for 2 s; the flight is ended, then the program by QUIT. The flight's trace
# replayed by reborn-headless from its controls and compared by trace-diff (REBORN_HEADLESS, REBORN_TRACE_DIFF, else the
# Linux GCC build's). Needs REBORN_GAME_DIR (the game folder). Results: build/player/emulator/<tag>/away/. Ends with 1
# unless it rested and came back each time, flew only the time it was in front, ended by QUIT and the PC's trace is the
# same at every step.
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
out="$repo/build/player/emulator/$tag/away"
rm -rf "$out"
mkdir -p "$out"

stage="${REBORN_AWAY_STAGE:-$HOME/reborn-build/away-card}"
base="$stage/Data/Su27FlankerReborn"
rm -rf "$stage"
mkdir -p "$base/Game/MISSION" "$base/User"
for file in FSIM.LBB SHPLIB.LBB MAP.LBB MAP0.LBB FS.LBB SW00.IMG SW01.IMG SW02.IMG SW03.IMG SW04.IMG SW05.IMG SW06.IMG \
    SW07.IMG su27.ini; do
    [ -f "$game/$file" ] && cp "$game/$file" "$base/Game/"
done
cp "$game/MISSION/T_FREEF.MIS" "$game/MISSION/T_FTOFF.MIS" "$base/Game/MISSION/"
printf '%s\n' "settings-version = 2" "sound-volume = 0" > "$base/User/reborn.ini"
printf '%s\n' '-menu -trace E:\Data\Su27FlankerReborn\User\away.trace' > "$base/player.txt"
cat > "$base/hand.txt" <<'HAND'
menu
2000 away 3000
8000 tap 180 105        # the large button: the mission
flight
8000 finger 0 556 304 556 276 12000   # the stick, held when the other window comes
10000 away 8000
21000 away 2000
26000 leave
menu
3000 tap 320 198        # BACK TO THE MISSIONS, MENU, QUIT
4500 tap 55 28
6000 tap 98 288
HAND

log="Data/Su27FlankerReborn/User/reborn-player-$tag.txt"
status=0
REBORN_EMU_PUT_E="$stage" REBORN_EMU_GET_E="Data/Su27FlankerReborn/User" REBORN_EMU_UNTIL_E="$log player.end=ok" \
    bash "$repo/tools/symbian/emu/run-in-emulator.sh" e7-belle-refresh "$package" "reborn_player_$tag.exe" 180 "$out" \
    > "$out/run.log" 2>&1 || { echo "$tag away: the emulator failed ($out/run.log)" >&2; status=1; }
rm -rf "$stage"
report="$out/reborn-player-$tag.txt"
[ -f "$report" ] || { echo "$tag away: no log" >&2; exit 1; }
grep -E '^(player\.(focus|hand|hand_away|away|back|sound|sound_end|played|exit|error|thread|end)=|Flew)' "$report" |
    sed "s/^/$tag away: /" || true
times() { grep -c "$1" "$report" || true; }
[ "$(times '^player\.away=in the menu')" = 1 ] && [ "$(times '^player\.back=in the menu')" = 1 ] ||
    { echo "$tag away: the menu did not rest once" >&2; status=1; }
[ "$(times '^player\.away=at step')" = 2 ] && [ "$(times '^player\.back=after')" = 2 ] ||
    { echo "$tag away: the flight did not rest twice" >&2; status=1; }
[ "$(times '^Flew T_FREEF.MIS')" = 1 ] && [ "$(times '^player\.end=ok')" = 1 ] ||
    { echo "$tag away: not flown once, or not ended by QUIT" >&2; status=1; }
# 26 s less 10 away and the loading, at 16 steps a second; a clock that went on meanwhile would make over 320.
steps="$(sed -n 's/^Flew T_FREEF.MIS: FM15, \([0-9]*\) steps.*/\1/p' "$report")"
[ "${steps:-0}" -ge 120 ] && [ "$steps" -le 270 ] || { echo "$tag away: ${steps:-no} steps" >&2; status=1; }
if [ -s "$out/away.trace.head" ] && [ -s "$out/away.trace" ]; then
    cat "$out/away.trace.head" "$out/away.trace" > "$out/phone.trace"
    timeout 120 "$headless" --game "$game" --mission T_FREEF.MIS --controls-from "$out/phone.trace" \
        --trace "$out/pc.trace" > "$out/pc.log" 2>&1 || { echo "$tag away: the PC's flight failed (pc.log)" >&2; status=1; }
    timeout 120 "$diff" "$out/phone.trace" "$out/pc.trace" | sed "s/^/$tag away: the phone and the PC: /" || status=1
else
    echo "$tag away: no trace" >&2
    status=1
fi
exit $status
