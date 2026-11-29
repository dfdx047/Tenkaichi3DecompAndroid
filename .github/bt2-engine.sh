#!/bin/sh
# Puts Budokai Tenkaichi 2's engine (libbt2.so) into the app before Gradle runs when the local
# generated code (bt2/game/generated/bt2) is not present in CI.
#
# Built locally via `python3 bt2/android/build.py build` and attached to the private draft release
# "bt2-engine" as bt2-engine-android-arm64.tar.xz (mirroring .github/bt4dec-engine.sh).
#
#   sh .github/bt2-engine.sh               (GH_TOKEN set: the Actions token is enough)
set -eu
TAG=bt2-engine
FILE=bt2-engine-android-arm64.tar.xz
APP=android/app/src/main
TMP=$(mktemp -d)
REPO=${GITHUB_REPOSITORY:-dfdx047/Tenkaichi3DecompAndroid}
ASSET=$(gh api "repos/$REPO/releases?per_page=100" --jq "[.[] | select(.name == \"$TAG\" or .tag_name == \"$TAG\") | .assets[] | select(.name == \"$FILE\") | .id][0]")
[ -n "$ASSET" ] && [ "$ASSET" != "null" ] || { echo "::error::no $FILE in a release named $TAG"; exit 1; }
gh api -H "Accept: application/octet-stream" "repos/$REPO/releases/assets/$ASSET" > "$TMP/$FILE"
mkdir -p "$TMP/x" && tar -xJf "$TMP/$FILE" -C "$TMP/x"
if [ -f "$TMP/x/BUILD-INFO.txt" ]; then
    want=$(sed -n "s/^libbt2.so sha256 //p" "$TMP/x/BUILD-INFO.txt")
    have=$(sha256sum "$TMP/x/jniLibs/arm64-v8a/libbt2.so" | cut -d' ' -f1)
    [ -n "$want" ] && [ "$want" = "$have" ] || { echo "::error::libbt2.so in $FILE does not match BUILD-INFO.txt"; exit 1; }
fi
mkdir -p "$APP/jniLibs/arm64-v8a"
cp "$TMP/x/jniLibs/arm64-v8a/libbt2.so" "$APP/jniLibs/arm64-v8a/"
echo "BT2 engine installed from $TAG"
rm -rf "$TMP"
