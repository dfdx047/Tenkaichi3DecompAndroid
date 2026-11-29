#!/bin/sh
# Packages locally built BT4 (libbt4dec.so + libdatachannel.so + bt4dec assets) and BT2 (libbt2.so)
# into reproducible tar.xz bundles with SHA-256 BUILD-INFO.txt files matching .github/bt4dec-engine.sh
# and .github/bt2-engine.sh, saved inside APK/engines/.
#
# To update the private GitHub draft releases used by GitHub Actions:
#   sh .github/pack-engines.sh
#   gh release upload bt4dec-engine APK/engines/bt4dec-engine-android-arm64.tar.xz --clobber
#   gh release create bt2-engine --draft --title "bt2-engine" --notes "Private BT2 engine bundle for CI" || true
#   gh release upload bt2-engine APK/engines/bt2-engine-android-arm64.tar.xz --clobber
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
APP="$ROOT/android/app/src/main"
OUT="$ROOT/APK/engines"
STAGE="$ROOT/APK/engines/.stage"
mkdir -p "$OUT"
rm -rf "$STAGE"

STAMP=$(date -u +%Y-%m-%dT%H:%M:%SZ)
REV=$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo local)

# 1. BT4 engine bundle
if [ -f "$APP/jniLibs/arm64-v8a/libbt4dec.so" ] && [ -f "$APP/jniLibs/arm64-v8a/libdatachannel.so" ]; then
    B4="$STAGE/bt4"
    mkdir -p "$B4/jniLibs/arm64-v8a" "$B4/assets"
    cp "$APP/jniLibs/arm64-v8a/libbt4dec.so" "$APP/jniLibs/arm64-v8a/libdatachannel.so" "$B4/jniLibs/arm64-v8a/"
    cp -R "$APP/assets/bt4dec" "$B4/assets/bt4dec"
    : > "$B4/licenses-bt4dec.txt"
    {
        echo "Dragon Rage BT4decomp bundle ($REV @ $STAMP)"
        echo "libbt4dec.so sha256 $(sha256sum "$B4/jniLibs/arm64-v8a/libbt4dec.so" | cut -d' ' -f1)"
        echo "libdatachannel.so sha256 $(sha256sum "$B4/jniLibs/arm64-v8a/libdatachannel.so" | cut -d' ' -f1)"
    } > "$B4/BUILD-INFO.txt"
    tar -C "$B4" -cJf "$OUT/bt4dec-engine-android-arm64.tar.xz" jniLibs assets BUILD-INFO.txt licenses-bt4dec.txt
    echo "Packed: $OUT/bt4dec-engine-android-arm64.tar.xz"
fi

# 2. BT2 engine bundle
if [ -f "$APP/jniLibs/arm64-v8a/libbt2.so" ]; then
    B2="$STAGE/bt2"
    mkdir -p "$B2/jniLibs/arm64-v8a"
    cp "$APP/jniLibs/arm64-v8a/libbt2.so" "$B2/jniLibs/arm64-v8a/"
    {
        echo "Dragon Rage BT2 bundle ($REV @ $STAMP)"
        echo "libbt2.so sha256 $(sha256sum "$B2/jniLibs/arm64-v8a/libbt2.so" | cut -d' ' -f1)"
    } > "$B2/BUILD-INFO.txt"
    tar -C "$B2" -cJf "$OUT/bt2-engine-android-arm64.tar.xz" jniLibs BUILD-INFO.txt
    echo "Packed: $OUT/bt2-engine-android-arm64.tar.xz"
fi

rm -rf "$STAGE"
ls -lh "$OUT"
