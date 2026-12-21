#!/bin/bash
# Linux, GCC or Clang. Set BT3_SDL3 to an SDL prefix or use pkg-config.
set -eu
cd "$(dirname "$0")/../../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
if [ -n "${BT3_SDL3:-}" ]; then
    flags=("-I$BT3_SDL3/include" "-L$BT3_SDL3/lib" "-Wl,-rpath,$BT3_SDL3/lib" -lSDL3)
else
    read -r -a flags <<< "$(pkg-config --cflags --libs sdl3)"
fi
for case in review stream controller audio_focus; do
    "${CC:-cc}" -std=gnu11 -O1 -ffunction-sections -fdata-sections -Iport/include -Iport/src -Iport/src/gs \
      "port/tests/tournament/$case.c" -Wl,--gc-sections "${flags[@]}" -lm -o "$work/$case"
    "$work/$case" 2>"$work/log" || { tail -20 "$work/log" >&2; exit 1; }
done
"${CC:-cc}" -std=gnu11 -O1 -DPORT -Iinclude -Iport/include -Iport/src -Wno-error=implicit-function-declaration \
    -ffunction-sections -fdata-sections port/tests/tournament/menu.c -Wl,--gc-sections -o "$work/menu" \
    2>"$work/compile.log" || { cat "$work/compile.log" >&2; exit 1; }
"$work/menu"
