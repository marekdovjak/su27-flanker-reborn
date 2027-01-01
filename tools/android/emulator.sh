#!/usr/bin/env bash
# This project's own virtual Android devices, made in the main checkout's build/android/avd from a system image the SDK
# already has (nothing is downloaded); the user's own virtual devices are never touched.
#   tools/android/emulator.sh start [tablet|phone] [host|software]   starts it without a window and waits for its start
#   tools/android/emulator.sh stop                                   stops it and the adb server started for it
#   tools/android/emulator.sh screen FILE.png                        the picture on its screen
# `host` draws by this machine's graphics card (default), `software` by the processor. The tablet: 2560 x 1600 at 320
# dpi (1280 x 800 dp); the phone: 2400 x 1080 at 420 dpi. REBORN_ANDROID_IMAGE: another system image
# (system-images/<...>/x86_64, default the newest there is). REBORN_EMULATOR_SECONDS: it ends by itself after that long
# at the latest (default a day), so that none is left behind whatever happens to who started it. REBORN_EMULATOR_MEMORY: its
# memory in MB (default 4096, the least Android 17 gets).
set -euo pipefail
cd "$(dirname "$0")/../.."
. tools/android/common.sh
# One call of adb here takes a moment; while the system starts one can wait for ever.
adb() { MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*' timeout -k 5 30 "$ANDROID_HOME/platform-tools/adb.exe" "$@"; }
# This server is for the emulator: it connects itself to no device on the network.
export ADB_MDNS_AUTO_CONNECT=0
# The virtual device's memory in MB and, by it, most of what the emulator takes of this PC's (build.md "The tests in the
# emulator").
memory=${REBORN_EMULATOR_MEMORY:-4096}

start() {
    local kind=${1:-tablet} gpu=${2:-host} width height density
    case "$kind" in
    tablet) width=2560 height=1600 density=320 ;;
    phone) width=1080 height=2400 density=420 ;;
    *) echo "tablet or phone, not $kind" >&2; exit 2 ;;
    esac
    case "$gpu" in
    host) gpu=host ;;
    software) gpu=swiftshader_indirect ;;
    *) echo "host or software, not $gpu" >&2; exit 2 ;;
    esac
    adb start-server > /dev/null 2>&1 || { echo "adb's server does not start" >&2; exit 1; }
    if [ -n "$(emulator_process)" ]; then
        echo "$serial runs already" >&2
        exit 2
    fi
    local image=${REBORN_ANDROID_IMAGE:-$(newest "$ANDROID_HOME"/system-images/*/*/x86_64)}
    image=${image#"$ANDROID_HOME/"}
    [ -d "$ANDROID_HOME/$image" ] || { echo "no system image for x86_64 in $ANDROID_HOME/system-images" >&2; exit 2; }
    local name=reborn_$kind
    local folder=$ANDROID_AVD_HOME/$name.avd
    if [ ! -f "$folder/config.ini" ]; then
        mkdir -p "$folder"
        printf 'avd.ini.encoding=UTF-8\npath=%s\ntarget=%s\n' "$(cygpath -w "$folder")" "$(echo "$image" | cut -d/ -f2)" \
            > "$ANDROID_AVD_HOME/$name.ini"
        cat > "$folder/config.ini" <<INI
AvdId=$name
avd.ini.displayname=$name
avd.ini.encoding=UTF-8
abi.type=x86_64
hw.cpu.arch=x86_64
hw.cpu.ncore=6
hw.ramSize=$memory
vm.heapSize=512
disk.dataPartition.size=16G
image.sysdir.1=$image/
tag.id=$(echo "$image" | cut -d/ -f3)
hw.lcd.width=$width
hw.lcd.height=$height
hw.lcd.density=$density
hw.initialOrientation=$([ "$width" -gt "$height" ] && echo landscape || echo portrait)
hw.gpu.enabled=yes
hw.gpu.mode=auto
hw.keyboard=yes
hw.mainKeys=no
hw.camera.back=none
hw.camera.front=none
hw.audioInput=no
hw.sdCard=no
fastboot.forceColdBoot=yes
INI
    fi
    mkdir -p build/android
    # Python itself, not limited(), whose process would be a shell's: what is killed by $pid takes the emulator with it.
    python -I tools/android/limited.py "${REBORN_EMULATOR_SECONDS:-86400}" "$ANDROID_HOME/emulator/emulator.exe" \
        -avd "$name" -port "$REBORN_EMULATOR_PORT" -gpu "$gpu" -memory "$memory" -no-window -no-audio -no-boot-anim -no-snapshot -no-metrics > build/android/emulator.log 2>&1 &
    local pid=$! begun=$SECONDS waited
    # Ctrl+C before it answers: it goes with this script.
    trap 'kill "$pid" 2>/dev/null; exit 130' INT TERM
    until [ "$(device shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ]; do
        kill -0 "$pid" 2>/dev/null || { tail -20 build/android/emulator.log >&2; echo "the emulator ended" >&2; exit 1; }
        waited=$((SECONDS - begun))
        [ "$waited" -lt 240 ] || { echo "the emulator did not start in $waited s" >&2; stop; kill "$pid" 2>/dev/null; exit 1; }
        sleep 2
    done
    # Awake and unlocked for as long as it runs; no animations of the system's, no window of its own that says how to leave
    # the full screen.
    device shell 'svc power stayon true; wm dismiss-keyguard; settings put global window_animation_scale 0; settings put secure immersive_mode_confirmations confirmed' > /dev/null
    echo "$serial ($name, $(device shell getprop ro.build.version.release | tr -d '\r'), $gpu) started in $waited s"
}

stop() {
    device emu kill > /dev/null 2>&1 || true
    local begun=$SECONDS process
    while process=$(emulator_process) && [ -n "$process" ]; do
        [ $((SECONDS - begun)) -lt 60 ] || { taskkill //F //T //PID "$process" > /dev/null; break; }
        sleep 1
    done
    adb kill-server > /dev/null 2>&1 || true
}

case "${1:-}" in
start) shift; start "$@" ;;
stop) stop ;;
screen) device exec-out screencap -p > "${2:?FILE.png}" ;;
*) echo "start, stop or screen" >&2; exit 2 ;;
esac
