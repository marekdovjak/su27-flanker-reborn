#!/usr/bin/env bash
# A player's package made to go over an installed one that another key signed (build.md "Another key, the game kept"):
# the old key vouches for the new one (Android's key rotation, from Android 9 on), so the system takes it as an update
# and keeps the game and the settings. Every later package of the new key alone goes over it too.
#   tools/android/new-key.sh OLD_KEY PACKAGE.apk OUT.apk
# OLD_KEY: the installed package's key (build/android/app/test.keystore), its password REBORN_OLD_KEY_PASSWORD, else the
# tests' own. The new one: REBORN_ANDROID_KEY, its password REBORN_ANDROID_KEY_PASSWORD, else asked for. PACKAGE is the
# player's, already signed by the new one. OUT is for that one device, never for a player: Android 7 and 8 see the old key.
set -euo pipefail
old=$(cygpath -am "${1:?the installed package\'s key}") package=$(cygpath -am "${2:?the package}")
out=$(cygpath -am "${3:?the package to make}")
[ -z "${REBORN_ANDROID_KEY:-}" ] || REBORN_ANDROID_KEY=$(cygpath -am "$REBORN_ANDROID_KEY")
cd "$(dirname "$0")/../.."
. tools/android/common.sh
[ -f "${REBORN_ANDROID_KEY:?names the new key}" ] || { echo "new-key: no key $REBORN_ANDROID_KEY" >&2; exit 1; }
if [ -z "${REBORN_ANDROID_KEY_PASSWORD:-}" ]; then
    [ -t 0 ] || { echo "new-key: REBORN_ANDROID_KEY_PASSWORD is not set and there is nobody to ask" >&2; exit 1; }
    read -rs -p "The new key's password: " REBORN_ANDROID_KEY_PASSWORD
    echo
fi
export REBORN_ANDROID_KEY_PASSWORD REBORN_OLD_KEY_PASSWORD=${REBORN_OLD_KEY_PASSWORD:-android}
signer="$(newest "$ANDROID_HOME"/build-tools/*)/apksigner.bat"
lineage=$(mktemp -u build/android/lineage-XXXXXX)
trap 'rm -f "$lineage"' EXIT
"$signer" rotate --out "$lineage" --old-signer --ks "$old" --ks-pass env:REBORN_OLD_KEY_PASSWORD \
    --new-signer --ks "$REBORN_ANDROID_KEY" --ks-pass env:REBORN_ANDROID_KEY_PASSWORD
"$signer" sign --lineage "$lineage" --rotation-min-sdk-version 28 --v4-signing-enabled false --out "$out" \
    --ks "$old" --ks-pass env:REBORN_OLD_KEY_PASSWORD \
    --next-signer --ks "$REBORN_ANDROID_KEY" --ks-pass env:REBORN_ANDROID_KEY_PASSWORD "$package"
"$signer" verify --print-certs --min-sdk-version 28 "$out" | tr -d '\r' | grep 'certificate SHA-256' ||
    { echo "new-key: $out does not verify" >&2; exit 1; }
echo "new-key: $out"
