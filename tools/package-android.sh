#!/usr/bin/env bash
# The package for a player on Android: one .apk for devices with a 64-bit ARM processor, built from the Release build,
# signed by the key of this machine's owner, checked. Run from Git Bash on the Windows development machine
# (.claude/docs/build.md "The package").
#   tools/package-android.sh             build/package/su27-flanker-reborn-<version>-android.apk and its readme beside it
#   tools/package-android.sh --test-key  signed by the key for tests (build/android/app/test.keystore), ...-android-test.apk:
#                                        to try the package itself, never for a player
#   --dirty                              also from a tree with changes that are not committed (else refused)
# REBORN_ANDROID_KEY: the key's file, never in the repository; its password from REBORN_ANDROID_KEY_PASSWORD, else asked
# for here. The package holds the program, its icon and the texts README.txt, LICENSE.txt and THIRD-PARTY.txt (in its
# assets), nothing of the game. Ends with 1 when anything does not hold.
set -euo pipefail
repo="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo"
. tools/android/common.sh

fail() { echo "package-android: $*" >&2; exit 1; }

dirty=0
test=0
while [ $# -gt 0 ]; do
    case "$1" in
    --dirty) dirty=1; shift ;;
    --test-key) test=1; shift ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
    esac
done
if [ "$dirty" = 0 ] && [ -n "$(git status --porcelain)" ]; then
    git status --short >&2
    fail "the tree has changes that are not committed (--dirty packs it all the same)"
fi

version="$(sed -n 's/^project(Su27FlankerReborn VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
[ -n "$version" ] || fail "no version in CMakeLists.txt's project()"
name="su27-flanker-reborn-$version-android"
main="$(cygpath -am "$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")")" # the main checkout
work=build/android/player
mkdir -p "$work" build/package

if [ "$test" = 1 ]; then
    name=$name-test
    REBORN_ANDROID_KEY=$repo/build/android/app/test.keystore
    REBORN_ANDROID_KEY_PASSWORD=android
    [ -f "$REBORN_ANDROID_KEY" ] || fail "no $REBORN_ANDROID_KEY: tools/android/app.sh build makes one"
else
    [ -n "${REBORN_ANDROID_KEY:-}" ] || fail "REBORN_ANDROID_KEY names no key (build.md \"The key of Android's package\")"
    [ -f "$REBORN_ANDROID_KEY" ] || fail "no key $REBORN_ANDROID_KEY"
    case "$(cygpath -am "$REBORN_ANDROID_KEY" | tr '[:upper:]' '[:lower:]')" in
    "$(tr '[:upper:]' '[:lower:]' <<< "$main")"/*) fail "the key lies in the repository's folder: keep it elsewhere" ;;
    esac
    if [ -z "${REBORN_ANDROID_KEY_PASSWORD:-}" ]; then
        [ -t 0 ] || fail "REBORN_ANDROID_KEY_PASSWORD is not set and there is nobody to ask"
        read -rs -p "The key's password: " REBORN_ANDROID_KEY_PASSWORD
        echo
    fi
fi
export REBORN_ANDROID_KEY REBORN_ANDROID_KEY_PASSWORD

# The texts, for the package's assets.
sdl=${REBORN_SDL_SOURCE:-build/windows-msvc-x64/_deps/sdl3-src}
[ -d "$sdl" ] || sdl=$main/build/windows-msvc-x64/_deps/sdl3-src
texts=$work/assets
rm -rf "$texts"
mkdir -p "$texts"
bash tools/package/readme.sh android "$version" > "$texts/README.txt"
tr -d '\r' < LICENSE > "$texts/LICENSE.txt"
bash tools/package/third-party.sh "$sdl" "$version" > "$texts/THIRD-PARTY.txt"

package=build/package/$name.apk
rm -f "$package"
holds=0
trap '[ "$holds" = 1 ] || rm -f "$package"' EXIT # none is left that did not pass the checks
REBORN_APP_ASSETS=$texts REBORN_APP_PACKAGE=$package REBORN_APP_CONFIG=Release bash tools/android/app.sh build arm64-v8a
rm -f "$package.idsig" # what adb takes beside a package, nothing for a player

# What came out: the version, for a player (no debugger), signed by that key alone, its library on a page of 16 KB,
# nothing but what is expected in it, no folder of this machine named in the library.
tools=$(newest "$ANDROID_HOME"/build-tools/*)
badging="$("$tools/aapt2.exe" dump badging "$package" | tr -d '\r')"
grep -q "versionName='$version'" <<< "$badging" || fail "another version than $version"
! grep -q '^application-debuggable' <<< "$badging" || fail "open to a debugger"
grep -q "^native-code: 'arm64-v8a'\$" <<< "$badging" || fail "not for arm64-v8a alone"
signers="$("$tools/apksigner.bat" verify --print-certs --min-sdk-version 24 "$package" | tr -d '\r')" || fail "the signature does not hold"
digest="$(sed -n 's/.*certificate SHA-256 digest: //p' <<< "$signers" | sort -u)"
[ "$(wc -w <<< "$digest")" = 1 ] || fail "not one signer: $signers"
[ "$test" = 1 ] || ! grep -q 'CN=Test$' <<< "$signers" || fail "signed by the key for tests"
"$tools/zipalign.exe" -c -P 16 4 "$package" > /dev/null || fail "the library is not on a page of 16 KB"
python -I - "$package" "$(cygpath -m "$repo")" "$main" <<'PY' || fail "its content"
import re
import sys
import zipfile

with zipfile.ZipFile(sys.argv[1]) as package:
    names = sorted(package.namelist())
    library = package.read("lib/arm64-v8a/libmain.so")
expected = {"AndroidManifest.xml", "classes.dex", "resources.arsc", "lib/arm64-v8a/libmain.so", "assets/README.txt",
            "assets/LICENSE.txt", "assets/THIRD-PARTY.txt"}
others = [name for name in names if name not in expected and not re.match(r"res/[^/]+/ic_launcher\w*\.(png|xml)$", name)
          and not re.match(r"META-INF/(\w+\.(SF|RSA)|MANIFEST\.MF)$", name)]
missing = sorted(expected - set(names))
if others or missing:
    sys.exit(f"not expected: {others}; missing: {missing}")
text = library.replace(b"\\", b"/").lower()
for what in (b":/users/", *(folder.replace("\\", "/").lower().encode() for folder in sys.argv[2:])):
    at = text.find(what)
    if at >= 0:
        sys.exit("the library names a folder of this machine: " + ascii(text[max(0, at - 1):at + 100].split(b"\0")[0]))
PY
holds=1
sed 's/\r$//; s/$/\r/' "$texts/README.txt" > "build/package/$name-README.txt"

echo "package-android: $(cygpath -w "$repo/$package")"
echo "package-android: $(stat -c %s "$package") bytes, SHA-256 $(sha256sum "$package" | cut -d' ' -f1)"
echo "package-android: the key's certificate, SHA-256 $digest"
[ "$test" = 0 ] || echo "package-android: --test-key: not for a player"
[ "$dirty" = 0 ] || echo "package-android: --dirty: changes that are not committed may be in it"
