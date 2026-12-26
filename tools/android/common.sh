# What Android's scripts share, read by them with `.`: where Android's SDK, its NDK and Java are on this machine
# (setup.md "Android") and this project's own adb and virtual device. The environment's ANDROID_HOME, ANDROID_NDK_HOME
# and JAVA_HOME come first, then the places Visual Studio and Android Studio install to; the newest of several.
# Git Bash on Windows. Every path is written as Windows' programs take it (C:/...).

# newest PATTERN...: the last of the folders that exist, by version.
newest() {
    local found
    found=$(ls -d "$@" 2>/dev/null | sort -V | tail -1) || true
    [ -n "$found" ] && cygpath -m "$found"
}

# need NAME FOLDER WHAT: a folder that must be there.
need() {
    [ -n "$2" ] && [ -d "$2" ] && return 0
    echo "$1: $3 not found (setup.md \"Android\"); set $1" >&2
    exit 2
}

ANDROID_HOME=${ANDROID_HOME:-$(newest "$LOCALAPPDATA/Android/Sdk" || newest "/c/Program Files (x86)/Android/android-sdk")}
need ANDROID_HOME "$ANDROID_HOME" "Android's SDK"
ANDROID_NDK_HOME=${ANDROID_NDK_HOME:-$(newest "$ANDROID_HOME"/ndk/* "$HOME"/Android/ndk/*)}
need ANDROID_NDK_HOME "$ANDROID_NDK_HOME" "the NDK"
JAVA_HOME=${JAVA_HOME:-$(newest "/c/Program Files/Android/openjdk"/jdk-* || newest "/c/Program Files/Android/Android Studio/jbr")}
need JAVA_HOME "$JAVA_HOME" "Java 17 or later"
export ANDROID_HOME ANDROID_NDK_HOME JAVA_HOME

# An adb server and a virtual device of this project's own: another port than the default one, so that a server or an
# emulator started by an IDE is neither used nor stopped. The virtual devices lie in the build folder, not in the
# user's ~/.android/avd.
export ANDROID_ADB_SERVER_PORT=${REBORN_ADB_PORT:-5047}
export ANDROID_AVD_HOME=${REBORN_AVD_HOME:-$(cygpath -m "$PWD")/build/android/avd}
REBORN_EMULATOR_PORT=${REBORN_EMULATOR_PORT:-5590}
serial=${REBORN_ANDROID_SERIAL:-emulator-$REBORN_EMULATOR_PORT}

# A device's path (/data/...) must reach adb as it is: Git Bash would turn it into a Windows one.
adb() { MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*' "$ANDROID_HOME/platform-tools/adb.exe" "$@"; }
device() { adb -s "$serial" "$@"; }

# A command in Visual Studio's environment, whose CMake and Ninja build for Android too (tools/msvc.cmd).
msvc() { MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*' tools/msvc.cmd "$@"; }
