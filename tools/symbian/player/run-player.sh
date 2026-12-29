#!/usr/bin/env bash
# The demo-track player checked in EKA2L1 (player.md "Checking it"), in WSL or on Linux:
#   run-player.sh TAG [PICTURE_STEP [PACE_STEP]]
# TAG gcc14 or clang (build/symbian/reborn_player_TAG.sisx). Three runs, each with the game's files put on drive E: and
# its own player.txt:
#   1. classic flat's pictures: AIR1.TRK with --renderer classic --pacing steps (a picture after each step, as the PC's frames), held at
#      PICTURE_STEP (default 400); the emulator's screen captured, then a tap in its top right corner (the player must
#      end: EKA2L1 0.1.0 takes no keys through its control socket);
#      the PC's frame of that step drawn by reborn-headless (REBORN_HEADLESS, else the Linux GCC build's) and the
#      screen compared with it by compare-screen.py;
#   2. the modern look's: the same with --renderer modern; the PC's picture drawn by the program itself (REBORN_APP,
#      else this checkout's Windows Release build), whose window's driver is another one: at most REBORN_PLAYER_SHARE
#      per cent of the pixels (default 0.2) may differ, those at the triangles' edges;
#   3. the pace: AIR1.TRK in the modern look by the original's pacing, held at PACE_STEP (default 480, 30 s); the log's steps a second.
# Needs REBORN_GAME_DIR (the game folder). Results: build/player/emulator/<tag>/<pictures|modern|pace>/ (the log, the
# capture, the PC's frame, key.txt). Ends with 1 unless each run ended by the tap and the screens equal the PC's
# pictures; the pace is only reported.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../../.." && pwd)"
tag=${1:?gcc14 or clang}
picture_step=${2:-400}
pace_step=${3:-480}
game="${REBORN_GAME_DIR:?the game folder}"
headless="${REBORN_HEADLESS:-$HOME/reborn-build/linux-gcc/tools/headless/reborn-headless}"
[ -x "$headless" ] || { echo "no reborn-headless at $headless (REBORN_HEADLESS)" >&2; exit 2; }
py=$(command -v python3 || command -v python) || { echo "no python3 or python" >&2; exit 2; }
app="${REBORN_APP:-$repo/build/windows-msvc-x64/src/app/Release/reborn.exe}"
[ -f "$app" ] || { echo "no reborn at $app (REBORN_APP)" >&2; exit 2; }
package="$repo/build/symbian/reborn_player_$tag.sisx"
[ -f "$package" ] || { echo "no $package" >&2; exit 2; }

# The drive's part as it goes onto E: the libraries, the cockpit's pictures, the settings, the tracks.
stage="${REBORN_PLAYER_STAGE:-$HOME/reborn-build/player-card}"
base="$stage/Data/Su27FlankerReborn"
rm -rf "$stage"
mkdir -p "$base/Game/MISSION"
for file in FSIM.LBB SHPLIB.LBB MAP.LBB MAP0.LBB FS.LBB SW00.IMG SW01.IMG SW02.IMG SW03.IMG SW04.IMG SW05.IMG SW06.IMG \
    SW07.IMG su27.ini; do
    [ -f "$game/$file" ] && cp "$game/$file" "$base/Game/"
done
cp "$game"/MISSION/*.TRK "$base/Game/MISSION/"

status=0
run() { # NAME LINE: the player with that line in player.txt, held, then ended by a tap in the corner
    local name=$1 line=$2 out="$repo/build/player/emulator/$tag/$1"
    rm -rf "$out"
    mkdir -p "$out"
    printf '# %s\n%s\n' "$name" "$line" > "$base/player.txt"
    local log="Data/Su27FlankerReborn/User/reborn-player-$tag.txt"
    REBORN_EMU_PUT_E="$stage" REBORN_EMU_GET_E="Data/Su27FlankerReborn/User" \
        REBORN_EMU_UNTIL_E="$log player.held=yes" REBORN_EMU_CAPTURE=screen REBORN_EMU_TAP="350 10" \
        REBORN_EMU_KEY_UNTIL_E="$log player.end=ok" \
        bash "$repo/tools/symbian/emu/run-in-emulator.sh" e7-belle-refresh "$package" "reborn_player_$tag.exe" 300 \
        "$out" || status=1
    if [ ! -f "$out/reborn-player-$tag.txt" ]; then
        echo "$tag $name: no log" >&2
        status=1
        return
    fi
    grep -E '^player\.(flight|screen|first_picture|pace|played|held_step|key|key_down|focus|exit|error|thread)=' "$out/reborn-player-$tag.txt" |
        sed "s/^/$tag $name: /" || true
    if [ "$(cat "$out/key.txt" 2>/dev/null)" != ended ]; then
        echo "$tag $name: the tap in the corner did not end the player" >&2
        status=1
    fi
}

# 1. Classic flat's pictures.
run pictures "AIR1.TRK --renderer classic --pacing steps --hold $picture_step"
out="$repo/build/player/emulator/$tag/pictures"
held=$(sed -n 's/^player\.held_step=//p' "$out/reborn-player-$tag.txt" 2>/dev/null | tail -1 || true)
turn=$(sed -n 's/^player\.screen=.*the picture turned \([0-9]\).*/\1/p' "$out/reborn-player-$tag.txt" 2>/dev/null |
    tail -1 || true)
