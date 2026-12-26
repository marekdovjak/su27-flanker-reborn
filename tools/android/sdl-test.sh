#!/usr/bin/env bash
# One of SDL's own tests built for Android with the NDK, put into a package without Gradle (tools/android/package.py),
# started in the emulator (or on a device) and its picture taken: what tells a fault of the machine's tools, of SDL or
# of the device from one of this program's (build.md "Building for Android").
#   tools/android/sdl-test.sh [TEST [ABI]]       TEST: testgles2 (default), testsprite, ...; ABI: x86_64, arm64-v8a
# SDL's source is the one the desktop build downloaded (build/windows-msvc-x64/_deps/sdl3-src, this checkout's or the
# main one's), or REBORN_SDL_SOURCE. REBORN_ANDROID_SERIAL: another device than this project's emulator.
# Writes build/android/sdl-test/<test>-1.png and -2.png, a second apart, and fails when the two are the same.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tools/android/common.sh
test=${1:-testgles2}
abi=${2:-x86_64}

main="$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")"
source=${REBORN_SDL_SOURCE:-$(newest build/windows-msvc-x64/_deps/sdl3-src || newest "$main/build/windows-msvc-x64/_deps/sdl3-src")}
[ -f "$source/CMakeLists.txt" ] || { echo "no source of SDL: build the desktop program first" >&2; exit 2; }
work=build/android/sdl-test
mkdir -p "$work"

# A build of another checkout's SDL is configured anew.
if [ -f "$work/$abi/CMakeCache.txt" ] && ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$(cygpath -am "$source")" "$work/$abi/CMakeCache.txt"; then
    rm -rf "$work/$abi/CMakeCache.txt" "$work/$abi/CMakeFiles"
fi
msvc cmake -S "$source" -B "$work/$abi" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-24 -DANDROID_STL=c++_static \
    -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=ON -DSDL_TESTS_LINK_SHARED=OFF -DSDL_ANDROID_JAR=OFF \
    > "$work/configure-$abi.log" 2>&1 || { tail -40 "$work/configure-$abi.log"; exit 1; }
msvc cmake --build "$work/$abi" --target "$test" -j "${REBORN_JOBS:-4}" > "$work/build-$abi.log" 2>&1 \
    || { tail -60 "$work/build-$abi.log"; exit 1; }
echo "$test for $abi: $(grep -c 'warning:' "$work/build-$abi.log" || true) warnings"

mkdir -p "$work/package-$abi"
cp "$(find "$work/$abi" -name "lib$test.so" | head -1)" "$work/package-$abi/libmain.so"
python -I tools/android/package.py --manifest tools/android/sdl-test/AndroidManifest.xml \
    --java "$source/android-project/app/src/main/java" --java tools/android/sdl-test/java \
    --lib "$abi=$work/package-$abi/libmain.so" --strip --work "$work/package-$abi" --out "$work/$test-$abi.apk"

device install -r "$work/$test-$abi.apk" > /dev/null
device logcat -c
device shell am start -S -W -n org.libsdl.test/.SdlTestActivity | tr -d '\r' | grep -E 'Status|TotalTime|Error'
sleep 3
device exec-out screencap -p > "$work/$test-1.png"
sleep 1
device exec-out screencap -p > "$work/$test-2.png"
device logcat -d -s SDL SDL/APP SDL/ERROR AndroidRuntime DEBUG libc | tr -d '\r' > "$work/$test.log"
running=$(device shell pidof org.libsdl.test | tr -d '\r' || true)
device shell am force-stop org.libsdl.test
device uninstall org.libsdl.test > /dev/null
[ -n "$running" ] || { tail -40 "$work/$test.log"; echo "$test ended by itself" >&2; exit 1; }
if cmp -s "$work/$test-1.png" "$work/$test-2.png"; then
    echo "$test: two pictures a second apart are the same: nothing moves" >&2
    exit 1
fi
echo "$test runs and draws: $work/$test-1.png, $test-2.png"
