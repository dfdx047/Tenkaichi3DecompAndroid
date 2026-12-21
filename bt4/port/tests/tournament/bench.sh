#!/bin/bash
# Pass the directory containing an unmodified checkout of ffc1112.
set -eu
cd "$(dirname "$0")/../../.."
src=$PWD/port/tests/tournament/bench.c
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
if [ -n "${BT3_SDL3:-}" ]; then
    flags=("-I$BT3_SDL3/include" "-L$BT3_SDL3/lib" "-Wl,-rpath,$BT3_SDL3/lib" -lSDL3)
else
    read -r -a flags <<< "$(pkg-config --cflags --libs sdl3)"
fi
for tree in "${1:?provide the base checkout path}" "$PWD"; do
  (cd "$tree"
    "${CC:-cc}" -std=gnu11 -O2 -ffunction-sections -fdata-sections -Iport/include -Iport/src -Iport/src/gs \
        "$src" -Wl,--gc-sections "${flags[@]}" -lm -o "$work/bench"
    "$work/bench" 2>"$work/log")
done