if [ -n "$held" ] && [ -n "$turn" ] && [ -f "$out/screen.png" ]; then
    printf 'step %s\n' "$held" > "$out/pc-manifest.txt"
    mkdir -p "$out/pc"
    "$headless" --game "$game" --play AIR1.TRK --steps "$((held + 40))" --pictures "$out/pc" --small-pictures --picture-steps "$out/pc-manifest.txt" \
        > "$out/pc.log" 2>&1 || { echo "$tag: the PC's picture not drawn (pc.log)" >&2; status=1; }
    frame=$(find "$out/pc" -type f ! -name '*.txt' 2>/dev/null | head -1 || true)
    if [ -n "$frame" ]; then
        "$py" -I "$repo/tools/symbian/player/compare-screen.py" "$out/screen.png" "$frame" "$turn" |
            sed "s/^/$tag pictures: step $held: /" || status=1
    else
        echo "$tag: no PC frame in $out/pc" >&2
        status=1
    fi
else
    echo "$tag: no held step, no turn or no capture" >&2
    status=1
fi

# 2. The modern look's, with the phones' own settings (ModernFlight.cpp's phoneSettings).
run modern "AIR1.TRK --renderer modern --pacing steps --hold $picture_step"
out="$repo/build/player/emulator/$tag/modern"
held=$(sed -n 's/^player\.held_step=//p' "$out/reborn-player-$tag.txt" 2>/dev/null | tail -1 || true)
turn=$(sed -n 's/^player\.screen=.*the picture turned \([0-9]\).*/\1/p' "$out/reborn-player-$tag.txt" 2>/dev/null |
    tail -1 || true)
place() { # PATH: as the program takes it (a Windows program run from WSL: a Windows path)
    case "$app" in *.exe) wslpath -w "$1" ;; *) printf '%s\n' "$1" ;; esac
}
grep -E '^player\.(look|made|orders|chip|picture)=' "$out/reborn-player-$tag.txt" 2>/dev/null | tail -5 |
    sed "s/^/$tag modern: /" || true
if [ -n "$held" ] && [ -n "$turn" ] && [ -f "$out/screen.png" ]; then
    mkdir -p "$out/pc" "$out/pc-user"
    printf 'step %s\n' "$held" > "$out/pc-manifest.txt"
    printf '%s\n' "settings-version = 2" "ground-distance = 1" "object-distance = 1" "detail = 1" "object-detail = 3" \
        "night-lights = off" "detail-fade = off" \
        > "$out/pc-user/reborn.ini"
    timeout 100 "$app" --game "$(place "$game")" --play AIR1.TRK --steps "$((held + 20))" --user "$(place "$out/pc-user")" \
        --pictures "$(place "$out/pc")" --picture-steps "$(place "$out/pc-manifest.txt")" --renderer modern \
        --size 640x360 --small-overlay > "$out/pc.log" 2>&1 ||
        { echo "$tag: the PC's modern picture not drawn (pc.log)" >&2; status=1; }
    frame=$(find "$out/pc" -name '*-modern-overlay.bmp' 2>/dev/null | head -1 || true)
    if [ -n "$frame" ]; then
        "$py" -I "$repo/tools/symbian/player/compare-screen.py" "$out/screen.png" "$frame" "$turn" 2 \
            "${REBORN_PLAYER_SHARE:-0.2}" | sed "s/^/$tag modern: step $held: /" || status=1
    else
        echo "$tag: no modern picture in $out/pc" >&2
        status=1
    fi
else
    echo "$tag modern: no held step, no turn or no capture" >&2
    status=1
fi

# 3. The pace.
run pace "AIR1.TRK --hold $pace_step --sound-volume 0"
out="$repo/build/player/emulator/$tag/pace"
rate=$(sed -n 's/^player\.played=.*pictures, \([0-9.]*\) steps a second$/\1/p' "$out/reborn-player-$tag.txt" 2>/dev/null |
    tail -1 || true)
# Reported, not required: EKA2L1 runs the program slower than a phone (12.5 steps a second there, 16.0 on the E7).
if [ -n "$rate" ] && awk -v r="$rate" 'BEGIN { exit !(r >= 15.68 && r <= 16.32) }'; then
    echo "$tag pace: $rate steps a second (the original's 16)"
else
    echo "$tag pace: ${rate:-none} steps a second, not the original's 16 (the emulator's speed; the phone's is the measure)"
fi
exit $status
